#include "permissions.h"

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <QHash>
#include <QStringList>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
QHash<QString, QString> readGroup(const QString &text, const QString &group)
{
    QHash<QString, QString> result;
    bool inside = false;
    const auto lines = QStringView(text).split(u'\n');
    for (QStringView line : lines) {
        line = line.trimmed();
        if (line.startsWith(u'[')) {
            inside = line.mid(1).chopped(1) == group;
        } else if (const qsizetype equals = line.indexOf(u'='); inside && equals > 0) {
            result.insert(line.first(equals).toString(), line.mid(equals + 1).toString());
        }
    }
    return result;
}
}

QVariantList Permissions::describe(const QString &metadata)
{
    QVariantList result;
    const auto add = [&result](int level, const QString &glyph, const QString &title, const QString &detail) {
        result.append(QVariantMap{{u"level"_s, level}, {u"glyph"_s, glyph}, {u"title"_s, title}, {u"detail"_s, detail}});
    };
    const auto context = readGroup(metadata, u"Context"_s);
    const auto list = [&context](const QString &key) {
        // "!x" takes away what the runtime gives.
        QStringList values = context.value(key).split(u';', Qt::SkipEmptyParts);
        values.removeIf([](const QString &value) {
            return value.startsWith(u'!');
        });
        return values;
    };
    const auto bus = readGroup(metadata, u"Session Bus Policy"_s);
    const auto systemBus = readGroup(metadata, u"System Bus Policy"_s);
    const QStringList sockets = list(u"sockets"_s);
    const QStringList devices = list(u"devices"_s);
    const QStringList shared = list(u"shared"_s);

    if (const QString policy = bus.value(u"org.freedesktop.Flatpak"_s); policy == "talk"_L1 || policy == "own"_L1) {
        add(2,
            u"utilities-terminal-symbolic"_s,
            i18nc("@title permission", "Leave the sandbox"),
            i18nc("@info permission", "It can run any program of the computer, as if it were not isolated"));
    }
    bool everything = false, home = false, readOnly = true;
    QStringList folders;
    for (const QString &entry : list(u"filesystems"_s)) {
        const QString place = entry.section(u':', 0, 0);
        const bool only = entry.endsWith(":ro"_L1);
        if (place == "host"_L1 || place == "/"_L1) {
            readOnly = everything ? readOnly && only : only;
            everything = true;
        } else if (place == "home"_L1 || place == "~"_L1) {
            if (!everything) {
                readOnly = home ? readOnly && only : only;
            }
            home = true;
        } else if (!place.startsWith("xdg-config/kdeglobals"_L1) && !place.startsWith("xdg-run/"_L1) && !place.startsWith("xdg-config/gtk"_L1)) {
            folders.append(place);
        }
    }
    if (everything || home) {
        add(2,
            u"folder-symbolic"_s,
            everything ? i18nc("@title permission", "All your files") : i18nc("@title permission", "Your personal folder"),
            readOnly ? i18nc("@info permission", "It can read them, but not change them") : i18nc("@info permission", "It can read, change and delete them"));
    } else if (!folders.isEmpty()) {
        static const QHash<QString, KLazyLocalizedString> names{
            {u"xdg-download"_s, kli18nc("@info folder", "Downloads")},
            {u"xdg-documents"_s, kli18nc("@info folder", "Documents")},
            {u"xdg-pictures"_s, kli18nc("@info folder", "Pictures")},
            {u"xdg-music"_s, kli18nc("@info folder", "Music")},
            {u"xdg-videos"_s, kli18nc("@info folder", "Videos")},
            {u"xdg-desktop"_s, kli18nc("@info folder", "Desktop")},
        };
        QStringList shown;
        for (const QString &folder : std::as_const(folders)) {
            const auto name = names.constFind(folder);
            shown.append(name != names.constEnd() ? name->toString() : folder);
        }
        shown.removeDuplicates();
        add(1, u"folder-symbolic"_s, i18nc("@title permission", "Some of your folders"), shown.join(u", "_s));
    }
    if (devices.contains(u"all"_s)) {
        add(1, u"camera-web"_s, i18nc("@title permission", "All devices"), i18nc("@info permission", "Such as cameras, controllers and USB keys"));
    }
    if (sockets.contains(u"x11"_s) && !sockets.contains(u"fallback-x11"_s) && !sockets.contains(u"wayland"_s)) {
        add(1,
            u"video-display"_s,
            i18nc("@title permission", "Old window system"),
            i18nc("@info permission", "It uses X11, where programs can see what is typed in other X11 programs"));
    }
    if (sockets.contains(u"system-bus"_s) || sockets.contains(u"session-bus"_s)) {
        add(2,
            u"system-run"_s,
            i18nc("@title permission", "All the services"),
            i18nc("@info permission", "It can talk to any program and service of the computer"));
    } else if (!systemBus.isEmpty()) {
        add(1, u"system-run"_s, i18nc("@title permission", "Some services of the system"), QStringList(systemBus.keys()).join(u", "_s));
    }
    if (sockets.contains(u"pulseaudio"_s)) {
        add(0, u"audio-volume-high"_s, i18nc("@title permission", "Sound"), i18nc("@info permission", "It can play sound, and use the microphone"));
    }
    if (shared.contains(u"network"_s)) {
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
