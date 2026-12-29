#pragma once

#include "catalog.h"

#include <QObject>
#include <QSet>
#include <QVariantList>

#include <functional>

/**
 * The RPM packages that are added to a system that is an image, such as Fedora Kinoite, with rpm-ostree. They do not
 * work like an application: each change makes a new version of the system, which is used after restarting, so
 * they are chosen first and then applied all together.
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
    /** What rpm-ostree is doing, while it does it. */
    Q_PROPERTY(bool applying READ isApplying NOTIFY changed)
    Q_PROPERTY(QString step READ step NOTIFY changed)
    Q_PROPERTY(bool restartPending READ isRestartPending NOTIFY changed)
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
    struct Status {
        bool valid = false;
        bool restartPending = false;
        QStringList requested; ///< in the version that starts next
        QStringList current; ///< in the one that is running
    };

    /** @param marker is a file that only exists in this kind of system. */
    explicit SystemPackages(const QString &cache, const QString &marker = QStringLiteral("/run/ostree-booted"), QObject *parent = nullptr);

    bool isAvailable() const;
    State state() const;
    QString error() const;
    QVariantList added() const;
    QStringList toInstall() const;
    QStringList toRemove() const;
    bool isApplying() const;
    QString step() const;
    bool isRestartPending() const;
    int revision() const;

    /** The first time that this part is opened: it is not needed for anything else. */
    Q_INVOKABLE void load();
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
    Q_INVOKABLE void cancel();
    /** The desktop asks first. */
    Q_INVOKABLE void restart();

    static Status parseStatus(const QByteArray &json);
    static QHash<QString, Package> parsePackages(const QByteArray &output);
    static QStringList applyArguments(const QStringList &install, const QStringList &remove);

Q_SIGNALS:
    void changed();
    void failed(const QString &message);

private:
    using Done = std::function<void(int exitCode, const QByteArray &output, const QString &error)>;
    void run(const QString &program, const QStringList &arguments, const Done &done, bool withSteps = false);
    void readStatus();
    void change();

    const bool m_available;
    Catalog m_catalog; ///< names and icons of those that are applications
    State m_state = Unknown;
    QString m_error;
    QHash<QString, Package> m_packages;
    QSet<QString> m_base;
    Status m_status;
    QStringList m_install;
    QStringList m_remove;
    QString m_step;
    int m_pending = 0;
    int m_revision = 0;
    bool m_applying = false;
    bool m_cancelled = false;
};
