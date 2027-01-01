#include "library.h"

#include <KFormat>
#include <KLocalizedString>
#include <QDir>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QtConcurrentRun>

#include <algorithm>
#include <ranges>

using namespace Qt::StringLiterals;

namespace
{
/** The catalogues change several times a day, but Flathub's is large. */
constexpr int s_catalogueHours = 12;
constexpr int s_finishedShown = 20;

QString kindName(FlatpakJob::Kind kind)
{
    switch (kind) {
    case FlatpakJob::Install:
        return u"install"_s;
    case FlatpakJob::Remove:
        return u"remove"_s;
    case FlatpakJob::Update:
    case FlatpakJob::Components:
        break;
    }
    return u"update"_s;
}

QVariantMap describe(const InstalledRef &ref)
{
    return {
        {u"id"_s, ref.id},
        {u"name"_s, ref.name},
        {u"version"_s, ref.version},
        {u"remote"_s, ref.remote},
        {u"user"_s, ref.user},
        {u"ref"_s, ref.ref},
        {u"size"_s, ref.size},
        {u"sizeText"_s, ref.size > 0 ? Library::sizeText(ref.size) : QString()},
        {u"date"_s, ref.date.isValid() ? QLocale().toString(ref.date.date(), QLocale::ShortFormat) : QString()},
        {u"time"_s, ref.date.toSecsSinceEpoch()},
    };
}
}

Library::Library(const QString &userFolder, bool withSystem, QObject *parent)
    : QObject(parent)
    , m_worker(userFolder, withSystem)
    , m_reader(userFolder, withSystem)
    , m_overrides(userFolder)
{
    m_thread.setObjectName(u"flatpak"_s);
    m_worker.moveToThread(&m_thread);
    m_readerThread.setObjectName(u"flatpak-reader"_s);
    m_reader.moveToThread(&m_readerThread);
    for (const FlatpakWorker *worker : {&m_worker, &m_reader}) {
        connect(worker, &FlatpakWorker::remotesListed, this, [this](const QList<RemoteInfo> &remotes) {
            if (remotes != m_remotes) {
                m_remotes = remotes;
                Q_EMIT remotesChanged();
            }
            Q_EMIT remotesListed(remotes);
        });
        connect(worker, &FlatpakWorker::installedListed, this, [this](const QList<InstalledRef> &refs) {
            m_installed = refs;
            ++m_permissionsRevision;
            Q_EMIT permissionsChanged();
            // What was updated or removed in the meantime.
            m_updates.removeIf([&](const InstalledRef &update) {
                return std::ranges::none_of(refs, [&](const InstalledRef &ref) {
                    return ref.ref == update.ref && ref.user == update.user && ref.folder == update.folder && ref.date == update.date;
                });
            });
            change();
        });
    }
    connect(&m_reader, &FlatpakWorker::updatesFound, this, [this](const QList<InstalledRef> &refs, const QString &error) {
        m_updates = refs;
        m_checking = false;
        m_checkError = error;
        m_checked = QDateTime::currentDateTime();
        change();
    });
    connect(&m_reader, &FlatpakWorker::cataloguesRefreshed, this, [this](const QString &error) {
        if (!error.isEmpty()) {
            Q_EMIT failed(error);
        }
    });
    connect(&m_worker, &FlatpakWorker::progress, this, [this](quint64 number, double fraction, qint64 total) {
        if (Job *found = job(number)) {
            found->state = Working;
            found->progress = fraction;
            found->total = total;
            change();
        }
    });
    connect(&m_worker, &FlatpakWorker::finished, this, &Library::finish);
    connect(&m_reader, &FlatpakWorker::detailsFound, this, [this](const QVariantMap &raw) {
        QVariantMap details{
            {u"id"_s, m_detailIds.take(raw[u"ref"_s].toString())},
            {u"remote"_s, raw[u"remote"_s]},
            {u"error"_s, raw[u"error"_s]},
        };
        if (!raw.contains(u"error"_s)) {
            details[u"download"_s] = sizeText(raw[u"download"_s].toLongLong() + raw[u"runtime"_s].toLongLong());
            details[u"installed"_s] = sizeText(raw[u"installed"_s].toLongLong());
            const PermissionSet asked(raw[u"metadata"_s].toString());
            details[u"permissions"_s] = Permissions::report(asked, asked);
        }
        Q_EMIT detailsFound(details);
    });
}

Library::~Library()
{
    for (const Job &one : std::as_const(m_jobs)) {
        if (one.state == Queued || one.state == Working) {
            m_worker.cancel(one.job.number);
        }
    }
    m_reader.stop();
    for (QThread *thread : {&m_thread, &m_readerThread}) {
        thread->quit();
        thread->wait();
    }
}

