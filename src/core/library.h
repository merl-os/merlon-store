#pragma once

#include "flatpakworker.h"
#include "permissions.h"

#include <QHash>
#include <QObject>
#include <QThread>
#include <QUrl>
#include <QVariantList>

/**
 * What is installed, what is being installed and what can be updated. The work is done by two FlatpakWorker, each in its
 * thread: one for the jobs and another for the questions, so that a long download does not leave these without an answer.
 */
class Library : public QObject
{
    Q_OBJECT
    /** Changes whenever state() or any of the lists may say something else. */
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    /** Programs, by name. Maps with: id, name, version, remote, user, ref, size, sizeText, date. */
    Q_PROPERTY(QVariantList installed READ installed NOTIFY changed)
    /** The same, for those that have a new version and are not already in a job. That of the shared components is a single one, without id. */
    Q_PROPERTY(QVariantList updates READ updates NOTIFY changed)
    /** Under way, waiting and finished a while ago, newest first. Maps with: number, id, name, kind, state, progress, error. */
    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY changed)
    /** Of those jobs, how many are not finished. */
    Q_PROPERTY(int active READ active NOTIFY changed)
    Q_PROPERTY(bool checking READ isChecking NOTIFY changed)
    Q_PROPERTY(QString checkError READ checkError NOTIFY changed)
    Q_PROPERTY(QString lastCheck READ lastCheck NOTIFY changed)
    /** For the whole computer, and not only for this account. */
    Q_PROPERTY(bool everyone READ isForEveryone WRITE setForEveryone NOTIFY everyoneChanged)
    /** Maps with: name, title, url, user, enabled. */
    Q_PROPERTY(QVariantList remotes READ remotes NOTIFY remotesChanged)
    /** Changes whenever permissions() may say something else. */
    Q_PROPERTY(int permissionsRevision READ permissionsRevision NOTIFY permissionsChanged)
public:
    /** The parameters are those of FlatpakWorker. */
    explicit Library(const QString &userFolder = {}, bool withSystem = true, QObject *parent = nullptr);
    ~Library() override;

    /** @param remoteFiles .flatpakrepo files of the remotes that this account has to have */
    void start(const QStringList &remoteFiles);

    int revision() const;
    QVariantList installed() const;
    QVariantList updates() const;
    QVariantList jobs() const;
    int active() const;
    bool isChecking() const;
    QString checkError() const;
    QString lastCheck() const;
    bool isForEveryone() const;
    void setForEveryone(bool everyone);
    QVariantList remotes() const;

    /**
     * A map with state: "none", "installed", "update", "queued", "working" (with progress, from 0 to 1, or negative if it is
     * not known, and kind) or "failed" (with error).
     */
    Q_INVOKABLE QVariantMap state(const QString &id) const;
    /** Where it was installed from, or empty. */
    Q_INVOKABLE QString remoteOf(const QString &id) const;

    Q_INVOKABLE void install(const QString &id, const QString &name, const QString &remote, const QString &ref);
    /** @param withData also deletes what it has stored in this account */
    Q_INVOKABLE void remove(const QString &id, bool withData);
    /** @param id empty for the shared components */
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void cancel(quint64 number);
    Q_INVOKABLE void cancelApp(const QString &id);
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE void open(const QString &id);
    Q_INVOKABLE void check();
    /** Again, if the last time it could not. */
    void checkAgain();
    Q_INVOKABLE void setRemoteEnabled(const QString &name, bool enabled);
    /** The answer comes with detailsFound(). */
    Q_INVOKABLE void askDetails(const QString &id, const QString &remote, const QString &ref);

    /** What a program that is installed can do now; empty if it is not. @see Permissions::report */
    Q_INVOKABLE QVariantMap permissions(const QString &id) const;
    /** Of any kind of PermissionSet. It is used from the next time that the program is opened. */
    Q_INVOKABLE void setPermission(const QString &id, const QString &kind, const QString &name, const QString &value);
    Q_INVOKABLE bool isValidPermission(const QString &kind, const QString &name, const QString &value) const;
    /** As it came. */
    Q_INVOKABLE void restorePermission(const QString &id, const QString &kind, const QString &name);
    Q_INVOKABLE void restorePermissions(const QString &id);
    /** As Flatpak writes it: "~/Work" and not "file:///home/me/Work". */
    Q_INVOKABLE static QString folderOf(const QUrl &address);
    int permissionsRevision() const;

    static QString sizeText(qint64 size);

Q_SIGNALS:
    void changed();
    void remotesChanged();
    void everyoneChanged();
    void permissionsChanged();
    void remotesListed(const QList<RemoteInfo> &remotes);
    /** With: id, remote, download and installed (texts), permissions (@see Permissions::report), error. */
    void detailsFound(const QVariantMap &details);
    void failed(const QString &message);

private:
    enum State {
        Queued,
        Working,
        Done,
        Cancelled,
        Failed,
    };
    struct Job {
        FlatpakJob job;
        QString name;
        State state = Queued;
        double progress = -1;
        qint64 total = 0;
        QString error;
        bool withData = false;
    };

    void add(const FlatpakJob &job, const QString &name, bool withData = false);
    void finish(quint64 number, bool cancelled, const QString &error);
    void change();
    QString metadata(const QString &id) const;
    void permissionsWritten(const QString &error);
    Job *job(quint64 number);
    bool hasActiveJob(const InstalledRef &ref) const;
    const InstalledRef *find(const QString &id) const;
    template<typename Function>
    void ask(FlatpakWorker &worker, Function function);

    FlatpakWorker m_worker;
    FlatpakWorker m_reader;
    QThread m_thread;
    QThread m_readerThread;
    QList<InstalledRef> m_installed;
    QList<InstalledRef> m_updates;
    QList<RemoteInfo> m_remotes;
    QList<Job> m_jobs;
    QHash<QString, QString> m_detailIds; ///< by reference
    QDateTime m_checked;
    QString m_checkError;
    quint64 m_last = 0;
    int m_revision = 0;
    int m_permissionsRevision = 0;
    const Overrides m_overrides;
    bool m_checking = false;
    bool m_everyone = false;
};
