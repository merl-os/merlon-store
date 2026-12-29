#include "catalog.h"

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <QCollator>
#include <QFileInfo>
#include <QLocale>
#include <QUrl>
#include <QtConcurrentRun>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace
{
struct Category {
    QLatin1StringView id;
    KLazyLocalizedString title;
    QLatin1StringView glyph;
    QStringList names; ///< the ones of freedesktop.org
    bool games = false;
};

const QList<Category> &table()
{
    // In this order an application gets the title of its card: the most specific ones go first.
    static const QList<Category> categories{
        {"browsers"_L1, kli18nc("@title section of the store", "Web browsers"), "internet-web-browser-symbolic"_L1, {u"WebBrowser"_s}},
        {"development"_L1, kli18nc("@title section of the store", "Developer tools"), "code-context"_L1, {u"Development"_s}},
        {"music"_L1, kli18nc("@title section of the store", "Music and audio"), "folder-music-symbolic"_L1, {u"Audio"_s, u"Music"_s, u"Midi"_s}},
        {"video"_L1, kli18nc("@title section of the store", "Video"), "video-television"_L1, {u"Video"_s, u"AudioVideo"_s, u"Player"_s, u"TV"_s}},
        {"graphics"_L1, kli18nc("@title section of the store", "Photo and design"), "draw-brush"_L1, {u"Graphics"_s, u"Photography"_s}},
        {"social"_L1,
         kli18nc("@title section of the store", "Communication"),
         "dialog-messages"_L1,
         {u"Chat"_s, u"InstantMessaging"_s, u"IRCClient"_s, u"Email"_s, u"VideoConference"_s, u"Telephony"_s, u"ContactManagement"_s}},
        {"office"_L1, kli18nc("@title section of the store", "Productivity"), "document-edit"_L1, {u"Office"_s}},
        {"education"_L1, kli18nc("@title section of the store", "Education"), "education"_L1, {u"Education"_s, u"Languages"_s}},
        {"science"_L1, kli18nc("@title section of the store", "Science"), "applications-science-symbolic"_L1, {u"Science"_s, u"Math"_s, u"Astronomy"_s}},
        {"network"_L1, kli18nc("@title section of the store", "Internet"), "globe"_L1, {u"Network"_s}},
        {"system"_L1, kli18nc("@title section of the store", "System"), "computer-symbolic"_L1, {u"System"_s, u"Settings"_s, u"Monitor"_s, u"Security"_s}},
        {"utilities"_L1, kli18nc("@title section of the store", "Utilities"), "configure"_L1, {u"Utility"_s, u"Accessibility"_s}},
        {"action"_L1, kli18nc("@title section of the store, games", "Action"), "speedometer"_L1, {u"ActionGame"_s, u"Shooter"_s}, true},
        {"adventure"_L1, kli18nc("@title section of the store, games", "Adventure"), "compass"_L1, {u"AdventureGame"_s}, true},
        {"arcade"_L1, kli18nc("@title section of the store, games", "Arcade"), "input-gamepad"_L1, {u"ArcadeGame"_s, u"BlocksGame"_s}, true},
        {"puzzle"_L1, kli18nc("@title section of the store, games", "Puzzle"), "plugins"_L1, {u"LogicGame"_s}, true},
        {"cards"_L1, kli18nc("@title section of the store, games", "Cards and board"), "view-list-icons"_L1, {u"CardGame"_s, u"BoardGame"_s}, true},
        {"rpg"_L1, kli18nc("@title section of the store, games", "Role playing"), "system-users"_L1, {u"RolePlaying"_s}, true},
        {"simulation"_L1, kli18nc("@title section of the store, games", "Simulation"), "globe"_L1, {u"Simulation"_s}, true},
        {"sports"_L1, kli18nc("@title section of the store, games", "Sports"), "games-achievements"_L1, {u"SportsGame"_s}, true},
        {"strategy"_L1, kli18nc("@title section of the store, games", "Strategy"), "flag"_L1, {u"StrategyGame"_s}, true},
        {"kids"_L1, kli18nc("@title section of the store, games", "Kids and family"), "emblem-favorite"_L1, {u"KidsGame"_s}, true},
        {"emulators"_L1, kli18nc("@title section of the store, games", "Emulators"), "computer-symbolic"_L1, {u"Emulator"_s}, true},
    };
    return categories;
}

QVariantMap cardOf(const App &app)
{
    return {
        {u"id"_s, app.id},
        {u"name"_s, app.name},
        {u"summary"_s, app.summary},
        {u"developer"_s, app.developer},
        {u"icon"_s, app.icon.startsWith(u'/') ? QUrl::fromLocalFile(app.icon).toString() : app.icon},
        {u"category"_s, Catalog::categoryTitle(app)},
        {u"remote"_s, app.remote},
        {u"ref"_s, app.ref},
        {u"package"_s, app.package},
        {u"verified"_s, app.verified},
        {u"game"_s, app.isGame()},
        {u"lightColor"_s, app.lightColor},
        {u"darkColor"_s, app.darkColor},
        {u"screenshot"_s, app.screenshots.isEmpty() ? QString() : app.screenshots.constFirst().thumbnail},
    };
}

QString searchText(const App &app)
{
    return Catalog::folded(app.name + u'\n' + app.id.section(u'.', -1) + u'\n' + app.keywords.join(u' ') + u'\n' + app.summary + u'\n' + app.developer);
}
}