template<typename Function>
void Library::ask(FlatpakWorker &worker, Function function)
{
    QMetaObject::invokeMethod(&worker, [&worker, function] {
        function(worker);
    });
}

void Library::start(const QStringList &remoteFiles)
{
    m_thread.start();
    m_readerThread.start();
    ask(m_reader, [remoteFiles](FlatpakWorker &worker) {
        worker.addRemotes(remoteFiles);
    });
    check();
}

void Library::change()
{
    ++m_revision;
    Q_EMIT changed();
}

int Library::revision() const
{
    return m_revision;
}

QVariantList Library::installed() const
{
    QList<InstalledRef> apps;
    std::ranges::copy_if(m_installed, std::back_inserter(apps), &InstalledRef::app);
    std::ranges::sort(apps, [](const InstalledRef &a, const InstalledRef &b) {
        const int order = QString::localeAwareCompare(a.name.toLower(), b.name.toLower());
        return order ? order < 0 : a.ref < b.ref;
    });
    QVariantList result;
    for (const InstalledRef &app : std::as_const(apps)) {
        result.append(describe(app));
    }
    return result;
}

QVariantList Library::updates() const
{
    QVariantList result;
    qint64 size = 0;
    int components = 0;
    for (const InstalledRef &ref : m_updates) {
        if (hasActiveJob(ref)) {
            continue;
        }
        if (ref.app) {
            result.append(describe(ref));
        } else {
            ++components;
            size += ref.size;
        }
    }
    if (components) {
        result.append(QVariantMap{
            {u"id"_s, QString()},
            {u"name"_s, i18nc("@item what several applications use", "Shared components")},
            {u"sizeText"_s, size > 0 ? sizeText(size) : QString()},
            {u"components"_s, components},
        });
    }
    return result;
}

QVariantList Library::jobs() const
{
    static const QHash<State, QString> names{{Queued, u"queued"_s},
                                             {Working, u"working"_s},
                                             {Done, u"done"_s},
                                             {Cancelled, u"cancelled"_s},
                                             {Failed, u"failed"_s}};
    QVariantList result;
    for (const Job &one : std::views::reverse(m_jobs)) {
        result.append(QVariantMap{
            {u"number"_s, one.job.number},
            {u"id"_s, one.job.id},
            {u"name"_s, one.name},
            {u"kind"_s, kindName(one.job.kind)},
            {u"state"_s, names.value(one.state)},
            {u"progress"_s, one.progress},
            {u"sizeText"_s, one.total > 0 ? sizeText(one.total) : QString()},
            {u"error"_s, one.error},
        });
    }
    return result;
}

int Library::active() const
{
    return int(std::ranges::count_if(m_jobs, [](const Job &one) {
        return one.state == Queued || one.state == Working;
    }));
}

bool Library::isChecking() const
{
    return m_checking;
}

QString Library::checkError() const
{
    return m_checkError;
}

QString Library::lastCheck() const
{
    return m_checked.isValid() ? KFormat().formatRelativeDateTime(m_checked, QLocale::ShortFormat) : QString();
}

bool Library::isForEveryone() const
{
    return m_everyone;
}

void Library::setForEveryone(bool everyone)
{
    if (everyone != m_everyone) {
        m_everyone = everyone;
        Q_EMIT everyoneChanged();
    }
}

QVariantList Library::remotes() const
{
    QVariantList result;
    QStringList known;
    for (const RemoteInfo &remote : m_remotes) {
        if (!known.contains(remote.name)) {
            known.append(remote.name);
            result.append(QVariantMap{{u"name"_s, remote.name},
                                      {u"title"_s, remote.title},
                                      {u"url"_s, remote.url},
                                      {u"user"_s, remote.user},
                                      {u"enabled"_s, remote.enabled}});
        }
    }
    return result;
}

const InstalledRef *Library::find(const QString &id) const
{
    const auto found = std::ranges::find_if(m_installed, [&](const InstalledRef &ref) {
        return ref.app && ref.id == id;
    });
    return found == m_installed.end() ? nullptr : &*found;
}

QVariantMap Library::state(const QString &id) const
{
    for (const Job &one : std::views::reverse(m_jobs)) {
        if (one.job.id != id) {
            continue;
        }
        if (one.state == Queued || one.state == Working) {
            return {{u"state"_s, one.state == Queued ? u"queued"_s : u"working"_s}, {u"progress"_s, one.progress}, {u"kind"_s, kindName(one.job.kind)}};
        }
        if (one.state == Failed && one.job.kind == FlatpakJob::Install && !find(id)) {
            return {{u"state"_s, u"failed"_s}, {u"error"_s, one.error}};
        }
        break;
    }
    if (std::ranges::any_of(m_updates, [&](const InstalledRef &ref) {
            return ref.app && ref.id == id;
        })) {
        return {{u"state"_s, u"update"_s}};
    }
    return {{u"state"_s, find(id) ? u"installed"_s : u"none"_s}};
}

