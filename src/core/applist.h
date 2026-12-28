#pragma once

#include "catalog.h"
#include "curated.h"

#include <QAbstractListModel>

/** Some of the applications of the catalogue, for a view. */
class AppList : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(Catalog *catalog MEMBER m_catalog WRITE setCatalog NOTIFY changed)
    Q_PROPERTY(Curated *curated MEMBER m_curated WRITE setCurated NOTIFY changed)
    /** Which ones: "ids", "search", "category" or "remote". */
    Q_PROPERTY(QString kind MEMBER m_kind WRITE setKind NOTIFY changed)
    /** The text, the section or the remote. */
    Q_PROPERTY(QString value MEMBER m_value WRITE setValue NOTIFY changed)
    /** With kind "ids"; those that are not in the catalogue are left out. */
    Q_PROPERTY(QStringList ids MEMBER m_wanted WRITE setIds NOTIFY changed)
    /** "popular", "name" or "updated"; empty to leave them as they come. */
    Q_PROPERTY(QString order MEMBER m_order WRITE setOrder NOTIFY changed)
    /** Only from this remote, if it is not empty. */
    Q_PROPERTY(QString remote MEMBER m_remote WRITE setRemote NOTIFY changed)
    Q_PROPERTY(int limit MEMBER m_limit WRITE setLimit NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY counted)
public:
    enum Role {
        AppRole = Qt::UserRole + 1, ///< as Catalog::card()
    };

    explicit AppList(QObject *parent = nullptr);

    void setCatalog(Catalog *catalog);
    void setCurated(Curated *curated);
    void setKind(const QString &kind);
    void setValue(const QString &value);
    void setIds(const QStringList &ids);
    void setOrder(const QString &order);
    void setRemote(const QString &remote);
    void setLimit(int limit);
    int count() const;
    const QStringList &shown() const;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void changed();
    void counted();

private:
    template<typename T>
    void set(T &member, const T &value);
    /** Once, however many properties change at the same time. */
    void updateLater();
    void update();

    Catalog *m_catalog = nullptr;
    Curated *m_curated = nullptr;
    QString m_kind = QStringLiteral("ids");
    QString m_value;
    QStringList m_wanted;
    QString m_order;
    QString m_remote;
    int m_limit = 0;
    QStringList m_shown;
    int m_revision = -1;
    bool m_waiting = false;
};
