#include "flatpakworker.h"

#include <flatpak.h>

#include <KLocalizedString>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QThread>

#include <vector>

using namespace Qt::StringLiterals;

namespace
{
template<typename T>
struct Unref {
    void operator()(T *object) const
    {
        g_object_unref(object);
    }
};
template<typename T>
using Object = std::unique_ptr<T, Unref<T>>;
struct FreeArray {
    void operator()(GPtrArray *array) const
    {
        g_ptr_array_unref(array);
    }
};
using Array = std::unique_ptr<GPtrArray, FreeArray>;

/** What GLib leaves when something goes wrong. */
class Error
{
public:
    Error() = default;
    Q_DISABLE_COPY_MOVE(Error)
    ~Error()
    {
        g_clear_error(&m_error);
    }
    GError **operator&()
    {
        g_clear_error(&m_error);
        return &m_error;
    }
    bool isCancelled() const
    {
        return g_error_matches(m_error, G_IO_ERROR, G_IO_ERROR_CANCELLED) || g_error_matches(m_error, FLATPAK_ERROR, FLATPAK_ERROR_ABORTED);
    }
    QString text() const
    {
        return m_error ? QString::fromUtf8(m_error->message) : QString();
    }

private:
    GError *m_error = nullptr;
};

QString formatted(FlatpakRef *ref)
{
    char *text = flatpak_ref_format_ref(ref);
    const QString result = QString::fromUtf8(text);
    g_free(text);
    return result;
}

QString pathOf(GFile *file)
{
    if (!file) {
        return {};
    }
    char *path = g_file_get_path(file);
    const QString result = QString::fromUtf8(path);
    g_free(path);
    g_object_unref(file);
    return result;
}

InstalledRef describe(FlatpakInstalledRef *installed, bool user)
{
    FlatpakRef *ref = FLATPAK_REF(installed);
    InstalledRef result;
    result.ref = formatted(ref);
    result.id = QString::fromUtf8(flatpak_ref_get_name(ref));
    result.name = QString::fromUtf8(flatpak_installed_ref_get_appdata_name(installed));
    if (result.name.isEmpty()) {
        result.name = result.id;
    }
    result.version = QString::fromUtf8(flatpak_installed_ref_get_appdata_version(installed));
    result.remote = QString::fromUtf8(flatpak_installed_ref_get_origin(installed));
    result.app = flatpak_ref_get_kind(ref) == FLATPAK_REF_KIND_APP;
    result.user = user;
    result.size = qint64(flatpak_installed_ref_get_installed_size(installed));
    result.folder = QString::fromUtf8(flatpak_installed_ref_get_deploy_dir(installed));
    result.date = QFileInfo(result.folder).lastModified();
    return result;
}

/** How far a job has got, among all that it has to download. */
struct Tracker {
    FlatpakWorker *worker;
    quint64 number;
    double total = 0;
    double done = 0;
    double current = 0;
    QString error;

    /** What has nothing to download also takes its time. */
    static double weight(FlatpakTransactionOperation *operation)
    {
        return double(flatpak_transaction_operation_get_download_size(operation)) + 1e6;
    }

    static gboolean ready(FlatpakTransaction *transaction, gpointer data)
    {
        auto self = static_cast<Tracker *>(data);
        GList *operations = flatpak_transaction_get_operations(transaction);
        self->total = 0;
        for (GList *item = operations; item; item = item->next) {
            self->total += weight(static_cast<FlatpakTransactionOperation *>(item->data));
        }
        g_list_free_full(operations, g_object_unref);
        self->tell(0);
        return TRUE;
    }
    static void newOperation(FlatpakTransaction *, FlatpakTransactionOperation *operation, FlatpakTransactionProgress *progress, gpointer data)
    {
        static_cast<Tracker *>(data)->current = weight(operation);
        flatpak_transaction_progress_set_update_frequency(progress, 150);
        g_signal_connect(progress,
                         "changed",
                         G_CALLBACK(+[](FlatpakTransactionProgress *progress, gpointer data) {
                             static_cast<Tracker *>(data)->tell(flatpak_transaction_progress_get_progress(progress) / 100.0);
                         }),
                         data);
    }
    static void operationDone(FlatpakTransaction *, FlatpakTransactionOperation *, const char *, int, gpointer data)
    {
        auto self = static_cast<Tracker *>(data);
        self->done += self->current;
        self->current = 0;
        self->tell(0);
    }
    static gboolean operationError(FlatpakTransaction *, FlatpakTransactionOperation *, const GError *error, int details, gpointer data)
    {
        auto self = static_cast<Tracker *>(data);
        self->done += self->current;
        self->current = 0;
        // Such as a translation that could not be downloaded: the program works without it.
        if (details & FLATPAK_TRANSACTION_ERROR_DETAILS_NON_FATAL) {
            return TRUE;
        }
        if (self->error.isEmpty()) {
            self->error = QString::fromUtf8(error->message);
        }
        return FALSE;
    }

