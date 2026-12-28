pragma ComponentBehavior: Bound

import QtQuick
import org.appstore.core

/** As many applications as there is room for, in one line. */
Column {
    id: row

    property alias title: heading.text
    property alias detail: heading.detail
    property alias list: apps
    property bool showsSource: false
    signal opened(string where)
    signal more()

    readonly property int columns: Math.max(2, Math.floor((width + 12) / 178))

    width: parent?.width ?? 0
    visible: apps.count > 0
    spacing: 10

    AppList {
        id: apps
        catalog: Catalog
        curated: Curated
        limit: 12
    }
    SectionTitle {
        id: heading
        onClicked: row.more()
    }
    Row {
        spacing: 12
        Repeater {
            model: apps
            AppTile {
                required property int index
                visible: index < row.columns
                width: (row.width - 12 * (row.columns - 1)) / row.columns
                showsSource: row.showsSource
                onClicked: row.opened("app/" + app.id)
            }
        }
    }
}
