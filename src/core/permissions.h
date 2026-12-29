#pragma once

#include <QMap>
#include <QString>
#include <QVariantMap>

/**
 * What a Flatpak program can reach: what its "metadata" file asks for, with what the files of overrides change on top.
 *
 * Each permission has a kind, a name and a value:
 *  - shared, sockets, devices, features: "on" or "off".
 *  - filesystems: "ro", "rw", "create" or "off". The name is a folder, as Flatpak writes them.
 *  - persistent: "on" or "off". The name is a folder of its own that it keeps.
 *  - session, system: "see", "talk", "own" or "none". The name is that of a D-Bus service.
 *  - environment: any text, or null if the variable is not there.
 */
class PermissionSet
{
public:
    PermissionSet() = default;
    explicit PermissionSet(const QString &text);

    /** Puts over it what a file of metadata or overrides says. */
    void merge(const QString &text);
    /** Also for those that are not mentioned anywhere. */
    QString value(const QString &kind, const QString &name) const;
    QMap<QString, QString> all(const QString &kind) const;
    bool isOn(const QString &kind, const QString &name) const;

    /** What the permissions that are not mentioned anywhere have. */
    static QString nothing(const QString &kind);
    /** Whether this can be written in a file of overrides. */
    static bool isValid(const QString &kind, const QString &name, const QString &value);

private:
    QMap<QString, QMap<QString, QString>> m_values;
};

/** The files where the user changes what the programs can do. They are those of "flatpak override" and Flatseal. */
class Overrides
{
public:
    /** @param user, system the folders of the Flatpak installations; empty for the usual ones */
    explicit Overrides(const QString &user = {}, const QString &system = {});

    /** Without what the user has changed for this program alone. */
    PermissionSet original(const QString &id, const QString &metadata) const;
    PermissionSet current(const QString &id, const QString &metadata) const;
    /** Writes only what is different from the original. @return an error, or empty */
    QString set(const QString &id, const QString &metadata, const QString &kind, const QString &name, const QString &value) const;
    /** Forgets what the user has said about this permission. */
    QString restore(const QString &id, const QString &kind, const QString &name) const;
    /** And about all of them. */
    QString restoreAll(const QString &id) const;

private:
    QString file(const QString &id) const;

    const QString m_user;
    const QString m_system;
};

/** The same, in words that anybody understands. */
namespace Permissions
{
/** The most serious ones first, as maps with: level (2 serious, 1 to know, 0 usual), glyph, title and detail. */
QVariantList describe(const PermissionSet &set);
/**
 * A map with:
 *  - level: that of the most serious one
 *  - summary: @see describe
 *  - main: what matters most, as maps with: kind, name, glyph, title, detail, value, original, changed
 *  - folders: the rest of the folders, in the same way
 *  - groups: everything else, as maps with: kind, glyph, title, detail, entries
 *  - changed: how many are not as in the original
 */
QVariantMap report(const PermissionSet &current, const PermissionSet &original);
}