QString Library::remoteOf(const QString &id) const
{
    const InstalledRef *ref = find(id);
    return ref ? ref->remote : QString();
}

Library::Job *Library::job(quint64 number)
{
    const auto found = std::ranges::find_if(m_jobs, [number](const Job &one) {
        return one.job.number == number;
    });
    return found == m_jobs.end() ? nullptr : &*found;
}

bool Library::hasActiveJob(const InstalledRef &ref) const
{
    return std::ranges::any_of(m_jobs, [&](const Job &one) {
        if (one.state != Queued && one.state != Working) {
            return false;
        }
        return ref.app ? one.job.id == ref.id && one.job.user == ref.user : one.job.kind == FlatpakJob::Components && one.job.user == ref.user;
    });
}

void Library::add(const FlatpakJob &wanted, const QString &name, bool withData)
{
    const bool there = std::ranges::any_of(m_jobs, [&](const Job &one) {
        return one.job.id == wanted.id && one.job.user == wanted.user && (one.state == Queued || one.state == Working);
    });
    if (there) {
        return;
    }
    Job one;
    one.job = wanted;
    one.job.number = ++m_last;
    one.name = name;
    one.withData = withData;
    m_jobs.append(one);
    ask(m_worker, [job = one.job](FlatpakWorker &worker) {
        worker.run(job);
    });
    change();
}

void Library::finish(quint64 number, bool cancelled, const QString &error)
{
    Job *found = job(number);
    if (!found) {
        return;
    }
    found->state = cancelled ? Cancelled : error.isEmpty() ? Done : Failed;
    found->error = error;
    if (found->state == Done) {
        // If nothing had to be changed, installedListed could not tell that it is now up to date.
        if (found->job.kind == FlatpakJob::Update) {
            m_updates.removeIf([&](const InstalledRef &update) {
                return update.ref == found->job.ref && update.user == found->job.user;
            });
        } else if (found->job.kind == FlatpakJob::Components) {
            m_updates.removeIf([&](const InstalledRef &update) {
                return !update.app && update.user == found->job.user;
            });
        }
    }
    if (found->state == Failed) {
        Q_EMIT failed(i18nc("@info:status %1 is an application", "%1: %2", found->name, error));
    }
    if (found->state == Done && found->withData) {
        // Its identifier is part of a path that is deleted whole.
        static const QRegularExpression valid(u"^[A-Za-z_][A-Za-z0-9_-]*(\\.[A-Za-z0-9_-]+)+$"_s);
        const QString id = found->job.id;
        if (valid.match(id).hasMatch() && !find(id)) {
            const QString folder = QDir::homePath() + "/.var/app/"_L1 + id;
            const auto erase = QtConcurrent::run([folder] {
                QDir(folder).removeRecursively();
            });
            Q_UNUSED(erase)
        }
    }
    // The oldest ones that are over.
    for (qsizetype over = m_jobs.size() - s_finishedShown, i = 0; over > 0 && i < m_jobs.size();) {
        if (m_jobs[i].state != Queued && m_jobs[i].state != Working) {
            m_jobs.removeAt(i);
            --over;
        } else {
            ++i;
        }
    }
    change();
}

void Library::install(const QString &id, const QString &name, const QString &remote, const QString &ref)
{
    if (id.isEmpty() || remote.isEmpty() || ref.isEmpty()) {
        return;
    }
    // For everyone, only from a remote that the computer has.
    const bool there = std::ranges::any_of(m_remotes, [&](const RemoteInfo &one) {
        return one.name == remote && !one.user && one.enabled;
    });
    add({.kind = FlatpakJob::Install, .id = id, .ref = ref, .remote = remote, .user = !(m_everyone && there)}, name);
}

void Library::remove(const QString &id, bool withData)
{
    if (const InstalledRef *ref = find(id)) {
        add({.kind = FlatpakJob::Remove, .id = id, .ref = ref->ref, .remote = ref->remote, .user = ref->user}, ref->name, withData);
    }
}