Catalog::Catalog(const QString &cache, QObject *parent)
    : QObject(parent)
    , m_cache(cache)
{
    connect(&m_watcher, &QFutureWatcherBase::finished, this, [this] {
        take(m_watcher.result());
    });
}

Catalog::~Catalog()
{
    m_watcher.waitForFinished();
}

void Catalog::setRemotes(const QList<RemoteInfo> &remotes)
{
    QList<AppStream::Source> sources;
    QStringList known;
    for (const RemoteInfo &remote : remotes) {
        if (!m_titles.contains(remote.name)) {
            m_titles.insert(remote.name, remote.title);
        }
        // The same one may be there for this account and for the whole computer; that of the account goes first.
        if (!remote.enabled || known.contains(remote.name)) {
            continue;
        }
        for (const QString &file : {u"/appstream.xml"_s, u"/appstream.xml.gz"_s}) {
            if (QFileInfo::exists(remote.catalogue + file)) {
                sources.append({remote.catalogue + file, remote.catalogue + "/icons"_L1, remote.name});
                known.append(remote.name);
                break;
            }
        }
    }
    // Flathub first: it is the one that is shown when an application is in several.
    std::ranges::stable_sort(sources, {}, [](const AppStream::Source &source) {
        return source.remote == "flathub"_L1 ? 0 : source.remote == "flatpark"_L1 ? 1 : 2;
    });
    setSources(sources);
}

void Catalog::setSources(const QList<AppStream::Source> &sources)
{
    QStringList stamps;
    for (const AppStream::Source &source : sources) {
        const QFileInfo info(source.file);
        stamps.append(info.canonicalFilePath() + QString::number(info.size()));
    }
    if (sources == m_sources && stamps == m_stamps) {
        return;
    }
    m_sources = sources;
    m_stamps = stamps;
    // As the interface: "es_ES" and also plain "es".
    QStringList languages;
    for (const QString &language : KLocalizedString::languages()) {
        for (const QString &one : {language, language.section(u'_', 0, 0)}) {
            if (!languages.contains(one) && !one.startsWith("en"_L1)) {
                languages.append(one);
            }
        }
    }
    m_watcher.setFuture(QtConcurrent::run([sources, languages, cache = m_cache] {
        QList<App> apps;
        for (const AppStream::Source &source : sources) {
            apps += AppStream::load(source, languages, cache);
        }
        return apps;
    }));
}

