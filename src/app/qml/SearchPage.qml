import QtQuick
import org.appstore.core

Item {
    id: page

    property string query
    signal opened(string where)

    onQueryChanged: grid.positionViewAtBeginning()

    Column {
        id: head
        x: grid.margin
        y: 22
        width: page.width - 2 * grid.margin
        spacing: 4
        Label {
            width: parent.width
            font.pointSize: Look.font.pointSize * 1.6
            font.weight: Font.DemiBold
            text: i18nc("@title %1 is what is searched", "Results for “%1”", page.query)
        }
        Label {
            dim: true
            text: i18ncp("@info", "%1 result", "%1 results", grid.count)
        }
        LinkButton {
            visible: SystemPackages.available
            text: i18nc("@action:button %1 is what is searched", "Search “%1” in the packages of the system", page.query)
            onClicked: page.opened("packages/" + page.query)
        }
    }
    AppGrid {
        id: grid
        anchors { left: parent.left; right: parent.right; top: head.bottom; topMargin: 14; bottom: parent.bottom }
        list {
            kind: "search"
            value: page.query
            limit: 300
        }
        onOpened: where => page.opened(where)
    }
}
