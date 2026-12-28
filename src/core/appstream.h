#pragma once

#include "app.h"

#include <QByteArray>

/** Reads the catalogues of AppStream: what Flatpak remotes and Fedora say about their applications. */
namespace AppStream
{
/** Where a catalogue comes from. */
struct Source {
    QString file; ///< appstream.xml or appstream.xml.gz
    QString icons; ///< folder with 64x64 and 128x128
    QString remote; ///< of Flatpak; empty for the packages of the system
    bool operator==(const Source &) const = default;
};

/** @param languages the ones that are wanted, best first, such as {"es_ES", "es"}. English is always the last one. */
QList<App> parse(const QByteArray &xml, const Source &source, const QStringList &languages);

/** Reads its file, or what is kept in @p cache from the last time if it has not changed. */
QList<App> load(const Source &source, const QStringList &languages, const QString &cache);
}
