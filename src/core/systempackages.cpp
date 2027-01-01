#include "systempackages.h"

#include "library.h"

#include <KFormat>
#include <KLocalizedString>
#include <KOSRelease>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace
{
bool isName(const QString &name)
{
    static const QRegularExpression valid(u"^[A-Za-z0-9_][A-Za-z0-9_.+-]*$"_s);
    return valid.match(name).hasMatch();
}
}

SystemPackages::SystemPackages(const QString &cache, const QString &marker, QObject *parent)
    : QObject(parent)
    , m_ostree(marker)
    , m_catalog(cache)
{
    connect(&m_catalog, &Catalog::changed, this, &SystemPackages::change);
    connect(&m_ostree, &Ostree::changed, this, &SystemPackages::change);
    connect(&m_ostree, &Ostree::changesApplied, this, [this] {
        m_install.clear();
        m_remove.clear();
    });
    connect(&m_ostree, &Ostree::failed, this, &SystemPackages::failed);
}

bool SystemPackages::isAvailable() const
{
    return m_ostree.isAvailable();
}

SystemPackages::State SystemPackages::state() const
{
    return m_state;
}

QString SystemPackages::error() const
{
    return m_error;
}

QStringList SystemPackages::toInstall() const
{
    return m_install;
}

QStringList SystemPackages::toRemove() const
{
    return m_remove;
}

bool SystemPackages::isBusy() const
{
    return m_ostree.isBusy();
}

bool SystemPackages::isWorking() const
{
    return m_ostree.isChanging();
}

bool SystemPackages::isApplying() const
{
    return m_ostree.activity() == Ostree::Activity::Applying;
}

bool SystemPackages::isUpgrading() const
{
    return m_ostree.activity() == Ostree::Activity::Upgrading;
}

bool SystemPackages::isCheckingUpdates() const
{
    return m_ostree.activity() == Ostree::Activity::Checking;
}

bool SystemPackages::isExternalBusy() const
{
    return m_ostree.isExternalBusy();
}

QString SystemPackages::step() const
{
    return m_ostree.step();
}

bool SystemPackages::isRestartPending() const
{
    return m_ostree.status().restartPending;
}

QVariantMap SystemPackages::update() const
{
    const Ostree::Update &info = m_ostree.status().update;
    if (!info.available) {
        return {};
    }
    QStringList changes;
    changes.reserve(info.changes.size());
    for (const Ostree::Change &item : info.changes) {
        switch (item.kind) {
        case Ostree::Change::Kind::Upgraded:
        case Ostree::Change::Kind::Downgraded:
            changes << u"%1  %2 → %3"_s.arg(item.name, item.from, item.to);
            break;
        case Ostree::Change::Kind::Added:
            changes << i18nc("@info package and version that an update adds", "%1  %2 (new)", item.name, item.to);
            break;
        case Ostree::Change::Kind::Removed:
            changes << i18nc("@info package that an update removes", "%1 (removed)", item.name);
            break;
        }
    }
    QStringList detail;
    if (!changes.isEmpty()) {
        detail << i18ncp("@info", "%1 package", "%1 packages", int(changes.size()));
    }
    if (info.securityFixes > 0) {
        detail << i18ncp("@info", "%1 security fix", "%1 security fixes", info.securityFixes);
    }
    const QString osName = KOSRelease().name().isEmpty() ? i18nc("@info", "Operating system") : KOSRelease().name();
    const QString title = info.newBase ? (info.version.isEmpty() ? osName : i18nc("@info operating system and version", "%1, version %2", osName, info.version))
                                       : i18nc("@info packages that the user added to the system", "Packages added to the system");
    return {
        {u"available"_s, true},
        {u"newBase"_s, info.newBase},
        {u"title"_s, title},
        {u"detail"_s, detail.join(u"  ·  "_s)},
        {u"changes"_s, changes},
    };
}

QString SystemPackages::updateError() const
{
    return m_ostree.checkError();
}

QString SystemPackages::lastUpdateCheck() const
{
    const QDateTime checked = m_ostree.lastCheck();
    return checked.isValid() ? KFormat().formatRelativeDateTime(checked, QLocale::ShortFormat) : QString();
}

int SystemPackages::revision() const
{
    return m_revision;
}

void SystemPackages::change()
{
    ++m_revision;
    Q_EMIT changed();
}

