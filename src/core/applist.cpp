#include "applist.h"

using namespace Qt::StringLiterals;

AppList::AppList(QObject *parent)
    : QAbstractListModel(parent)
{
}

template<typename T>
void AppList::set(T &member, const T &value)
{
    if (member != value) {
        member = value;
        updateLater();
        Q_EMIT changed();
    }
}

void AppList::setCatalog(Catalog *catalog)
{
    if (catalog != m_catalog) {
        m_catalog = catalog;
        if (catalog) {
            connect(catalog, &Catalog::changed, this, &AppList::updateLater);
        }
        updateLater();
        Q_EMIT changed();
    }
}

void AppList::setCurated(Curated *curated)
{
    if (curated != m_curated) {
        m_curated = curated;
        if (curated) {
            connect(curated, &Curated::changed, this, &AppList::updateLater);
        }
        updateLater();
        Q_EMIT changed();
    }
}

void AppList::setKind(const QString &kind)
{
    set(m_kind, kind);
}

void AppList::setValue(const QString &value)
{
    set(m_value, value);
}

void AppList::setIds(const QStringList &ids)
{
    set(m_wanted, ids);
}

void AppList::setOrder(const QString &order)
{
    set(m_order, order);
}

void AppList::setRemote(const QString &remote)
{
    set(m_remote, remote);
}

void AppList::setLimit(int limit)
{
    set(m_limit, limit);
}

int AppList::count() const
{
    return int(m_shown.size());
}

const QStringList &AppList::shown() const
{
    return m_shown;
}

void AppList::updateLater()
{
    if (!m_waiting) {
        m_waiting = true;
        QMetaObject::invokeMethod(this, &AppList::update, Qt::QueuedConnection);
    }
}

void AppList::update()
{
    m_waiting = false;
    QStringList ids;
    if (m_catalog) {
        const auto weights = m_curated ? m_curated->installs() : QHash<QString, int>();
        if (m_kind == "search"_L1) {
            ids = m_catalog->search(m_value, weights);
        } else if (m_kind == "category"_L1) {
            ids = m_catalog->inCategory(m_value);
        } else if (m_kind == "remote"_L1) {
            ids = m_catalog->inRemote(m_value);
        } else {
            for (const QString &id : std::as_const(m_wanted)) {
                if (m_catalog->find(id) && !ids.contains(id)) {
                    ids.append(id);
                }
            }
        }
        if (!m_remote.isEmpty()) {
            ids.removeIf([this](const QString &id) {
                return !m_catalog->find(id, m_remote);
            });
        }
        if (m_order == "popular"_L1) {
            std::ranges::stable_sort(ids, std::greater{}, [&](const QString &id) {
                return weights.value(id);
            });
        } else if (m_order == "updated"_L1) {
            std::ranges::stable_sort(ids, std::greater{}, [&](const QString &id) {
                const App *app = m_catalog->find(id, m_remote);
                return app->releases.isEmpty() ? qint64(0) : app->releases.constFirst().date.toSecsSinceEpoch();
            });
        }
        if (m_limit > 0 && ids.size() > m_limit) {
            ids.resize(m_limit);
        }
    }
    const int revision = m_catalog ? m_catalog->revision() : 0;
    if (ids != m_shown || revision != m_revision) {
        beginResetModel();
        m_shown = ids;
        m_revision = revision;
        endResetModel();
    }
    Q_EMIT counted();
}

int AppList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant AppList::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid) || !m_catalog) {
        return {};
    }
    const QString id = m_shown.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return id;
    case AppRole:
        return m_catalog->card(id);
    default:
        return {};
    }
}

QHash<int, QByteArray> AppList::roleNames() const
{
    return {{AppRole, "app"}};
}
