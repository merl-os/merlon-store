#pragma once

#include <QHash>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

/**
 * What the catalogues do not say: which applications are liked, which ones are new and which ones Flathub
 * recommends today. It is kept from one day to the next, and nothing is missing without network but this.
 */
class Curated : public QObject
{
    Q_OBJECT
    /** The one of today, followed by those of this week. */
    Q_PROPERTY(QStringList featured READ featured NOTIFY changed)
    Q_PROPERTY(QStringList popular READ popular NOTIFY changed)
    Q_PROPERTY(QStringList trending READ trending NOTIFY changed)
    Q_PROPERTY(QStringList recent READ recent NOTIFY changed)
    Q_PROPERTY(bool offline READ isOffline NOTIFY changed)
public:
    explicit Curated(const QString &cache, QObject *parent = nullptr);

    /** Shows what was kept, and asks for what is old. */
    void load();

    QStringList featured() const;
    QStringList popular() const;
    QStringList trending() const;
    QStringList recent() const;
    bool isOffline() const;
    /** Last month and on Flathub, of the most popular ones. */
    const QHash<QString, int> &installs() const;
    /** Opinions of the users of all distributions, on odrs.gnome.org: a map with stars (0 to 5) and votes. */
    Q_INVOKABLE QVariantMap rating(const QString &id) const;

    /** What the network answers; also for the tests. @return false if it does not make sense */
    bool take(const QString &list, const QByteArray &answer);

Q_SIGNALS:
    void changed();

private:
    void ask(const QString &list, const QString &address);

    const QString m_cache;
    QNetworkAccessManager m_network;
    QString m_today;
    QStringList m_week;
    QHash<QString, QStringList> m_lists;
    QHash<QString, int> m_installs;
    QHash<QString, std::pair<float, int>> m_ratings;
    int m_failures = 0;
};
