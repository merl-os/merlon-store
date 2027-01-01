#include "ostree.h"

#include <KLocalizedString>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace
{
const auto s_ostree = u"rpm-ostree"_s;
/** What rpm-ostree returns when there is nothing new to update. */
constexpr int s_unchanged = 77;
constexpr int s_securityAdvisory = 1;

QStringList strings(const QJsonValue &value)
{
    return value.toVariant().toStringList();
}

QString versionOf(const QJsonValue &value)
{
    return value.isArray() ? value.toArray().first().toString() : value.toString();
}
}

Ostree::Ostree(const QString &marker, std::chrono::milliseconds pollInterval, QObject *parent)
    : QObject(parent)
    , m_available(QFileInfo::exists(marker) && !QStandardPaths::findExecutable(s_ostree).isEmpty())
{
    m_pollTimer.setSingleShot(true);
    m_pollTimer.setInterval(pollInterval);
    connect(&m_pollTimer, &QTimer::timeout, this, &Ostree::refresh);
    if (m_available) {
        refresh();
    }
}

bool Ostree::isAvailable() const
{
    return m_available;
}

Ostree::Activity Ostree::activity() const
{
    return m_activity;
}

bool Ostree::isBusy() const
{
    return m_activity != Activity::Idle || m_status.busy;
}

bool Ostree::isChanging() const
{
    return m_activity == Activity::Applying || m_activity == Activity::Upgrading;
}

bool Ostree::isExternalBusy() const
{
    return m_activity == Activity::Idle && m_status.busy;
}

const Ostree::Status &Ostree::status() const
{
    return m_status;
}

QString Ostree::step() const
{
    return m_step;
}

QString Ostree::checkError() const
{
    return m_checkError;
}

QDateTime Ostree::lastCheck() const
{
    return m_lastCheck;
}

void Ostree::run(const QStringList &arguments, const Done &done, bool withSteps)
{
    auto process = new QProcess(this);
    // What rpm-ostree prints is parsed here, and in English it does not change with the account.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"LC_ALL"_s, u"C.UTF-8"_s);
    process->setProcessEnvironment(environment);
    process->setStandardInputFile(QProcess::nullDevice());
    if (withSteps) {
        connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
            while (process->canReadLine()) {
                if (const QString line = QString::fromUtf8(process->readLine()).trimmed(); !line.isEmpty()) {
                    m_step = line;
                }
            }
            Q_EMIT changed();
        });
    }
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
    process->start(s_ostree, arguments);
}

Ostree::Status Ostree::parseStatus(const QByteArray &json)
{
    Status status;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonArray deployments = root["deployments"_L1].toArray();
    status.busy = !root["transaction"_L1].isNull() && !root["transaction"_L1].isUndefined();
    if (deployments.isEmpty()) {
        return status;
    }
    status.valid = true;
    // The first one is that of the next time that the computer starts.
    const QJsonObject next = deployments.first().toObject();
    status.requested = strings(next["requested-packages"_L1]);
    status.restartPending = !next["booted"_L1].toBool();
    for (const QJsonValue &deployment : deployments) {
        if (deployment["booted"_L1].toBool()) {
            status.current = strings(deployment["requested-packages"_L1]);
        }
    }

    const QJsonObject update = root["cached-update"_L1].toObject();
    const QString baseChecksum = next["base-checksum"_L1].toString();
    const QString installedBase = baseChecksum.isEmpty() ? next["checksum"_L1].toString() : baseChecksum;
    const QString updateChecksum = update["checksum"_L1].toString();
    // Once it is installed it stays in cached-update until the computer restarts.
    if (update.isEmpty() || (status.restartPending && !updateChecksum.isEmpty() && updateChecksum == installedBase)) {
        return status;
    }

    Update parsed;
    parsed.newBase = update["ref-has-new-commit"_L1].toBool();
    parsed.version = update["version"_L1].toString();
    const QJsonObject diff = update["rpm-diff"_L1].toObject();
    for (const auto &[key, kind] : std::initializer_list<std::pair<QLatin1StringView, Change::Kind>>{
             {"upgraded"_L1, Change::Kind::Upgraded},
             {"downgraded"_L1, Change::Kind::Downgraded},
         }) {
        for (const QJsonValue &value : diff[key].toArray()) {
            const QJsonArray package = value.toArray();
            if (package.size() >= 4) {
                parsed.changes.append({kind, package[1].toString(), versionOf(package[2]), versionOf(package[3])});
            }
        }
    }
    for (const QJsonValue &value : diff["added"_L1].toArray()) {
        const QJsonArray package = value.toArray();
        if (package.size() >= 3) {
            parsed.changes.append({Change::Kind::Added, package[1].toString(), {}, versionOf(package[2])});
        }
    }
    for (const QJsonValue &value : diff["removed"_L1].toArray()) {
        const QJsonArray package = value.toArray();
        if (package.size() >= 2) {
            parsed.changes.append({Change::Kind::Removed, package[1].toString(), {}, {}});
        }
    }
    if (!parsed.newBase && parsed.changes.isEmpty()) {
        return status;
    }
    for (const QJsonValue &value : update["advisories"_L1].toArray()) {
        const QJsonArray advisory = value.toArray();
        if (advisory.size() >= 2 && advisory[1].toInt() == s_securityAdvisory) {
            ++parsed.securityFixes;
        }
    }
    parsed.available = true;
    status.update = parsed;
    return status;
}

