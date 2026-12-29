pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

ScrollPage {
    id: page

    signal opened(string where)

    spacing: 30

    Hero {
        width: parent.width
        visible: count > 0
        onOpened: where => page.opened(where)
    }
    // The first time, while the catalogues are being downloaded.
    Column {
        width: parent.width
        visible: Catalog.count === 0
        topPadding: 120
        spacing: 14
        QQC2.BusyIndicator {
            anchors.horizontalCenter: parent.horizontalCenter
            running: parent.visible && Library.checking
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: Library.checking || !Catalog.ready ? i18nc("@info:progress", "Downloading the catalogue of applications…")
                : i18nc("@info", "The catalogue could not be downloaded. Check the network connection.")
        }
        QQC2.Button {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: !Library.checking && Catalog.ready
            text: i18nc("@action:button", "Try again")
            onClicked: Library.check()
        }
    }

    Column {
        id: top
        readonly property int columns: Math.max(1, Math.floor((width + 12) / 340))
        width: parent.width
        spacing: 10
        visible: popular.count > 0
        AppList {
            id: popular
            catalog: Catalog
            curated: Curated
            kind: "category"
            value: "apps"
            order: "popular"
            limit: 9
        }
        SectionTitle {
            text: i18nc("@title:group", "Top apps")
            detail: i18nc("@info", "The most installed ones this month")
            onClicked: page.opened("apps")
        }
        Grid {
            columns: top.columns
            spacing: 12
            flow: Grid.LeftToRight
            Repeater {
                model: popular
                AppEntry {
                    required property int index
                    visible: index < Math.floor(popular.count / top.columns) * top.columns
                    width: (top.width - 12 * (top.columns - 1)) / top.columns
                    place: index + 1
                    onClicked: page.opened("app/" + app.id)
                }
            }
        }
    }
    TileRow {
        title: i18nc("@title:group", "Trending")
        detail: i18nc("@info", "What more and more people install")
        list.ids: Curated.trending
        onOpened: where => page.opened(where)
        onMore: page.opened("list/trending")
    }
    TileRow {
        title: i18nc("@title:group", "Top games")
        list { kind: "category"; value: "games"; order: "popular" }
        onOpened: where => page.opened(where)
        onMore: page.opened("games")
    }
    TileRow {
        title: i18nc("@title:group", "From FlatPark")
        detail: i18nc("@info", "Official versions that their developers publish for Linux, packaged by the community")
        list { kind: "remote"; value: "flatpark"; remote: "flatpark"; order: "updated" }
        onOpened: where => page.opened(where)
        onMore: page.opened("list/flatpark")
    }
    TileRow {
        title: i18nc("@title:group", "New")
        detail: i18nc("@info", "The last ones to arrive on Flathub")
        list.ids: Curated.recent
        onOpened: where => page.opened(where)
        onMore: page.opened("list/recent")
    }
}
