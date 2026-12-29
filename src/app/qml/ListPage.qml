import QtQuick
import org.appstore.core

/** All of one of the lists of the home page. */
Item {
    id: page

    /** "trending", "recent" or the name of a remote. */
    property string list
    signal opened(string where)
    readonly property bool remote: list !== "trending" && list !== "recent"

    Column {
        id: head
        x: grid.margin
        y: 22
        width: page.width - 2 * grid.margin
        spacing: 6
        Label {
            font.pointSize: Look.font.pointSize * 1.9
            font.weight: Font.DemiBold
            text: page.list === "trending" ? i18nc("@title:group", "Trending")
                : page.list === "recent" ? i18nc("@title:group", "New") : Catalog.remoteTitle(page.list)
        }
        Label {
            width: parent.width
            visible: page.list === "flatpark"
            dim: true
            wrapMode: Text.Wrap
            text: i18nc("@info", "FlatPark downloads each application from the servers of its developer and checks that it is the one that was reviewed. It has fewer requirements than Flathub, and many of its packages are not made by the developers: look at the permissions before installing.")
        }
    }
    AppGrid {
        id: grid
        anchors { left: parent.left; right: parent.right; top: head.bottom; topMargin: 14; bottom: parent.bottom }
        list {
            kind: page.remote ? "remote" : "ids"
            value: page.remote ? page.list : ""
            ids: page.list === "trending" ? Curated.trending : page.list === "recent" ? Curated.recent : []
            order: page.remote ? "updated" : ""
        }
        onOpened: where => page.opened(where)
    }
}