void Catalog::setApps(const QList<App> &apps)
{
    take(apps);
}

void Catalog::take(const QList<App> &apps)
{
    m_entries.clear();
    m_entries.reserve(apps.size());
    for (const App &app : apps) {
        const QString key = app.remote.isEmpty() ? app.package : app.id;
        Entry &entry = m_entries[key];
        // A remote may have several branches of the same one: the stable one is the good one.
        const auto same = std::ranges::find(entry.apps, app.remote, &App::remote);
        if (same != entry.apps.end()) {
            if (app.ref.endsWith("/stable"_L1)) {
                *same = app;
            }
        } else {
            entry.apps.append(app);
        }
    }
    m_ids = m_entries.keys();
    QHash<QString, QString> names;
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        it->text = searchText(it->apps.constFirst());
        names.insert(it.key(), it->apps.constFirst().name);
    }
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::sort(m_ids, [&](const QString &a, const QString &b) {
        const int order = collator.compare(names.value(a), names.value(b));
        return order ? order < 0 : a < b;
    });
    m_ready = true;
    ++m_revision;
    Q_EMIT changed();
}

bool Catalog::isReady() const
{
    return m_ready;
}

int Catalog::count() const
{
    return int(m_ids.size());
}

int Catalog::revision() const
{
    return m_revision;
}

const QStringList &Catalog::ids() const
{
    return m_ids;
}

const App *Catalog::find(const QString &id, const QString &remote) const
{
    const auto entry = m_entries.constFind(id);
    if (entry == m_entries.constEnd()) {
        return nullptr;
    }
    for (const App &app : entry->apps) {
        if (remote.isEmpty() || app.remote == remote) {
            return &app;
        }
    }
    return nullptr;
}

QVariantMap Catalog::card(const QString &id) const
{
    const App *app = find(id);
    return app ? cardOf(*app) : QVariantMap();
}

QVariantMap Catalog::details(const QString &id, const QString &remote) const
{
    const App *app = find(id, remote);
    if (!app) {
        return {};
    }
    QVariantMap result = cardOf(*app);
    result[u"description"_s] = app->description;
    result[u"license"_s] = app->license;
    QVariantList shots;
    for (const App::Screenshot &shot : app->screenshots) {
        shots.append(QVariantMap{{u"thumbnail"_s, shot.thumbnail},
                                 {u"image"_s, shot.image},
                                 {u"caption"_s, shot.caption},
                                 {u"ratio"_s, shot.width > 0 && shot.height > 0 ? double(shot.width) / shot.height : 1.6}});
    }
    result[u"screenshots"_s] = shots;
    QVariantList releases;
    for (const App::Release &release : app->releases) {
        releases.append(QVariantMap{{u"version"_s, release.version},
                                    {u"date"_s, release.date.isValid() ? QLocale().toString(release.date.date(), QLocale::ShortFormat) : QString()},
                                    {u"notes"_s, release.notes}});
    }
    result[u"releases"_s] = releases;
    QVariantMap urls;
    for (auto it = app->urls.cbegin(); it != app->urls.cend(); ++it) {
        urls.insert(it.key(), it.value());
    }
    result[u"urls"_s] = urls;
    return result;
}

QVariantList Catalog::remotesOf(const QString &id) const
{
    QVariantList result;
    if (const auto entry = m_entries.constFind(id); entry != m_entries.constEnd()) {
        for (const App &app : entry->apps) {
            result.append(QVariantMap{{u"name"_s, app.remote}, {u"title"_s, remoteTitle(app.remote)}, {u"ref"_s, app.ref}});
        }
    }
    return result;
}

QString Catalog::remoteTitle(const QString &remote) const
{
    // The ones that we add; others say what they want.
    if (remote == "flathub"_L1) {
        return u"Flathub"_s;
    }
    if (remote == "flatpark"_L1) {
        return u"FlatPark"_s;
    }
    return m_titles.value(remote, remote);
}

