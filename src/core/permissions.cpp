#include "permissions.h"

#include <glib.h>

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

namespace
{
const QString s_context = u"Context"_s;
const QString s_environment = u"Environment"_s;
const QString s_unset = u"unset-environment"_s;

struct FreeKeyFile {
    void operator()(GKeyFile *file) const
    {
        g_key_file_unref(file);
    }
};
using KeyFile = std::unique_ptr<GKeyFile, FreeKeyFile>;

/** @return null if it is not a file of this kind */
KeyFile parse(const QByteArray &text)
{
    KeyFile file(g_key_file_new());
    if (text.trimmed().isEmpty()) {
        return file;
    }
    const auto flags = GKeyFileFlags(G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS);
    return g_key_file_load_from_data(file.get(), text.constData(), gsize(text.size()), flags, nullptr) ? std::move(file) : nullptr;
}

QStringList toList(gchar **strings)
{
    QStringList result;
    for (gchar **one = strings; one && *one; ++one) {
        result.append(QString::fromUtf8(*one));
    }
    g_strfreev(strings);
    return result;
}

QStringList list(GKeyFile *file, const QString &key)
{
    return toList(g_key_file_get_string_list(file, s_context.toUtf8().constData(), key.toUtf8().constData(), nullptr, nullptr));
}

void setList(GKeyFile *file, const QString &key, const QStringList &values)
{
    const QByteArray group = s_context.toUtf8();
    if (values.isEmpty()) {
        g_key_file_remove_key(file, group.constData(), key.toUtf8().constData(), nullptr);
        return;
    }
    QList<QByteArray> texts;
    for (const QString &value : values) {
        texts.append(value.toUtf8());
    }
    QList<const gchar *> pointers;
    for (const QByteArray &text : std::as_const(texts)) {
        pointers.append(text.constData());
    }
    g_key_file_set_string_list(file, group.constData(), key.toUtf8().constData(), pointers.constData(), gsize(pointers.size()));
}

QMap<QString, QString> group(GKeyFile *file, const QString &name)
{
    QMap<QString, QString> result;
    const QByteArray group = name.toUtf8();
    const QStringList keys = toList(g_key_file_get_keys(file, group.constData(), nullptr, nullptr));
    for (const QString &key : keys) {
        gchar *value = g_key_file_get_string(file, group.constData(), key.toUtf8().constData(), nullptr);
        result.insert(key, QString::fromUtf8(value ? value : ""));
        g_free(value);
    }
    return result;
}

/** The group of the file for the kinds that have their own, or empty. */
QString groupOf(const QString &kind)
{
    return kind == "session"_L1 ? u"Session Bus Policy"_s : kind == "system"_L1 ? u"System Bus Policy"_s : kind == "environment"_L1 ? s_environment : QString();
}

/** What an entry of a list talks about, and what it says. */
struct Entry {
    QString name;
    QString value;
    bool reset = false; ///< "!host:reset", which forgets all the folders said before
};

Entry entry(const QString &kind, QString text)
{
    const bool off = text.startsWith(u'!');
    if (off) {
        text.remove(0, 1);
    }
    if (kind == "filesystems"_L1) {
        static const QRegularExpression mode(u"(?<!\\\\):(ro|rw|create|reset)$"_s);
        const auto match = mode.match(text);
        if (match.hasMatch()) {
            text.truncate(match.capturedStart());
        }
        const QString said = match.captured(1);
        if (text == "~"_L1) {
            text = u"home"_s;
        } else if (text.startsWith("home/"_L1)) {
            text = u'~' + text.mid(4);
        }
        while (text.size() > 1 && text.endsWith(u'/')) {
            text.chop(1);
        }
        return {text, off ? u"off"_s : said.isEmpty() || said == "reset"_L1 ? u"rw"_s : said, off && said == "reset"_L1};
    }
    // "if:x11:!has-wayland": only sometimes, and that is for Flatpak to know.
    if (text.startsWith("if:"_L1)) {
        text = text.section(u':', 1, 1);
    }
    return {text, off ? u"off"_s : u"on"_s};
}

const QStringList &listKinds()
{
    static const QStringList kinds{u"shared"_s, u"sockets"_s, u"devices"_s, u"features"_s, u"filesystems"_s, u"persistent"_s};
    return kinds;
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool isApp(const QString &id)
{
    // It is the name of a file.
    static const QRegularExpression valid(u"^[A-Za-z_][A-Za-z0-9_-]*(\\.[A-Za-z0-9_-]+)+$"_s);
    return valid.match(id).hasMatch();
}

/** Takes out all that is said about this permission. */
void forget(GKeyFile *file, const QString &kind, const QString &name, bool alsoReset)
{
    const QString own = groupOf(kind);
    if (!own.isEmpty()) {
        g_key_file_remove_key(file, own.toUtf8().constData(), name.toUtf8().constData(), nullptr);
        if (kind == "environment"_L1) {
            QStringList unset = list(file, s_unset);
            unset.removeAll(name);
            setList(file, s_unset, unset);
        }
        return;
    }
    QStringList entries = list(file, kind);
    entries.removeIf([&](const QString &text) {
        const Entry one = entry(kind, text);
        return one.name == name && (alsoReset || !one.reset);
    });
    setList(file, kind, entries);
}

void say(GKeyFile *file, const QString &kind, const QString &name, const QString &value)
{
    if (const QString own = groupOf(kind); !own.isEmpty()) {
        g_key_file_set_string(file, own.toUtf8().constData(), name.toUtf8().constData(), value.toUtf8().constData());
        if (kind == "environment"_L1 && value.isNull()) {
            setList(file, s_unset, list(file, s_unset) << name);
        }
        return;
    }
    const QString text = value == "off"_L1 ? u'!' + name : value == "on"_L1 || value == "rw"_L1 ? name : name + u':' + value;
    setList(file, kind, list(file, kind) << text);
}

QString text(GKeyFile *file)
{
    gsize size = 0;
    gchar *data = g_key_file_to_data(file, &size, nullptr);
    const QString result = QString::fromUtf8(data, qsizetype(size));
    g_free(data);
    return result;
}

/** Leaves the file as this says; without it, if it says nothing. */
QString write(const QString &path, GKeyFile *file)
{
    bool any = false;
    const QStringList groups = toList(g_key_file_get_groups(file, nullptr));
    for (const QString &name : groups) {
        if (group(file, name).isEmpty()) {
            g_key_file_remove_group(file, name.toUtf8().constData(), nullptr);
        } else {
            any = true;
        }
    }
    if (!any) {
        QFile old(path);
        return !old.exists() || old.remove() ? QString() : old.errorString();
    }
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile out(path);
    return out.open(QIODevice::WriteOnly) && out.write(text(file).toUtf8()) >= 0 && out.commit() ? QString() : out.errorString();
}

QString unreadable(const QString &path)
{
    return i18nc("@info:status %1 is a file", "%1 cannot be understood, and it has been left as it was", path);
}

struct Known {
    const char *kind;
    const char *name;
    const char *glyph;
    KLazyLocalizedString title;
    KLazyLocalizedString detail;
};

/** What matters most to somebody who does not know what Flatpak is. */
const std::vector<Known> &mainOnes()
{
    static const std::vector<Known> all{
        {"shared",
         "network",
         "globe",
         kli18nc("@title permission", "Network"),
         kli18nc("@info permission", "Connect to the Internet and to your local network")},
        {"filesystems",
         "home",
         "document-open-folder",
         kli18nc("@title permission", "Your personal folder"),
         kli18nc("@info permission", "Your documents, pictures, downloads and settings")},
        {"filesystems",
         "host",
         "drive-harddisk",
         kli18nc("@title permission", "All your files"),
         kli18nc("@info permission", "Your personal folder, other disks and most of the files of the computer")},
        {"sockets",
         "pulseaudio",
         "audio-volume-high",
         kli18nc("@title permission", "Sound"),
         kli18nc("@info permission", "Play sound, and use the microphone")},
        {"devices",
         "all",
         "camera-video",
         kli18nc("@title permission", "All devices"),
         kli18nc("@info permission", "Such as cameras, controllers and USB keys")},
        {"session",
         "org.freedesktop.Flatpak",
         "object-unlocked",
         kli18nc("@title permission", "Leave the sandbox"),
         kli18nc("@info permission", "Run any program of the computer, as if it were not isolated")},
    };
    return all;
}

const std::vector<Known> &switches()
{
    static const std::vector<Known> all{
        {"sockets",
         "wayland",
         "",
         kli18nc("@title permission", "Windows"),
         kli18nc("@info permission", "Show windows with Wayland, the current window system")},
        {"sockets",
         "fallback-x11",
         "",
         kli18nc("@title permission", "Old windows, if needed"),
         kli18nc("@info permission", "Show them with X11 only where there is no Wayland")},
        {"sockets",
         "x11",
         "",
         kli18nc("@title permission", "Old windows"),
         kli18nc("@info permission", "Show them with X11, where programs can see what is typed in other X11 programs")},
        {"shared", "ipc", "", kli18nc("@title permission", "Shared memory"), kli18nc("@info permission", "With other programs. X11 is slow without it")},
        {"sockets",
         "session-bus",
         "",
         kli18nc("@title permission", "All the services of your session"),
         kli18nc("@info permission", "Talk to any program that you have open")},
        {"sockets",
         "system-bus",
         "",
         kli18nc("@title permission", "All the services of the system"),
         kli18nc("@info permission", "Talk to any service of the computer")},
        {"sockets", "ssh-auth", "", kli18nc("@title permission", "SSH keys"), kli18nc("@info permission", "Use them to connect to other computers")},
        {"sockets", "gpg-agent", "", kli18nc("@title permission", "GPG keys"), kli18nc("@info permission", "Use them to sign and decrypt")},
        {"sockets", "pcsc", "", kli18nc("@title permission", "Smart cards"), kli18nc("@info permission", "Such as electronic ID cards")},
        {"sockets",
         "cups",
         "",
         kli18nc("@title permission", "Printers"),
         kli18nc("@info permission", "Talk to them directly. Printing with the usual window works without this")},
        {"sockets",
         "inherit-wayland-socket",
         "",
         kli18nc("@title permission", "Inherited Wayland connection"),
         kli18nc("@info permission", "Use the one of the program that opens it")},
        {"devices",
         "dri",
         "",
         kli18nc("@title permission", "Graphics card"),
         kli18nc("@info permission", "Without it, games and video are slow or do not work")},
        {"devices", "input", "", kli18nc("@title permission", "Controllers and keyboards"), kli18nc("@info permission", "Read them directly")},
        {"devices", "usb", "", kli18nc("@title permission", "USB devices"), kli18nc("@info permission", "Use them directly")},
        {"devices", "kvm", "", kli18nc("@title permission", "Virtual machines"), kli18nc("@info permission", "Use the virtualization of the processor")},
        {"devices",
         "shm",
         "",
         kli18nc("@title permission", "Shared memory of the computer"),
         kli18nc("@info permission", "That of all programs, and not only its own")},
        {"features", "bluetooth", "", kli18nc("@title permission", "Bluetooth"), kli18nc("@info permission", "Use it directly")},
        {"features",
         "devel",
         "",
         kli18nc("@title permission", "Development tools"),
         kli18nc("@info permission", "Look inside its own processes, to find errors")},
        {"features",
         "multiarch",
         "",
         kli18nc("@title permission", "Programs of other architectures"),
         kli18nc("@info permission", "Such as those of 32 bits. Many games need it")},
        {"features", "canbus", "", kli18nc("@title permission", "CAN bus"), kli18nc("@info permission", "That of cars and industrial machines")},
        {"features",
         "per-app-dev-shm",
         "",
         kli18nc("@title permission", "Memory shared among its windows"),
         kli18nc("@info permission", "Among all the times that it is open")},
    };
    return all;
}

QString folderName(const QString &folder)
{
    static const QHash<QString, KLazyLocalizedString> names{
        {u"xdg-download"_s, kli18nc("@info folder", "Downloads")},
        {u"xdg-documents"_s, kli18nc("@info folder", "Documents")},
        {u"xdg-pictures"_s, kli18nc("@info folder", "Pictures")},
        {u"xdg-music"_s, kli18nc("@info folder", "Music")},
        {u"xdg-videos"_s, kli18nc("@info folder", "Videos")},
        {u"xdg-desktop"_s, kli18nc("@info folder", "Desktop")},
        {u"xdg-public-share"_s, kli18nc("@info folder", "Public")},
        {u"xdg-templates"_s, kli18nc("@info folder", "Templates")},
        {u"xdg-config"_s, kli18nc("@info folder", "Settings of all programs")},
        {u"xdg-data"_s, kli18nc("@info folder", "Data of all programs")},
        {u"xdg-cache"_s, kli18nc("@info folder", "Temporary data of all programs")},
        {u"host-os"_s, kli18nc("@info folder", "Programs of the system")},
        {u"host-etc"_s, kli18nc("@info folder", "Settings of the system")},
    };
    const auto name = names.constFind(folder.section(u'/', 0, 0));
    if (name == names.constEnd()) {
        return folder;
    }
    const QString rest = folder.section(u'/', 1);
    return rest.isEmpty() ? name->toString() : name->toString() + u'/' + rest;
}

/** Those that nobody has to think about: the theme, and the connections with other programs. */
bool isUsual(const QString &folder)
{
    return folder.startsWith("xdg-config/kdeglobals"_L1) || folder.startsWith("xdg-config/gtk"_L1) || folder.startsWith("xdg-run/"_L1);
}

QVariantMap toMap(const QString &kind, const QString &name, const PermissionSet &current, const PermissionSet &original)
{
    const QString value = current.value(kind, name);
    const QString before = original.value(kind, name);
    return {
        {u"kind"_s, kind},
        {u"name"_s, name},
        {u"title"_s, kind == "filesystems"_L1 ? folderName(name) : name},
        {u"detail"_s, QString()},
        {u"value"_s, value},
        {u"original"_s, before},
        {u"changed"_s, value != before || value.isNull() != before.isNull()},
    };
}

QVariantMap toMap(const Known &known, const PermissionSet &current, const PermissionSet &original)
{
    QVariantMap result = toMap(QString::fromLatin1(known.kind), QString::fromLatin1(known.name), current, original);
    result[u"glyph"_s] = QString::fromLatin1(known.glyph);
    result[u"title"_s] = known.title.toString();
    result[u"detail"_s] = known.detail.toString();
    return result;
}
}

PermissionSet::PermissionSet(const QString &text)
{
    merge(text);
}

void PermissionSet::merge(const QString &text)
{
    const KeyFile file = parse(text.toUtf8());
    if (!file) {
        return;
    }
    for (const QString &kind : listKinds()) {
        const QStringList entries = list(file.get(), kind);
        for (const QString &one : entries) {
            if (entry(kind, one).reset) {
                m_values[kind].clear();
            }
        }
        for (const QString &one : entries) {
            const Entry said = entry(kind, one);
            if (!said.reset && !said.name.isEmpty()) {
                m_values[kind][said.name] = said.value;
            }
        }
    }
    for (const auto kind : {"session"_L1, "system"_L1, "environment"_L1}) {
        m_values[kind].insert(group(file.get(), groupOf(kind)));
    }
    const QStringList unset = list(file.get(), s_unset);
    for (const QString &name : unset) {
        m_values[u"environment"_s].remove(name);
    }
}

QString PermissionSet::nothing(const QString &kind)
{
    return kind == "environment"_L1 ? QString() : kind == "session"_L1 || kind == "system"_L1 ? u"none"_s : u"off"_s;
}

QString PermissionSet::value(const QString &kind, const QString &name) const
{
    return m_values.value(kind).value(name, nothing(kind));
}

QMap<QString, QString> PermissionSet::all(const QString &kind) const
{
    return m_values.value(kind);
}

bool PermissionSet::isOn(const QString &kind, const QString &name) const
{
    return value(kind, name) != nothing(kind);
}

bool PermissionSet::isValid(const QString &kind, const QString &name, const QString &value)
{
    static const QRegularExpression word(u"^[a-z0-9][a-z0-9-]*$"_s);
    static const QRegularExpression service(u"^[A-Za-z_][A-Za-z0-9_-]*(\\.[A-Za-z0-9_-]+)+(\\.\\*)?$"_s);
    static const QRegularExpression variable(u"^[A-Za-z_][A-Za-z0-9_]*$"_s);
    // The colon and the backslash would have to be written in another way.
    static const QRegularExpression folder(u"^(home|host|host-os|host-etc|host-root|xdg-[a-z-]+(/[^:\\\\]+)?|[~/][^:\\\\]*)$"_s);
    static const QRegularExpression control(u"[\\x00-\\x1f;]"_s);
    if (name.contains(control)) {
        return false;
    }
    if (kind == "session"_L1 || kind == "system"_L1) {
        return service.match(name).hasMatch() && QStringList{u"none"_s, u"see"_s, u"talk"_s, u"own"_s}.contains(value);
    }
    if (kind == "environment"_L1) {
        return variable.match(name).hasMatch() && !value.contains(u'\n');
    }
    if (kind == "filesystems"_L1) {
        return folder.match(name).hasMatch() && !name.split(u'/').contains(".."_L1) && QStringList{u"off"_s, u"ro"_s, u"rw"_s, u"create"_s}.contains(value);
    }
    if (value != "on"_L1 && value != "off"_L1) {
        return false;
    }
    return kind == "persistent"_L1 ? !name.isEmpty() && !name.startsWith(u'/') && !name.startsWith(u'!') && !name.split(u'/').contains(".."_L1)
                                   : listKinds().contains(kind) && word.match(name).hasMatch();
}

Overrides::Overrides(const QString &user, const QString &system)
    : m_user(!user.isEmpty() ? user
                             : qEnvironmentVariable("FLATPAK_USER_DIR", QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/flatpak"_L1))
    , m_system(!system.isEmpty() ? system : qEnvironmentVariable("FLATPAK_SYSTEM_DIR", u"/var/lib/flatpak"_s))
{
}

QString Overrides::file(const QString &id) const
{
    return m_user + "/overrides/"_L1 + id;
}

PermissionSet Overrides::original(const QString &id, const QString &metadata) const
{
    PermissionSet set(metadata);
    const QStringList files{m_system + "/overrides/global"_L1, m_system + "/overrides/"_L1 + id, m_user + "/overrides/global"_L1};
    for (const QString &path : files) {
        set.merge(QString::fromUtf8(readAll(path)));
    }
    return set;
}

PermissionSet Overrides::current(const QString &id, const QString &metadata) const
{
    PermissionSet set = original(id, metadata);
    if (isApp(id)) {
        set.merge(QString::fromUtf8(readAll(file(id))));
    }
    return set;
}

QString Overrides::set(const QString &id, const QString &metadata, const QString &kind, const QString &name, const QString &value) const
{
    if (!isApp(id) || !PermissionSet::isValid(kind, name, value)) {
        return i18nc("@info:status", "“%1” is not valid", name);
    }
    const KeyFile changes = parse(readAll(file(id)));
    if (!changes) {
        return unreadable(file(id));
    }
    forget(changes.get(), kind, name, false);
    PermissionSet now = original(id, metadata);
    now.merge(text(changes.get()));
    const QString left = now.value(kind, name);
    if (left != value || left.isNull() != value.isNull()) {
        say(changes.get(), kind, name, value);
    }
    return write(file(id), changes.get());
}

QString Overrides::restore(const QString &id, const QString &kind, const QString &name) const
{
    if (!isApp(id)) {
        return i18nc("@info:status", "“%1” is not valid", id);
    }
    const KeyFile changes = parse(readAll(file(id)));
    if (!changes) {
        return unreadable(file(id));
    }
    forget(changes.get(), kind, name, true);
    return write(file(id), changes.get());
}

QString Overrides::restoreAll(const QString &id) const
{
    if (!isApp(id)) {
        return i18nc("@info:status", "“%1” is not valid", id);
    }
    QFile changes(file(id));
    return !changes.exists() || changes.remove() ? QString() : changes.errorString();
}

QVariantList Permissions::describe(const PermissionSet &set)
{
    QVariantList result;
    const auto add = [&result](int level, const QString &glyph, const QString &title, const QString &detail) {
        result.append(QVariantMap{{u"level"_s, level}, {u"glyph"_s, glyph}, {u"title"_s, title}, {u"detail"_s, detail}});
    };
    const auto services = [&set](const QString &kind) {
        QStringList names;
        const auto all = set.all(kind);
        for (auto it = all.begin(); it != all.end(); ++it) {
            if (*it == "talk"_L1 || *it == "own"_L1) {
                names.append(it.key());
            }
        }
        return names;
    };

    const QStringList talks = services(u"session"_s);
    if (talks.contains("org.freedesktop.Flatpak"_L1)) {
        add(2,
            u"object-unlocked"_s,
            i18nc("@title permission", "Leave the sandbox"),
            i18nc("@info permission", "It can run any program of the computer, as if it were not isolated"));
    }
    const auto places = set.all(u"filesystems"_s);
    const auto can = [&](const QString &place) {
        return set.isOn(u"filesystems"_s, place);
    };
    const auto changes = [&](const QString &place) {
        return can(place) && set.value(u"filesystems"_s, place) != "ro"_L1;
    };
    const bool everything = can(u"host"_s) || can(u"/"_s);
    const bool home = can(u"home"_s);
    if (everything) {
        const bool writes = changes(u"host"_s) || changes(u"/"_s);
        add(2,
            u"drive-harddisk"_s,
            i18nc("@title permission", "All your files"),
            writes                   ? i18nc("@info permission", "It can read, change and delete them")
                : changes(u"home"_s) ? i18nc("@info permission", "It can read them, and change those of your personal folder")
                                     : i18nc("@info permission", "It can read them, but not change them"));
    } else if (home) {
        add(2,
            u"document-open-folder"_s,
            i18nc("@title permission", "Your personal folder"),
            changes(u"home"_s) ? i18nc("@info permission", "It can read, change and delete them")
                               : i18nc("@info permission", "It can read them, but not change them"));
    }
    QStringList folders;
    for (auto it = places.begin(); it != places.end(); ++it) {
        if (*it == "off"_L1 || QStringList{u"host"_s, u"home"_s, u"/"_s}.contains(it.key()) || isUsual(it.key())) {
            continue;
        }
        folders.append(*it == "ro"_L1 ? i18nc("@info permission, %1 is a folder", "%1 (only reading)", folderName(it.key())) : folderName(it.key()));
    }
    if (!folders.isEmpty() && !everything && !home) {
        add(1, u"document-open-folder"_s, i18nc("@title permission", "Some of your folders"), folders.join(u", "_s));
    }
    if (set.isOn(u"sockets"_s, u"system-bus"_s) || set.isOn(u"sockets"_s, u"session-bus"_s)) {
        add(2,
            u"system-run"_s,
            i18nc("@title permission", "All the services"),
            i18nc("@info permission", "It can talk to any program and service of the computer"));
    } else if (const QStringList names = services(u"system"_s); !names.isEmpty()) {
        add(1, u"system-run"_s, i18nc("@title permission", "Some services of the system"), names.join(u", "_s));
    }
    if (set.isOn(u"sockets"_s, u"ssh-auth"_s) || set.isOn(u"sockets"_s, u"gpg-agent"_s)) {
        add(2, u"dialog-password"_s, i18nc("@title permission", "Your keys"), i18nc("@info permission", "It can use your SSH or GPG keys while it is open"));
    }
    if (std::ranges::any_of(talks, [](const QString &name) {
            return name == "org.freedesktop.secrets"_L1 || name.startsWith("org.kde.kwalletd"_L1);
        })) {
        add(1,
            u"wallet-open"_s,
            i18nc("@title permission", "Saved passwords"),
            i18nc("@info permission", "It can use the wallet of the system, where other programs keep them too"));
    }
    if (set.isOn(u"devices"_s, u"all"_s)) {
        add(1, u"camera-video"_s, i18nc("@title permission", "All devices"), i18nc("@info permission", "Such as cameras, controllers and USB keys"));
    } else if (set.isOn(u"devices"_s, u"input"_s) || set.isOn(u"devices"_s, u"usb"_s)) {
        add(1, u"input-gamepad"_s, i18nc("@title permission", "Some devices"), i18nc("@info permission", "Controllers, keyboards or USB devices"));
    }
    if (set.isOn(u"features"_s, u"bluetooth"_s)) {
        add(1, u"network-bluetooth"_s, i18nc("@title permission", "Bluetooth"), i18nc("@info permission", "It can use it directly"));
    }
    if (set.isOn(u"sockets"_s, u"x11"_s) && !set.isOn(u"sockets"_s, u"fallback-x11"_s) && !set.isOn(u"sockets"_s, u"wayland"_s)) {
        add(1,
            u"video-display"_s,
            i18nc("@title permission", "Old window system"),
            i18nc("@info permission", "It uses X11, where programs can see what is typed in other X11 programs"));
    }
    if (set.isOn(u"sockets"_s, u"pulseaudio"_s)) {
        add(0, u"audio-volume-high"_s, i18nc("@title permission", "Sound"), i18nc("@info permission", "It can play sound, and use the microphone"));
    }
    if (set.isOn(u"shared"_s, u"network"_s)) {
        add(0, u"globe"_s, i18nc("@title permission", "Network"), i18nc("@info permission", "It can connect to the Internet and to your local network"));
    } else {
        add(0, u"network-disconnect"_s, i18nc("@title permission", "No network"), i18nc("@info permission", "It cannot connect to anything"));
    }
    if (!everything && !home && folders.isEmpty()) {
        add(0, u"security-high"_s, i18nc("@title permission", "No access to your files"), i18nc("@info permission", "Only to those that you open with it"));
    }
    std::ranges::stable_sort(result, std::greater{}, [](const QVariant &one) {
        return one.toMap().value(u"level"_s).toInt();
    });
    return result;
}

QVariantMap Permissions::report(const PermissionSet &current, const PermissionSet &original)
{
    int changed = 0;
    QStringList shown;
    const auto count = [&](const QVariantMap &one) {
        shown.append(one[u"kind"_s].toString() + u' ' + one[u"name"_s].toString());
        changed += one[u"changed"_s].toBool();
        return one;
    };
    QVariantList main;
    for (const Known &known : mainOnes()) {
        main.append(count(toMap(known, current, original)));
    }
    /** What is said about this kind and is not shown yet: also what has been taken away, to be able to give it back. */
    const auto rest = [&](const QString &kind) {
        QStringList names = current.all(kind).keys() + original.all(kind).keys();
        names.sort();
        names.removeDuplicates();
        QVariantList result;
        for (const QString &name : std::as_const(names)) {
            const bool any = current.isOn(kind, name) || original.isOn(kind, name) || kind == "environment"_L1;
            if (any && !shown.contains(kind + u' ' + name)) {
                result.append(count(toMap(kind, name, current, original)));
            }
        }
        return result;
    };
    const QVariantList folders = rest(u"filesystems"_s);
    QVariantList groups;
    const auto addGroup = [&](const QString &kind, const QString &glyph, const QString &title, const QString &detail, const QVariantList &entries) {
        groups.append(QVariantMap{{u"kind"_s, kind}, {u"glyph"_s, glyph}, {u"title"_s, title}, {u"detail"_s, detail}, {u"entries"_s, entries}});
    };
    const auto ofKinds = [&](const QStringList &kinds) {
        QVariantList result;
        for (const Known &known : switches()) {
            if (kinds.contains(QLatin1StringView(known.kind))) {
                result.append(count(toMap(known, current, original)));
            }
        }
        for (const QString &kind : kinds) {
            result += rest(kind);
        }
        return result;
    };
    addGroup(u"connections"_s,
             u"video-display"_s,
             i18nc("@title:group permissions", "Windows and connections"),
             i18nc("@info", "How it shows its windows, and what it talks to"),
             ofKinds({u"sockets"_s, u"shared"_s}));
    addGroup(u"devices"_s,
             u"input-gamepad"_s,
             i18nc("@title:group permissions", "Devices"),
             i18nc("@info", "Graphics card, controllers and USB"),
             ofKinds({u"devices"_s}));
    addGroup(u"features"_s,
             u"preferences-other"_s,
             i18nc("@title:group permissions", "Special features"),
             i18nc("@info", "What the system does not usually let programs do"),
             ofKinds({u"features"_s}));
    addGroup(u"session"_s,
             u"system-run"_s,
             i18nc("@title:group permissions", "Services of your session"),
             i18nc("@info", "Other programs that it can talk to, by their D-Bus name"),
             rest(u"session"_s));
    addGroup(u"system"_s,
             u"computer"_s,
             i18nc("@title:group permissions", "Services of the system"),
             i18nc("@info", "Services of the computer that it can talk to, by their D-Bus name"),
             rest(u"system"_s));
    addGroup(u"persistent"_s,
             u"document-open-folder"_s,
             i18nc("@title:group permissions", "Folders that it keeps"),
             i18nc("@info", "It thinks that they are in your personal folder, but they are its own"),
             rest(u"persistent"_s));
    addGroup(u"environment"_s,
             u"code-context"_s,
             i18nc("@title:group permissions", "Environment variables"),
             i18nc("@info", "Settings that it reads when it opens"),
             rest(u"environment"_s));

    const QVariantList summary = describe(current);
    return {
        {u"level"_s, summary.isEmpty() ? 0 : summary[0].toMap()[u"level"_s].toInt()},
        {u"summary"_s, summary},
        {u"main"_s, main},
        {u"folders"_s, folders},
        {u"groups"_s, groups},
        {u"changed"_s, changed},
    };
}