    void tell(double part)
    {
        if (total > 0) {
            Q_EMIT worker->progress(number, std::clamp((done + current * part) / total, 0.0, 1.0), qint64(total));
        }
    }
};
}

struct FlatpakWorker::Installation {
    Object<FlatpakInstallation> object;
    bool user;
};

FlatpakWorker::FlatpakWorker(const QString &userFolder, bool withSystem)
    : m_userFolder(userFolder)
    , m_withSystem(withSystem)
    , m_stopped(g_cancellable_new())
{
}

FlatpakWorker::~FlatpakWorker()
{
    g_object_unref(m_stopped);
}

void FlatpakWorker::stop()
{
    g_cancellable_cancel(m_stopped);
}

std::vector<FlatpakWorker::Installation> FlatpakWorker::installations() const
{
    std::vector<Installation> result;
    Error error;
    if (m_userFolder.isEmpty()) {
        if (auto user = flatpak_installation_new_user(nullptr, &error)) {
            result.push_back({Object<FlatpakInstallation>(user), true});
        } else {
            qWarning("The Flatpak programs of this account cannot be read: %s", qPrintable(error.text()));
        }
    } else {
        const Object<GFile> folder(g_file_new_for_path(m_userFolder.toUtf8().constData()));
        if (auto user = flatpak_installation_new_for_path(folder.get(), TRUE, nullptr, &error)) {
            result.push_back({Object<FlatpakInstallation>(user), true});
        }
    }
    if (m_withSystem) {
        const Array all(flatpak_get_system_installations(nullptr, &error));
        for (guint i = 0; all && i < all->len; ++i) {
            const auto system = static_cast<FlatpakInstallation *>(g_ptr_array_index(all.get(), i));
            // There can be more than one, but only the usual one is written to.
            if (g_strcmp0(flatpak_installation_get_id(system), "default") == 0) {
                result.push_back({Object<FlatpakInstallation>(static_cast<FlatpakInstallation *>(g_object_ref(system))), false});
            }
        }
    }
    return result;
}

std::vector<FlatpakWorker::Installation> FlatpakWorker::installation(bool user) const
{
    auto all = installations();
    std::erase_if(all, [user](const Installation &one) {
        return one.user != user;
    });
    return all;
}

void FlatpakWorker::addRemotes(const QStringList &files)
{
    for (const Installation &user : installation(true)) {
        for (const QString &path : files) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                continue;
            }
            const QByteArray contents = file.readAll();
            GBytes *bytes = g_bytes_new(contents.constData(), gsize(contents.size()));
            const QByteArray name = QFileInfo(path).completeBaseName().toUtf8();
            Error error;
            const Object<FlatpakRemote> remote(flatpak_remote_new_from_file(name.constData(), bytes, &error));
            g_bytes_unref(bytes);
            if (!remote || !flatpak_installation_add_remote(user.object.get(), remote.get(), TRUE, nullptr, &error)) {
                qWarning("%s cannot be added: %s", name.constData(), qPrintable(error.text()));
            }
        }
    }
    list();
}

void FlatpakWorker::setRemoteEnabled(const QString &name, bool enabled)
{
    for (const Installation &one : installations()) {
        Error error;
        const Object<FlatpakRemote> remote(flatpak_installation_get_remote_by_name(one.object.get(), name.toUtf8().constData(), nullptr, &error));
        if (remote && bool(flatpak_remote_get_disabled(remote.get())) == enabled) {
            flatpak_remote_set_disabled(remote.get(), !enabled);
            if (!flatpak_installation_modify_remote(one.object.get(), remote.get(), nullptr, &error)) {
                qWarning("%s cannot be changed: %s", qPrintable(name), qPrintable(error.text()));
            }
        }
    }
    list();
}

