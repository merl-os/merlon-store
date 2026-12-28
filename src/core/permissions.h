#pragma once

#include <QString>
#include <QVariantList>

/** What a Flatpak program can reach outside its sandbox, in words that anybody understands. */
namespace Permissions
{
/**
 * @param metadata the text of its "metadata" file
 * @return the most serious ones first, as maps with: level (2 serious, 1 to know, 0 usual), glyph, title and detail.
 */
QVariantList describe(const QString &metadata);
}
