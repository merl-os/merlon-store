#include "updatenotice.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QProcess>
#include <QTimer>

#include <chrono>

using namespace Qt::StringLiterals;

namespace
{
const auto s_service = u"org.freedesktop.Notifications"_s;
const auto s_path = u"/org/freedesktop/Notifications"_s;
const auto s_group = u"Updates"_s;
constexpr int s_named = 3;
/** Somebody has to be there for the button to do something. */
constexpr auto s_wait = std::chrono::minutes(10);
}

UpdateNotice::UpdateNotice(QObject *parent)
    : QObject(parent)
{
    connect(&m_library, &Library::changed, this, &UpdateNotice::look);
}

void UpdateNotice::start(const QStringList &remoteFiles)
{
    m_library.start(remoteFiles);
}

QString UpdateNotice::names(const QVariantList &updates)
{
    QStringList names;
    for (const QVariant &update : updates) {
        names.append(update.toMap()[u"name"_s].toString());
    }
    const qsizetype more = names.size() - s_named;
    if (more <= 0) {
        return names.join(u", "_s);
    }
    return i18ncp("@info %2 is a list of applications", "%2 and one more", "%2 and %1 more", int(more), names.first(s_named).join(u", "_s));
}

void UpdateNotice::look()
{
    if (m_looked || m_library.isChecking()) {
        return;
    }
    m_looked = true;
    const QVariantList updates = m_library.updates();
    QStringList which;
    for (const QVariant &update : updates) {
        // The version is that of what is installed: when it is updated and there is another one, this changes.
        const QVariantMap map = update.toMap();
        which.append(map[u"ref"_s].toString() + u' ' + map[u"time"_s].toString() + map[u"components"_s].toString());
    }
    which.sort();
    const KConfigGroup group(KSharedConfig::openStateConfig(), s_group);
    const bool said = group.readEntry("Notified", QStringList()) == which;
    // Without network nothing is known, and nothing is forgotten.
    if (said || !m_library.checkError().isEmpty()) {
        Q_EMIT finished();
        return;
    }
    if (updates.isEmpty()) {
        remember({});
        Q_EMIT finished();
        return;
    }
    notify(updates, which);
}

void UpdateNotice::remember(const QStringList &which)
{
    // It is written to the disk when the program ends.
    KConfigGroup(KSharedConfig::openStateConfig(), s_group).writeEntry("Notified", which);
}

void UpdateNotice::notify(const QVariantList &updates, const QStringList &which)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(s_service, s_path, s_service, u"ActivationToken"_s, this, SLOT(allowed(uint, QString)));
    bus.connect(s_service, s_path, s_service, u"ActionInvoked"_s, this, SLOT(invoked(uint, QString)));
    bus.connect(s_service, s_path, s_service, u"NotificationClosed"_s, this, SLOT(closed(uint)));
    auto message = QDBusMessage::createMethodCall(s_service, s_path, s_service, u"Notify"_s);
    message.setArguments({
        i18nc("@title application name", "Store"),
        0U,
        u"appstore"_s,
        i18ncp("@title:window notification", "There is an update", "There are %1 updates", int(updates.size())),
        names(updates).toHtmlEscaped(),
        QStringList{u"default"_s, i18nc("@action:button opens the library", "See updates")},
        QVariantMap{{u"desktop-entry"_s, u"appstore"_s}},
        -1,
    });
    auto watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, which] {
        const QDBusPendingReply<uint> reply = *watcher;
        if (reply.isError()) {
            qWarning("%s", qPrintable(reply.error().message()));
            Q_EMIT finished();
            return;
        }
        m_id = reply.value();
        remember(which);
        QTimer::singleShot(s_wait, this, &UpdateNotice::finished);
    });
}

void UpdateNotice::allowed(uint id, const QString &token)
{
    if (id == m_id) {
        m_token = token;
    }
}

void UpdateNotice::invoked(uint id, const QString &action)
{
    Q_UNUSED(action)
    if (id == m_id) {
        // Out of the service that this is part of: it ends now, and everything in it with it.
        QStringList arguments{u"--user"_s, u"--collect"_s, u"--quiet"_s, u"--slice=app.slice"_s};
        if (!m_token.isEmpty()) {
            arguments.append("--setenv=XDG_ACTIVATION_TOKEN="_L1 + m_token);
        }
        const QString program = QCoreApplication::applicationFilePath();
        if (!QProcess::startDetached(u"systemd-run"_s, arguments + QStringList{program, u"library"_s})) {
            QProcess::startDetached(program, {u"library"_s});
        }
        Q_EMIT finished();
    }
}

void UpdateNotice::closed(uint id)
{
    if (id == m_id) {
        // Its button also closes it, and the order is not known.
        QTimer::singleShot(std::chrono::seconds(1), this, &UpdateNotice::finished);
    }
}