void FlatpakWorker::list()
{
    // The last list told has to be the last one read, also among several workers.
    static QMutex mutex;
    const QMutexLocker lock(&mutex);
    QList<RemoteInfo> remotes;
    QList<InstalledRef> refs;
    for (const Installation &one : installations()) {
        Error error;
        const Array some(flatpak_installation_list_remotes(one.object.get(), nullptr, &error));
        for (guint i = 0; some && i < some->len; ++i) {
            const auto remote = static_cast<FlatpakRemote *>(g_ptr_array_index(some.get(), i));
            if (flatpak_remote_get_noenumerate(remote)) {
                continue; // of a single program, from its .flatpakref
            }
            RemoteInfo info;
            info.name = QString::fromUtf8(flatpak_remote_get_name(remote));
            char *title = flatpak_remote_get_title(remote);
            char *url = flatpak_remote_get_url(remote);
            info.title = title ? QString::fromUtf8(title) : info.name;
            info.url = QString::fromUtf8(url);
            g_free(title);
            g_free(url);
            info.user = one.user;
            info.enabled = !flatpak_remote_get_disabled(remote);
            info.catalogue = pathOf(flatpak_remote_get_appstream_dir(remote, nullptr));
            info.refreshed = QFileInfo(pathOf(flatpak_remote_get_appstream_timestamp(remote, nullptr))).lastModified();
            remotes.append(info);
        }
        const Array installed(flatpak_installation_list_installed_refs(one.object.get(), nullptr, &error));
        for (guint i = 0; installed && i < installed->len; ++i) {
            refs.append(describe(static_cast<FlatpakInstalledRef *>(g_ptr_array_index(installed.get(), i)), one.user));
        }
    }
    Q_EMIT remotesListed(remotes);
    Q_EMIT installedListed(refs);
}

void FlatpakWorker::refreshCatalogues(const QDateTime &olderThan)
{
    QString problem;
    // Those of the computer belong to the administrator: their own service keeps them.
    for (const Installation &one : installation(true)) {
        Error error;
        const Array some(flatpak_installation_list_remotes(one.object.get(), nullptr, &error));
        for (guint i = 0; some && i < some->len; ++i) {
            const auto remote = static_cast<FlatpakRemote *>(g_ptr_array_index(some.get(), i));
            const QFileInfo stamp(pathOf(flatpak_remote_get_appstream_timestamp(remote, nullptr)));
            if (flatpak_remote_get_disabled(remote) || flatpak_remote_get_noenumerate(remote) || (stamp.exists() && stamp.lastModified() > olderThan)) {
                continue;
            }
            const char *name = flatpak_remote_get_name(remote);
            const auto refresh = [&] {
                return flatpak_installation_update_appstream_full_sync(one.object.get(), name, nullptr, nullptr, nullptr, nullptr, m_stopped, &error);
            };
            bool done = refresh();
            // The first time there is nothing to show without it, and the network fails now and then.
            for (int tries = 1; !done && !stamp.exists() && tries < 3 && !g_cancellable_is_cancelled(m_stopped); ++tries) {
                qWarning("The catalogue of %s cannot be downloaded: %s", name, qPrintable(error.text()));
                QThread::sleep(std::chrono::seconds(tries));
                done = refresh();
            }
            if (!done) {
                qWarning("The catalogue of %s cannot be downloaded: %s", name, qPrintable(error.text()));
                if (!stamp.exists()) {
                    char *title = flatpak_remote_get_title(remote);
                    problem = i18nc("@info:status %1 is Flathub or FlatPark, %2 the error",
                                    "The applications of %1 could not be downloaded: %2",
                                    QString::fromUtf8(title ? title : name),
                                    error.text());
                    g_free(title);
                }
            }
        }
    }
    list();
    Q_EMIT cataloguesRefreshed(problem);
}

