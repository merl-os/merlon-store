#pragma once

#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QVariantMap>

#include <memory>

typedef struct _FlatpakInstallation FlatpakInstallation;
typedef struct _GCancellable GCancellable;

/** A program or a component that is installed. */
struct InstalledRef {
    QString ref; ///< app/org.kde.kate/x86_64/stable
    QString id;
    QString name;
    QString version;
    QString remote;
    bool app = true; ///< and not a component that programs share
    bool user = true; ///< only for this account, and not for the whole computer
    qint64 size = 0;
    QDateTime date;
    QString folder; ///< where its files are
    bool operator==(const InstalledRef &) const = default;
};
Q_DECLARE_METATYPE(InstalledRef)

struct RemoteInfo {
    QString name;
    QString title;
    QString url;
    bool user = true;
    bool enabled = true;
    QString catalogue; ///< the folder of its AppStream catalogue, which may not exist yet
    QDateTime refreshed; ///< when that was downloaded
    bool operator==(const RemoteInfo &) const = default;
};
Q_DECLARE_METATYPE(RemoteInfo)

struct FlatpakJob {
    enum Kind {
        Install,
        Update,
        Remove,
        Components, ///< updates all the components that programs share
    };
    quint64 number = 0;
    Kind kind = Install;
    QString id;
    QString ref;
    QString remote;
    bool user = true;
    bool operator==(const FlatpakJob &) const = default;
};
Q_DECLARE_METATYPE(FlatpakJob)

/**
 * All that is asked of libflatpak, one thing after another. It blocks: it lives in a thread of its own, and
 * is used with queued calls. Only cancel() and stop() can be called from anywhere.
 */
class FlatpakWorker : public QObject
{
    Q_OBJECT
public:
    /** @param userFolder where the programs of this account are; empty for the usual place, others for tests. */
    explicit FlatpakWorker(const QString &userFolder = {}, bool withSystem = true);
    ~FlatpakWorker() override;

    /** Adds to this account the remotes in these .flatpakrepo files that it does not have. */
    void addRemotes(const QStringList &files);
    void setRemoteEnabled(const QString &name, bool enabled);
    /** What is installed and which remotes there are. */
    void list();
    /** Downloads the catalogue of the remotes that are older than this. */
    void refreshCatalogues(const QDateTime &olderThan);
    void checkUpdates();
    void run(const FlatpakJob &job);
    /** Size and permissions, which are not in the catalogue. */
    void askDetails(const QString &remote, const QString &ref);

    /** Stops this job, or keeps it from starting. */
    void cancel(quint64 number);
    /** For closing: nothing else is downloaded for the questions. */
    void stop();

Q_SIGNALS:
    void remotesListed(const QList<RemoteInfo> &remotes);
    void installedListed(const QList<InstalledRef> &refs);
    /** @param error only if there is one that has never been downloaded: the old ones are still good. */
    void cataloguesRefreshed(const QString &error);
    /** With what has a new version; size is what has to be downloaded at most. */
    void updatesFound(const QList<InstalledRef> &refs, const QString &error);
    void progress(quint64 number, double fraction, qint64 total);
    /** @param error empty if it went well or was cancelled */
    void finished(quint64 number, bool cancelled, const QString &error);
    /** With: remote, ref, download, runtime (what it needs and is missing), installed, metadata (the text of the file), error. */
    void detailsFound(const QVariantMap &details);

private:
    struct Installation;
    /** Opened again each time: another program may have changed something. */
    std::vector<Installation> installations() const;
    std::vector<Installation> installation(bool user) const;
    /** What has to be downloaded for this runtime, or 0 if it is already installed. */
    qint64 missingSize(const QStringList &runtime) const;

    /** The components that only the program just removed used. Those that somebody installed on purpose are not among them. */
    static void removeUnused(const Installation &target, GCancellable *cancellable);

    const QString m_userFolder;
    const bool m_withSystem;
    QMutex m_mutex;
    quint64 m_running = 0;
    GCancellable *m_cancellable = nullptr;
    GCancellable *const m_stopped;
    QList<quint64> m_cancelled;
};
