#include "curated.h"

#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>

using namespace Qt::StringLiterals;

namespace
{
constexpr int s_hours = 12;
}

Curated::Curated(const QString &cache, QObject *parent)
    : QObject(parent)
    , m_cache(cache + "/lists"_L1)
{
    m_network.setTransferTimeout(20000);
}

void Curated::load()
{
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    const QString flathub = u"https://flathub.org/api/v2/"_s;
    ask(u"today"_s, flathub + "app-picks/app-of-the-day/"_L1 + today);
    ask(u"week"_s, flathub + "app-picks/apps-of-the-week/"_L1 + today);
    ask(u"popular"_s, flathub + "collection/popular?page=1&per_page=250"_L1);
    ask(u"trending"_s, flathub + "collection/trending?page=1&per_page=40"_L1);
    ask(u"recent"_s, flathub + "collection/recently-added?page=1&per_page=40"_L1);
    ask(u"ratings"_s, u"https://odrs.gnome.org/1.0/reviews/api/ratings"_s);
    Q_EMIT changed();
}

void Curated::ask(const QString &list, const QString &address)
{
    const QString path = m_cache + u'/' + list + ".json"_L1;
    if (QFile file(path);
        file.open(QIODevice::ReadOnly) && take(list, file.readAll()) && QFileInfo(file).lastModified().secsTo(QDateTime::currentDateTime()) < s_hours * 3600) {
        return;
    }
    if (m_asking.contains(list)) {
        return;
    }
    m_asking.append(list);
    QNetworkRequest request{QUrl(address)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, list, path] {
        reply->deleteLater();
        m_asking.removeAll(list);
        const QByteArray answer = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        if (answer.isEmpty() || !take(list, answer)) {
            qWarning("%s: %s", qPrintable(list), qPrintable(reply->errorString()));
        } else {
            QDir().mkpath(m_cache);
            if (QSaveFile file(path); file.open(QIODevice::WriteOnly)) {
                file.write(answer);
                file.commit();
            }
        }
        Q_EMIT changed();
    });
}

bool Curated::take(const QString &list, const QByteArray &answer)
{
    const QJsonObject object = QJsonDocument::fromJson(answer).object();
    if (list == "today"_L1) {
        m_today = object["app_id"_L1].toString();
        return !m_today.isEmpty();
    }
    if (list == "week"_L1) {
        const QJsonArray apps = object["apps"_L1].toArray();
        m_week.clear();
        for (const QJsonValue &app : apps) {
            m_week.append(app["app_id"_L1].toString());
        }
        return !m_week.isEmpty();
    }
    if (list == "ratings"_L1) {
        m_ratings.clear();
        for (auto it = object.begin(); it != object.end(); ++it) {
            const QJsonObject votes = it->toObject();
            int count = 0;
            double sum = 0;
            for (int stars = 1; stars <= 5; ++stars) {
                const int some = votes["star"_L1 + QString::number(stars)].toInt();
                count += some;
                sum += some * stars;
            }
            if (count > 0) {
                QString id = it.key();
                if (id.endsWith(".desktop"_L1)) {
                    id.chop(8);
                }
                // The same one can be there with both names.
                auto &rating = m_ratings[id];
                const double total = double(rating.first) * rating.second + sum;
                rating.second += count;
                rating.first = float(total / rating.second);
            }
        }
        return !m_ratings.isEmpty();
    }
    const QJsonArray hits = object["hits"_L1].toArray();
    QStringList ids;
    for (const QJsonValue &hit : hits) {
        const QString id = hit["app_id"_L1].toString();
        ids.append(id);
        if (const int installs = hit["installs_last_month"_L1].toInt()) {
            m_installs[id] = installs;
        }
    }
    if (ids.isEmpty()) {
        return false;
    }
    m_lists[list] = ids;
    return true;
}

QNetworkAccessManager *Curated::network()
{
    return &m_network;
}

QStringList Curated::featured() const
{
    QStringList result = m_week;
    if (!m_today.isEmpty()) {
        result.removeAll(m_today);
        result.prepend(m_today);
    }
    return result;
}

QStringList Curated::popular() const
{
    return m_lists.value(u"popular"_s);
}

QStringList Curated::trending() const
{
    return m_lists.value(u"trending"_s);
}

QStringList Curated::recent() const
{
    return m_lists.value(u"recent"_s);
}

const QHash<QString, int> &Curated::installs() const
{
    return m_installs;
}

QVariantMap Curated::rating(const QString &id) const
{
    const auto found = m_ratings.constFind(id);
    if (found == m_ratings.constEnd()) {
        return {{u"stars"_s, 0.0}, {u"votes"_s, 0}};
    }
    return {{u"stars"_s, found->first}, {u"votes"_s, found->second}};
}
