import QtQuick
import QtQuick.Controls as QQC2

/** A page that is longer than the window. What it holds goes in a column with margins. */
Flickable {
    id: page

    default property alias content: column.data
    readonly property int margin: width > 900 ? 40 : 24
    readonly property int inside: Math.min(1320, width - 2 * margin)
    property alias spacing: column.spacing

    contentHeight: column.height + 64
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

    Column {
        id: column
        x: Math.max(page.margin, Math.round((page.width - page.inside) / 2))
        y: 24
        width: page.inside
        spacing: 14
    }
}