void FlatpakWorker::checkUpdates()
{
    QList<InstalledRef> refs;
    QString problem;
    for (const Installation &one : installations()) {
        Error error;
        const Array some(flatpak_installation_list_installed_refs_for_update(one.object.get(), m_stopped, &error));
        if (!some) {
            problem = error.text();
        }
        for (guint i = 0; some && i < some->len; ++i) {
            const auto installed = static_cast<FlatpakInstalledRef *>(g_ptr_array_index(some.get(), i));
            InstalledRef found = describe(installed, one.user);
            FlatpakRef *ref = FLATPAK_REF(installed);
            const Object<FlatpakRemoteRef> latest(flatpak_installation_fetch_remote_ref_sync(one.object.get(),
                                                                                             flatpak_installed_ref_get_origin(installed),
                                                                                             flatpak_ref_get_kind(ref),
                                                                                             flatpak_ref_get_name(ref),
                                                                                             flatpak_ref_get_arch(ref),
                                                                                             flatpak_ref_get_branch(ref),
                                                                                             m_stopped,
                                                                                             &error));
            found.size = latest ? qint64(flatpak_remote_ref_get_download_size(latest.get())) : 0;
            refs.append(found);
        }
    }
    Q_EMIT updatesFound(refs, problem);
}

void FlatpakWorker::run(const FlatpakJob &job)
{
    GCancellable *cancellable = nullptr;
    {
        const QMutexLocker lock(&m_mutex);
        if (m_cancelled.removeAll(job.number)) {
            Q_EMIT finished(job.number, true, {});
            return;
        }
        cancellable = m_cancellable = g_cancellable_new();
        m_running = job.number;
    }
    Error error;
    Tracker tracker{.worker = this, .number = job.number, .error = {}};
    bool done = false;
    const auto targets = installation(job.user);
    if (!targets.empty()) {
        FlatpakInstallation *target = targets.front().object.get();
        const Object<FlatpakTransaction> transaction(flatpak_transaction_new_for_installation(target, cancellable, &error));
        bool added = bool(transaction);
        if (transaction) {
            const QByteArray ref = job.ref.toUtf8();
            // The components that the computer already has are not downloaded again for this account.
            flatpak_transaction_add_default_dependency_sources(transaction.get());
            g_signal_connect(transaction.get(), "ready", G_CALLBACK(Tracker::ready), &tracker);
            g_signal_connect(transaction.get(), "new-operation", G_CALLBACK(Tracker::newOperation), &tracker);
            g_signal_connect(transaction.get(), "operation-done", G_CALLBACK(Tracker::operationDone), &tracker);
            g_signal_connect(transaction.get(), "operation-error", G_CALLBACK(Tracker::operationError), &tracker);
            switch (job.kind) {
            case FlatpakJob::Install:
                added = flatpak_transaction_add_install(transaction.get(), job.remote.toUtf8().constData(), ref.constData(), nullptr, &error);
                break;
            case FlatpakJob::Update:
                added = flatpak_transaction_add_update(transaction.get(), ref.constData(), nullptr, nullptr, &error);
                break;
            case FlatpakJob::Remove:
                added = flatpak_transaction_add_uninstall(transaction.get(), ref.constData(), &error);
                break;
            case FlatpakJob::Components: {
                const Array some(flatpak_installation_list_installed_refs_for_update(target, cancellable, &error));
                added = bool(some);
                for (guint i = 0; some && i < some->len; ++i) {
                    const auto installed = static_cast<FlatpakRef *>(g_ptr_array_index(some.get(), i));
                    if (flatpak_ref_get_kind(installed) == FLATPAK_REF_KIND_RUNTIME) {
                        const QByteArray one = formatted(installed).toUtf8();
                        added = flatpak_transaction_add_update(transaction.get(), one.constData(), nullptr, nullptr, &error) && added;
                    }
                }
                break;
            }
            }
        }
        done = added && (flatpak_transaction_is_empty(transaction.get()) || flatpak_transaction_run(transaction.get(), cancellable, &error));
    }
    if (done && job.kind == FlatpakJob::Remove) {
        removeUnused(targets.front(), cancellable);
    }
    const bool cancelled = !done && g_cancellable_is_cancelled(cancellable);
    {
        const QMutexLocker lock(&m_mutex);
        m_running = 0;
        g_clear_object(&m_cancellable);
    }
    list();
    QString problem;
    if (!done && !cancelled) {
        problem = !tracker.error.isEmpty() ? tracker.error : error.text();
        if (problem.isEmpty()) {
            problem = i18nc("@info", "Flatpak is not available on this computer");
        }
    }
    Q_EMIT finished(job.number, cancelled, problem);
}