QString Catalog::folded(const QString &text)
{
    const QString apart = text.normalized(QString::NormalizationForm_KD).toLower();
    QString result;
    result.reserve(apart.size());
    for (const QChar letter : apart) {
        if (letter.category() != QChar::Mark_NonSpacing) {
            result.append(letter);
        }
    }
    return result;
}

double Catalog::score(const App &app, const QString &text, const QStringList &words)
{
    // The lines of searchText().
    const QString name = text.section(u'\n', 0, 0);
    const QString id = text.section(u'\n', 1, 1);
    const QString keywords = text.section(u'\n', 2, 2);
    double total = 0;
    for (const QString &word : words) {
        double best = 0;
        if (const qsizetype at = name.indexOf(word); at >= 0) {
            const bool start = at == 0 || !name.at(at - 1).isLetterOrNumber();
            best = start ? 60 : 30;
        } else if (id.contains(word)) {
            best = 25;
        } else if (const qsizetype at = keywords.indexOf(word); at >= 0) {
            best = at == 0 || !keywords.at(at - 1).isLetterOrNumber() ? 18 : 8;
        } else if (const qsizetype at = text.indexOf(word); at >= 0) {
            best = !text.at(at - 1).isLetterOrNumber() ? 12 : 4;
        }
        if (best == 0) {
            return 0;
        }
        total += best;
    }
    total /= double(words.size());
    const QString all = words.join(u' ');
    if (name == all) {
        total += 100;
    } else if (name.startsWith(all)) {
        total += 30;
    }
    return app.desktop ? total : total * 0.7;
}

QStringList Catalog::search(const QString &query, const QHash<QString, int> &weights) const
{
    const QStringList words = folded(query).split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return {};
    }
    std::vector<std::pair<double, QString>> found;
    for (const QString &id : m_ids) {
        const Entry &entry = m_entries[id];
        if (double points = score(entry.apps.constFirst(), entry.text, words); points > 0) {
            points += 6 * std::log10(1.0 + weights.value(id));
            found.emplace_back(points, id);
        }
    }
    // They were by name, and those that are equally good stay that way.
    std::ranges::stable_sort(found, std::greater{}, &std::pair<double, QString>::first);
    QStringList result;
    for (const auto &[points, id] : found) {
        result.append(id);
    }
    return result;
}

bool Catalog::belongs(const App &app, const QString &category)
{
    if (category == "games"_L1) {
        return app.isGame();
    }
    if (category == "apps"_L1) {
        return !app.isGame() && app.desktop;
    }
    for (const Category &one : table()) {
        if (one.id == category) {
            // "Simulation" is also science, and "Emulator" may be of a computer.
            return one.games == (app.isGame() || category == "emulators"_L1) && std::ranges::any_of(one.names, [&](const QString &name) {
                       return app.categories.contains(name);
                   });
        }
    }
    return false;
}

QStringList Catalog::inCategory(const QString &category) const
{
    QStringList result;
    std::ranges::copy_if(m_ids, std::back_inserter(result), [&](const QString &id) {
        return belongs(m_entries[id].apps.constFirst(), category);
    });
    return result;
}

QStringList Catalog::inRemote(const QString &remote) const
{
    QStringList result;
    std::ranges::copy_if(m_ids, std::back_inserter(result), [&](const QString &id) {
        return find(id, remote);
    });
    return result;
}

QVariantList Catalog::categories(bool games)
{
    QVariantList result;
    for (const Category &one : table()) {
        if (one.games == games) {
            result.append(QVariantMap{{u"id"_s, one.id.toString()}, {u"title"_s, one.title.toString()}, {u"glyph"_s, one.glyph.toString()}});
        }
    }
    return result;
}

QString Catalog::categoryTitle(const App &app)
{
    for (const Category &one : table()) {
        if (belongs(app, one.id)) {
            return one.title.toString();
        }
    }
    return app.isGame() ? i18nc("@info kind of application", "Game") : i18nc("@info kind of application", "App");
}