void SystemPackages::run(const QString &program, const QStringList &arguments, const Done &done)
{
    auto process = new QProcess(this);
    // What they print is read here, and in English it does not change with the account.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"LC_ALL"_s, u"C.UTF-8"_s);
    process->setProcessEnvironment(environment);
    process->setStandardInputFile(QProcess::nullDevice());
    connect(process, &QProcess::finished, this, [process, done](int exitCode, QProcess::ExitStatus status) {
        process->deleteLater();
        const QStringList errors = QString::fromUtf8(process->readAllStandardError()).split(u'\n', Qt::SkipEmptyParts);
        static const QRegularExpression prefix(u"^\\s*error:\\s*"_s, QRegularExpression::CaseInsensitiveOption);
        done(status == QProcess::NormalExit ? exitCode : -1,
             process->readAllStandardOutput(),
             errors.isEmpty() ? QString() : errors.last().trimmed().remove(prefix));
    });
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            done(-1, {}, process->errorString());
        }
    });
    process->start(program, arguments);
}

void SystemPackages::load()
{
    m_ostree.refresh();
    if (m_state == Loading || m_state == Ready || !isAvailable()) {
        return;
    }
    m_state = Loading;
    m_error.clear();
    m_pending = 2;
    change();
    m_catalog.setSources({{u"/usr/share/swcatalog/xml/fedora.xml.gz"_s, u"/usr/share/swcatalog/icons/fedora"_s, {}}});
    const auto finish = [this] {
        if (--m_pending == 0) {
            m_state = m_packages.isEmpty() ? Failed : Ready;
        }
        change();
    };
    run(u"rpm"_s, {u"-qa"_s, u"--queryformat"_s, u"%{NAME}\\n"_s}, [this, finish](int, const QByteArray &output, const QString &) {
        const QStringList names = QString::fromUtf8(output).split(u'\n', Qt::SkipEmptyParts);
        m_base = QSet<QString>(names.begin(), names.end());
        finish();
    });
    // As this account: it downloads the lists to ~/.cache and does not need a password.
    run(u"dnf"_s,
        {u"repoquery"_s,
         u"--quiet"_s,
         u"--available"_s,
         u"--latest-limit=1"_s,
         u"--arch=%1,noarch"_s.arg(QSysInfo::currentCpuArchitecture()),
         u"--queryformat"_s,
         u"%{name}\\t%{evr}\\t%{repoid}\\t%{installsize}\\t%{summary}\\n"_s},
        [this, finish](int exitCode, const QByteArray &output, const QString &error) {
            m_packages = parsePackages(output);
            if (exitCode != 0 || m_packages.isEmpty()) {
                m_error = error;
            }
            finish();
        });
}

void SystemPackages::refresh()
{
    m_ostree.refresh();
}

QHash<QString, SystemPackages::Package> SystemPackages::parsePackages(const QByteArray &output)
{
    QHash<QString, Package> packages;
    const auto lines = QByteArrayView(output);
    for (qsizetype start = 0; start < lines.size();) {
        qsizetype end = lines.indexOf('\n', start);
        end = end < 0 ? lines.size() : end;
        const QStringList fields = QString::fromUtf8(lines.sliced(start, end - start)).split(u'\t');
        start = end + 1;
        if (fields.size() == 5 && isName(fields[0])) {
            packages.insert(fields[0], {fields[0], fields[1], fields[4], fields[2], fields[3].toLongLong()});
        }
    }
    return packages;
}

QVariantMap SystemPackages::package(const QString &name) const
{
    const Package package = m_packages.value(name);
    const App *app = m_catalog.find(name);
    const Ostree::Status &status = m_ostree.status();
    QString state = u"none"_s;
    if (m_install.contains(name)) {
        state = u"chosen"_s;
    } else if (m_remove.contains(name)) {
        state = u"removing"_s;
    } else if (status.requested.contains(name)) {
        state = status.current.contains(name) ? u"added"_s : u"adding"_s;
    } else if (m_base.contains(name)) {
        state = u"base"_s;
    }
    const QString icon = app ? app->icon : QString();
    return {
        {u"name"_s, name},
        {u"title"_s, app ? app->name : name},
        {u"summary"_s, app && !app->summary.isEmpty() ? app->summary : package.summary},
        {u"version"_s, package.version},
        {u"repository"_s, package.repository},
        {u"sizeText"_s, package.size > 0 ? Library::sizeText(package.size) : QString()},
        {u"icon"_s, icon.startsWith(u'/') ? QUrl::fromLocalFile(icon).toString() : icon},
        {u"state"_s, state},
        {u"exists"_s, m_packages.contains(name)},
    };
}

QVariantList SystemPackages::added() const
{
    QStringList names = m_ostree.status().requested;
    names.sort(Qt::CaseInsensitive);
    QVariantList result;
    for (const QString &name : std::as_const(names)) {
        result.append(package(name));
    }
    return result;
}

