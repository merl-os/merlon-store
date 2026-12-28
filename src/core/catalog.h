#pragma once

#include "app.h"
#include "appstream.h"
#include "flatpakworker.h"

#include <QFutureWatcher>
#include <QObject>
#include <QVariantMap>

/** Every application that there is in the catalogues, each one once even if several remotes have it. */
class Catalog : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ isReady NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    /** Changes with the contents, for the bindings that call functions. */
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    struct Entry {
        QList<App> apps; ///< one for each remote; the first one is the one that is shown
        QString text; ///< what is searched, in lower case and without accents
    };

    explicit Catalog(const QString &cache, QObject *parent = nullptr);
    ~Catalog() override;

    /** Reads in another thread those of these remotes, if anything has changed. */
    void setRemotes(const QList<RemoteInfo> &remotes);
    void setSources(const QList<AppStream::Source> &sources);
    /** For the tests. */
    void setApps(const QList<App> &apps);

    bool isReady() const;
    int count() const;
    int revision() const;
    const App *find(const QString &id, const QString &remote = {}) const;
    /** Of all of them, by name. */
    const QStringList &ids() const;

    /** What a card shows, or an empty map. */
    Q_INVOKABLE QVariantMap card(const QString &id) const;
    /** All that its page shows. @param remote where from; if it is empty, the first one. */
    Q_INVOKABLE QVariantMap details(const QString &id, const QString &remote = {}) const;
    /** Those where it can be installed from: maps with name, title and ref. */
    Q_INVOKABLE QVariantList remotesOf(const QString &id) const;
    Q_INVOKABLE QString remoteTitle(const QString &remote) const;

    /** Best first. @param weights installations or votes of each one, to choose between similar ones. */
    QStringList search(const QString &query, const QHash<QString, int> &weights = {}) const;
    /** Of a section of the store: "games", "office"... @see categories */
    QStringList inCategory(const QString &category) const;
    QStringList inRemote(const QString &remote) const;

    /** The sections, as maps with id, title and glyph. */
    Q_INVOKABLE static QVariantList categories(bool games);
    static bool belongs(const App &app, const QString &category);
    static QString categoryTitle(const App &app);

    /** Lower case, without accents. */
    static QString folded(const QString &text);
    /** How well it answers to these words, already folded; 0 if it does not. */
    static double score(const App &app, const QString &text, const QStringList &words);

Q_SIGNALS:
    void changed();

private:
    void take(const QList<App> &apps);

    const QString m_cache;
    QList<AppStream::Source> m_sources;
    QHash<QString, QString> m_titles;
    QStringList m_stamps;
    QHash<QString, Entry> m_entries;
    QStringList m_ids;
    QFutureWatcher<QList<App>> m_watcher;
    bool m_ready = false;
    int m_revision = 0;
};
