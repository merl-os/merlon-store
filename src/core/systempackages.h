#pragma once

#include "catalog.h"
#include "ostree.h"

#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

/**
 * The RPM packages that are added to a system that is an image, such as Fedora Kinoite, with rpm-ostree, and updates
 * of the system and its packages. The rpm-ostree protocol and transaction locking live in Ostree; this class adds the
 * package catalogue, search, staged selections and presentation for QML.
 */
class SystemPackages : public QObject
{
    Q_OBJECT
    /** False where there is no rpm-ostree: then this part is not shown. */
    Q_PROPERTY(bool available READ isAvailable CONSTANT)
    /** Whether the list of the repositories is there. */
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    /** Those that have been added to the system, and will be there after restarting. @see package() */
    Q_PROPERTY(QVariantList added READ added NOTIFY changed)
    /** What is chosen and not applied yet. */
    Q_PROPERTY(QStringList toInstall READ toInstall NOTIFY changed)
    Q_PROPERTY(QStringList toRemove READ toRemove NOTIFY changed)
    /** True while any rpm-ostree operation (here or in another program) is running. */
    Q_PROPERTY(bool busy READ isBusy NOTIFY changed)
    /** True while a change started here (packages or update) is running. */
    Q_PROPERTY(bool working READ isWorking NOTIFY changed)
    /** What rpm-ostree is doing, while it does it. */
    Q_PROPERTY(bool applying READ isApplying NOTIFY changed)
    Q_PROPERTY(bool upgrading READ isUpgrading NOTIFY changed)
    Q_PROPERTY(bool checkingUpdates READ isCheckingUpdates NOTIFY changed)
    Q_PROPERTY(bool externalBusy READ isExternalBusy NOTIFY changed)
    Q_PROPERTY(QString step READ step NOTIFY changed)
    Q_PROPERTY(bool restartPending READ isRestartPending NOTIFY changed)
    /** Available system/package update: empty if none, or {available, newBase, title, detail, changes}. */
    Q_PROPERTY(QVariantMap update READ update NOTIFY changed)
    Q_PROPERTY(QString updateError READ updateError NOTIFY changed)
    Q_PROPERTY(QString lastUpdateCheck READ lastUpdateCheck NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    enum State {
        Unknown,
        Loading,
        Ready,
        Failed,
    };
    Q_ENUM(State)

    struct Package {
        QString name;
        QString version;
        QString summary;
        QString repository;
        qint64 size = 0;
    };

    /** @param marker is a file that only exists in this kind of system. */
    explicit SystemPackages(const QString &cache, const QString &marker = QStringLiteral("/run/ostree-booted"), QObject *parent = nullptr);

    bool isAvailable() const;
    State state() const;
    QString error() const;
    QVariantList added() const;
    QStringList toInstall() const;
    QStringList toRemove() const;
    bool isBusy() const;
    bool isWorking() const;
    bool isApplying() const;
    bool isUpgrading() const;
    bool isCheckingUpdates() const;
    bool isExternalBusy() const;
    QString step() const;
    bool isRestartPending() const;
    QVariantMap update() const;
    QString updateError() const;
    QString lastUpdateCheck() const;
    int revision() const;

    /** The first time that this part is opened: it is not needed for anything else. */
    Q_INVOKABLE void load();
    /** Refreshes status from rpm-ostree without touching the network. */
    Q_INVOKABLE void refresh();
    /**
     * A map with name, title, summary, version, repository, sizeText, icon, and state: "base" (comes with the system),
     * "added", "adding" (after restarting), "chosen", "removing" (chosen to be removed) or "none".
     */
    Q_INVOKABLE QVariantMap package(const QString &name) const;
    /** @return names, best first */
    Q_INVOKABLE QStringList search(const QString &query, int limit = 100) const;
    /** Groups of things that only make sense in the system: maps with title, description, glyph and packages. */
    Q_INVOKABLE QVariantList suggestions() const;

    Q_INVOKABLE void choose(const QString &name);
    Q_INVOKABLE void chooseRemoval(const QString &name);
    /** Takes back what was chosen. */
    Q_INVOKABLE void forget(const QString &name);
    Q_INVOKABLE void forgetAll();
    Q_INVOKABLE void apply();
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void upgrade();
    Q_INVOKABLE void cancel();
    /** The desktop asks first. */
    Q_INVOKABLE void restart();

    static QHash<QString, Package> parsePackages(const QByteArray &output);

Q_SIGNALS:
    void changed();
    void failed(const QString &message);

private:
    using Done = std::function<void(int exitCode, const QByteArray &output, const QString &error)>;
    void run(const QString &program, const QStringList &arguments, const Done &done);
    void change();

    Ostree m_ostree;
    Catalog m_catalog; ///< names and icons of those that are applications
    State m_state = Unknown;
    QString m_error;
    QHash<QString, Package> m_packages;
    QSet<QString> m_base;
    QStringList m_install;
    QStringList m_remove;
    int m_pending = 0;
    int m_revision = 0;
};
