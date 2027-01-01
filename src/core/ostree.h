#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <chrono>
#include <functional>

/**
 * Talks to rpm-ostree for an image-based system: status, package layering and system updates.
 * Keeps a single operation running at a time and watches external transactions started elsewhere.
 */
class Ostree : public QObject
{
    Q_OBJECT
public:
    struct Change {
        enum class Kind {
            Upgraded,
            Downgraded,
            Added,
            Removed,
        };
        Kind kind = Kind::Upgraded;
        QString name;
        QString from;
        QString to;
        bool operator==(const Change &) const = default;
    };

    struct Update {
        bool available = false;
        bool newBase = false;
        QString version;
        QList<Change> changes;
        int securityFixes = 0;
        bool operator==(const Update &) const = default;
    };

    struct Status {
        bool valid = false;
        bool busy = false; ///< another rpm-ostree transaction is running
        bool restartPending = false;
        QStringList requested; ///< packages in the version that starts next
        QStringList current; ///< packages in the version that is running
        Update update;
        bool operator==(const Status &) const = default;
    };

    enum class Activity {
        Idle,
        Checking,
        Applying,
        Upgrading,
    };

    /** @param marker is a file that only exists in an ostree-booted system. */
    explicit Ostree(const QString &marker = QStringLiteral("/run/ostree-booted"),
                    std::chrono::milliseconds pollInterval = std::chrono::seconds(3),
                    QObject *parent = nullptr);

    bool isAvailable() const;
    Activity activity() const;
    /** True while an operation started here or by another program is running. */
    bool isBusy() const;
    /** True while a change started here (packages or update) is running. */
    bool isChanging() const;
    /** True while another program holds the rpm-ostree transaction lock. */
    bool isExternalBusy() const;
    const Status &status() const;
    QString step() const;
    QString checkError() const;
    QDateTime lastCheck() const;

    void refresh();
    void checkUpdates();
    void applyChanges(const QStringList &install, const QStringList &remove);
    void upgrade();
    void cancel();

    static Status parseStatus(const QByteArray &json);
    static QStringList changeArguments(const QStringList &install, const QStringList &remove);

Q_SIGNALS:
    void changed();
    void changesApplied();
    void failed(const QString &message);

private:
    using Done = std::function<void(int exitCode, const QByteArray &output, const QString &error)>;

    void run(const QStringList &arguments, const Done &done, bool withSteps = false);
    void readStatus(const std::function<void()> &after = {});

    const bool m_available;
    Status m_status;
    Activity m_activity = Activity::Idle;
    QString m_step;
    QString m_checkError;
    QDateTime m_lastCheck;
    QTimer m_pollTimer;
    quint64 m_statusGeneration = 0;
    bool m_refreshing = false;
    bool m_cancelled = false;
};