QStringList SystemPackages::search(const QString &query, int limit) const
{
    const QStringList words = Catalog::folded(query).split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return {};
    }
    std::vector<std::pair<double, QString>> found;
    for (const Package &package : m_packages) {
        App app;
        app.desktop = true;
        const App *known = m_catalog.find(package.name);
        const QString text =
            Catalog::folded(package.name + "\n\n"_L1 + (known ? known->name + u' ' + known->keywords.join(u' ') : QString()) + u'\n' + package.summary);
        if (double points = Catalog::score(app, text, words); points > 0) {
            // What is only there for others is hardly ever what one is looking for.
            static const QRegularExpression parts(u"-(devel|debuginfo|debugsource|doc|docs|libs|common|data|static|headers|tests?|langpack.*|javadoc)$"_s);
            points *= parts.matchView(package.name).hasMatch() ? 0.4 : 1;
            points += known ? 15 : 0;
            points -= double(package.name.size()) * 0.1;
            found.emplace_back(points, package.name);
        }
    }
    std::ranges::sort(found, [](const auto &a, const auto &b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    QStringList result;
    for (const auto &[points, name] : found) {
        if (result.size() >= limit) {
            break;
        }
        result.append(name);
    }
    return result;
}

QVariantList SystemPackages::suggestions() const
{
    struct Group {
        QString title;
        QString description;
        QString glyph;
        QStringList packages;
    };
    const QList<Group> groups{
        {i18nc("@title:group of system packages", "Virtual machines and containers"),
         i18nc("@info", "They need services of the system"),
         u"computer-symbolic"_s,
         {u"virt-manager"_s, u"libvirt-daemon-kvm"_s, u"distrobox"_s, u"podman-compose"_s}},
        {i18nc("@title:group of system packages", "Terminal"),
         i18nc("@info", "Shells and tools that are used from any terminal"),
         u"utilities-terminal-symbolic"_s,
         {u"zsh"_s, u"fish"_s, u"tmux"_s, u"htop"_s, u"neovim"_s, u"ripgrep"_s, u"fzf"_s}},
        {i18nc("@title:group of system packages", "Devices"),
         i18nc("@info", "What some hardware needs to work"),
         u"drive-removable-media-usb"_s,
         {u"android-tools"_s, u"solaar"_s, u"openrgb"_s, u"lm_sensors"_s, u"ddcutil"_s, u"nvtop"_s}},
        {i18nc("@title:group of system packages", "Network"),
         i18nc("@info", "They look at the network from inside the system"),
         u"globe"_s,
         {u"wireshark"_s, u"nmap"_s, u"tailscale"_s, u"iperf3"_s}},
    };
    QVariantList result;
    for (const Group &group : groups) {
        QStringList there;
        std::ranges::copy_if(group.packages, std::back_inserter(there), [this](const QString &name) {
            return m_packages.contains(name);
        });
        if (!there.isEmpty()) {
            result.append(QVariantMap{{u"title"_s, group.title}, {u"description"_s, group.description}, {u"glyph"_s, group.glyph}, {u"packages"_s, there}});
        }
    }
    return result;
}

void SystemPackages::choose(const QString &name)
{
    if (isWorking() || !isName(name)) {
        return;
    }
    if (m_remove.removeAll(name) == 0 && !m_install.contains(name) && !m_ostree.status().requested.contains(name)) {
        m_install.append(name);
    }
    change();
}

void SystemPackages::chooseRemoval(const QString &name)
{
    if (isWorking()) {
        return;
    }
    if (m_install.removeAll(name) == 0 && !m_remove.contains(name) && m_ostree.status().requested.contains(name)) {
        m_remove.append(name);
    }
    change();
}

void SystemPackages::forget(const QString &name)
{
    if (!isWorking()) {
        m_install.removeAll(name);
        m_remove.removeAll(name);
        change();
    }
}

void SystemPackages::forgetAll()
{
    if (!isWorking()) {
        m_install.clear();
        m_remove.clear();
        change();
    }
}

void SystemPackages::apply()
{
    m_ostree.applyChanges(m_install, m_remove);
}

void SystemPackages::checkUpdates()
{
    m_ostree.checkUpdates();
}

void SystemPackages::upgrade()
{
    m_ostree.upgrade();
}

void SystemPackages::cancel()
{
    m_ostree.cancel();
}

void SystemPackages::restart()
{
    const auto message = QDBusMessage::createMethodCall(u"org.kde.LogoutPrompt"_s, u"/LogoutPrompt"_s, u"org.kde.LogoutPrompt"_s, u"promptReboot"_s);
    QDBusConnection::sessionBus().asyncCall(message);
}