void Library::update(const QString &id)
{
    const QList<InstalledRef> updates = m_updates;
    bool components[2] = {false, false};
    for (const InstalledRef &ref : updates) {
        if (ref.app && ref.id == id) {
            add({.kind = FlatpakJob::Update, .id = id, .ref = ref.ref, .remote = ref.remote, .user = ref.user}, ref.name);
        } else if (!ref.app && id.isEmpty()) {
            components[ref.user] = true;
        }
    }
    for (const bool user : {true, false}) {
        if (components[user]) {
            add({.kind = FlatpakJob::Components, .id = {}, .ref = {}, .remote = {}, .user = user},
                i18nc("@item what several applications use", "Shared components"));
        }
    }
}

void Library::updateAll()
{
    QStringList ids;
    for (const InstalledRef &ref : std::as_const(m_updates)) {
        const QString id = ref.app ? ref.id : QString();
        if (!ids.contains(id)) {
            ids.append(id);
        }
    }
    // The components last: many of them come with the programs.
    std::ranges::stable_partition(ids, [](const QString &id) {
        return !id.isEmpty();
    });
    for (const QString &id : std::as_const(ids)) {
        update(id);
    }
}

void Library::cancel(quint64 number)
{
    if (const Job *found = job(number); found && (found->state == Queued || found->state == Working)) {
        m_worker.cancel(number);
    }
}

void Library::cancelApp(const QString &id)
{
    const QList<Job> jobs = m_jobs;
    for (const Job &one : jobs) {
        if (one.job.id == id) {
            cancel(one.job.number);
        }
    }
}

void Library::clearFinished()
{
    m_jobs.removeIf([](const Job &one) {
        return one.state != Queued && one.state != Working;
    });
    change();
}

void Library::open(const QString &id)
{
    if (const InstalledRef *ref = find(id)) {
        QProcess::startDetached(u"flatpak"_s, {u"run"_s, ref->user ? u"--user"_s : u"--system"_s, id});
    }
}

void Library::check()
{
    if (m_checking) {
        return;
    }
    m_checking = true;
    change();
    // The first time there is no catalogue: it goes before anything else.
    ask(m_reader, [time = QDateTime::currentDateTime().addSecs(-s_catalogueHours * 3600)](FlatpakWorker &worker) {
        worker.refreshCatalogues(time);
        worker.checkUpdates();
    });
}

void Library::checkAgain()
{
    if (!m_checkError.isEmpty()) {
        check();
    }
}

void Library::setRemoteEnabled(const QString &name, bool enabled)
{
    ask(m_reader, [name, enabled](FlatpakWorker &worker) {
        worker.setRemoteEnabled(name, enabled);
    });
}

void Library::askDetails(const QString &id, const QString &remote, const QString &ref)
{
    m_detailIds.insert(ref, id);
    ask(m_reader, [remote, ref](FlatpakWorker &worker) {
        worker.askDetails(remote, ref);
    });
}

QString Library::metadata(const QString &id) const
{
    const InstalledRef *ref = find(id);
    QFile file(ref ? ref->folder + "/metadata"_L1 : QString());
    return ref && file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QVariantMap Library::permissions(const QString &id) const
{
    const QString asked = metadata(id);
    return asked.isEmpty() ? QVariantMap() : Permissions::report(m_overrides.current(id, asked), m_overrides.original(id, asked));
}

void Library::permissionsWritten(const QString &error)
{
    if (!error.isEmpty()) {
        Q_EMIT failed(i18nc("@info:status %1 is the error", "The permissions could not be changed: %1", error));
    }
    // Also then: the switch that was moved has to go back.
    ++m_permissionsRevision;
    Q_EMIT permissionsChanged();
}

void Library::setPermission(const QString &id, const QString &kind, const QString &name, const QString &value)
{
    if (const QString asked = metadata(id); !asked.isEmpty()) {
        permissionsWritten(m_overrides.set(id, asked, kind, name, value));
    }
}

bool Library::isValidPermission(const QString &kind, const QString &name, const QString &value) const
{
    return PermissionSet::isValid(kind, name, value);
}

void Library::restorePermission(const QString &id, const QString &kind, const QString &name)
{
    permissionsWritten(m_overrides.restore(id, kind, name));
}

void Library::restorePermissions(const QString &id)
{
    permissionsWritten(m_overrides.restoreAll(id));
}

QString Library::folderOf(const QUrl &address)
{
    const QString path = address.toLocalFile();
    const QString home = QDir::homePath();
    return path == home ? u"home"_s : path.startsWith(home + u'/') ? u'~' + path.mid(home.size()) : path;
}

int Library::permissionsRevision() const
{
    return m_permissionsRevision;
}

QString Library::sizeText(qint64 size)
{
    return KFormat().formatByteSize(double(size), 1, KFormat::MetricBinaryDialect);
}