QStringList Ostree::changeArguments(const QStringList &install, const QStringList &remove)
{
    if (install.isEmpty()) {
        return QStringList{u"uninstall"_s, u"--idempotent"_s, u"--assumeyes"_s} + remove;
    }
    QStringList arguments{u"install"_s, u"--idempotent"_s, u"--assumeyes"_s};
    for (const QString &name : remove) {
        arguments.append("--uninstall="_L1 + name);
    }
    return arguments + install;
}

void Ostree::readStatus(const std::function<void()> &after)
{
    const quint64 generation = ++m_statusGeneration;
    run({u"status"_s, u"--json"_s}, [this, generation, after](int, const QByteArray &output, const QString &) {
        m_refreshing = false;
        if (generation == m_statusGeneration) {
            if (const Status parsed = parseStatus(output); parsed.valid) {
                m_status = parsed;
            }
        }
        if (after) {
            after();
        }
        if (m_activity == Activity::Idle && m_status.busy) {
            m_pollTimer.start();
        } else {
            m_pollTimer.stop();
        }
        Q_EMIT changed();
    });
}

void Ostree::refresh()
{
    if (!m_available || m_activity != Activity::Idle || m_refreshing) {
        return;
    }
    m_refreshing = true;
    readStatus();
}

void Ostree::checkUpdates()
{
    if (!m_available || isBusy()) {
        return;
    }
    m_pollTimer.stop();
    m_activity = Activity::Checking;
    m_checkError.clear();
    Q_EMIT changed();
    run({u"upgrade"_s, u"--check"_s}, [this](int exitCode, const QByteArray &, const QString &error) {
        if (exitCode == 0 || exitCode == s_unchanged) {
            m_lastCheck = QDateTime::currentDateTime();
        } else {
            m_checkError = error;
        }
        readStatus([this] {
            m_activity = Activity::Idle;
        });
    });
}

void Ostree::applyChanges(const QStringList &install, const QStringList &remove)
{
    if (!m_available || isBusy() || (install.isEmpty() && remove.isEmpty())) {
        return;
    }
    m_pollTimer.stop();
    m_activity = Activity::Applying;
    m_cancelled = false;
    m_step.clear();
    Q_EMIT changed();
    run(
        changeArguments(install, remove),
        [this](int exitCode, const QByteArray &, const QString &error) {
            const bool succeeded = exitCode == 0;
            const bool cancelled = m_cancelled;
            readStatus([this, succeeded, cancelled, error] {
                m_activity = Activity::Idle;
                m_step.clear();
                if (succeeded) {
                    Q_EMIT changesApplied();
                } else if (!cancelled) {
                    Q_EMIT failed(i18nc("@info:status", "The system was not changed: %1", error));
                }
            });
        },
        true);
}

void Ostree::upgrade()
{
    if (!m_available || isBusy()) {
        return;
    }
    m_pollTimer.stop();
    m_activity = Activity::Upgrading;
    m_cancelled = false;
    m_step.clear();
    m_checkError.clear();
    Q_EMIT changed();
    run(
        {u"upgrade"_s},
        [this](int exitCode, const QByteArray &, const QString &error) {
            const bool succeeded = exitCode == 0 || exitCode == s_unchanged;
            const bool cancelled = m_cancelled;
            readStatus([this, succeeded, cancelled, error] {
                m_activity = Activity::Idle;
                m_step.clear();
                if (!succeeded && !cancelled) {
                    Q_EMIT failed(i18nc("@info:status", "The system was not changed: %1", error));
                }
            });
        },
        true);
}

void Ostree::cancel()
{
    if (isChanging()) {
        m_cancelled = true;
        run({u"cancel"_s}, [](int, const QByteArray &, const QString &) { });
    }
}