void FlatpakWorker::removeUnused(const Installation &target, GCancellable *cancellable)
{
    Error error;
    const Array unused(flatpak_installation_list_unused_refs(target.object.get(), nullptr, cancellable, &error));
    if (!unused || unused->len == 0) {
        return;
    }
    const Object<FlatpakTransaction> transaction(flatpak_transaction_new_for_installation(target.object.get(), cancellable, &error));
    if (!transaction) {
        return;
    }
    for (guint i = 0; i < unused->len; ++i) {
        const QByteArray ref = formatted(static_cast<FlatpakRef *>(g_ptr_array_index(unused.get(), i))).toUtf8();
        flatpak_transaction_add_uninstall(transaction.get(), ref.constData(), &error);
    }
    // It only takes up space: the program is already removed.
    if (!flatpak_transaction_run(transaction.get(), cancellable, &error)) {
        qWarning("What nothing uses any more cannot be removed: %s", qPrintable(error.text()));
    }
}

void FlatpakWorker::cancel(quint64 number)
{
    const QMutexLocker lock(&m_mutex);
    if (m_running == number) {
        g_cancellable_cancel(m_cancellable);
    } else {
        m_cancelled.append(number);
    }
}

qint64 FlatpakWorker::missingSize(const QStringList &runtime) const
{
    if (runtime.size() != 3) {
        return 0;
    }
    const QByteArray name = runtime[0].toUtf8();
    const QByteArray arch = runtime[1].toUtf8();
    const QByteArray branch = runtime[2].toUtf8();
    const auto all = installations();
    for (const Installation &one : all) {
        const Object<FlatpakInstalledRef> there(flatpak_installation_get_installed_ref(one.object.get(),
                                                                                       FLATPAK_REF_KIND_RUNTIME,
                                                                                       name.constData(),
                                                                                       arch.constData(),
                                                                                       branch.constData(),
                                                                                       nullptr,
                                                                                       nullptr));
        if (there) {
            return 0;
        }
    }
    for (const Installation &one : all) {
        const Array remotes(flatpak_installation_list_remotes(one.object.get(), nullptr, nullptr));
        for (guint i = 0; remotes && i < remotes->len; ++i) {
            const auto remote = static_cast<FlatpakRemote *>(g_ptr_array_index(remotes.get(), i));
            if (flatpak_remote_get_disabled(remote)) {
                continue;
            }
            const Object<FlatpakRemoteRef> found(flatpak_installation_fetch_remote_ref_sync(one.object.get(),
                                                                                            flatpak_remote_get_name(remote),
                                                                                            FLATPAK_REF_KIND_RUNTIME,
                                                                                            name.constData(),
                                                                                            arch.constData(),
                                                                                            branch.constData(),
                                                                                            m_stopped,
                                                                                            nullptr));
            if (found) {
                return qint64(flatpak_remote_ref_get_download_size(found.get()));
            }
        }
    }
    return 0;
}

void FlatpakWorker::askDetails(const QString &remote, const QString &ref)
{
    QVariantMap details{{u"remote"_s, remote}, {u"ref"_s, ref}};
    const QStringList parts = ref.split(u'/');
    Error error;
    for (const Installation &one : installations()) {
        if (parts.size() != 4) {
            break;
        }
        const Object<FlatpakRemoteRef> found(flatpak_installation_fetch_remote_ref_sync(one.object.get(),
                                                                                        remote.toUtf8().constData(),
                                                                                        FLATPAK_REF_KIND_APP,
                                                                                        parts[1].toUtf8().constData(),
                                                                                        parts[2].toUtf8().constData(),
                                                                                        parts[3].toUtf8().constData(),
                                                                                        m_stopped,
                                                                                        &error));
        if (found) {
            details[u"download"_s] = qint64(flatpak_remote_ref_get_download_size(found.get()));
            details[u"installed"_s] = qint64(flatpak_remote_ref_get_installed_size(found.get()));
            if (GBytes *metadata = flatpak_remote_ref_get_metadata(found.get())) {
                gsize size = 0;
                const auto text = static_cast<const char *>(g_bytes_get_data(metadata, &size));
                const QString contents = QString::fromUtf8(text, qsizetype(size));
                details[u"metadata"_s] = contents;
                static const QRegularExpression runtime(u"^runtime=(.+)$"_s, QRegularExpression::MultilineOption);
                details[u"runtime"_s] = missingSize(runtime.match(contents).captured(1).split(u'/'));
            }
            break;
        }
    }
    if (!details.contains(u"download"_s)) {
        details[u"error"_s] = error.text();
    }
    Q_EMIT detailsFound(details);
}
