pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** Many applications: only those that are seen are made. */
GridView {
    id: grid

    property alias list: apps
    readonly property int margin: width > 900 ? 40 : 24
    readonly property int columns: Math.max(1, Math.floor((width - 2 * margin + 12) / 340))
    signal opened(string where)

    leftMargin: margin
    rightMargin: margin - 12
    topMargin: 4
    bottomMargin: 32
    cellWidth: Math.floor((width - 2 * margin + 12) / columns)
    cellHeight: 96
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    model: apps
    QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

    AppList {
        id: apps
        catalog: Catalog
        curated: Curated
    }
    delegate: Item {
        id: cell
        required property var app
        width: grid.cellWidth
        height: grid.cellHeight
        AppEntry {
            width: parent.width - 12
            app: cell.app
            onClicked: grid.opened("app/" + app.id)
        }
    }
}
