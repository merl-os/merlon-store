pragma ComponentBehavior: Bound

import QtQuick
import org.appstore.core

/** Every application, or every game, by section. */
Item {
    id: page

    required property bool games
    /** Empty for all of them. */
    property string category
    signal opened(string where)
    readonly property string section: games ? "games" : "apps"

    onCategoryChanged: grid.positionViewAtBeginning()

    Column {
        id: head
        x: grid.margin
        y: 22
        width: page.width - 2 * grid.margin
        spacing: 14
        Item {
            width: parent.width
            height: title.height
            Label {
                id: title
                font.pointSize: Look.font.pointSize * 1.9
                font.weight: Font.DemiBold
                text: page.games ? i18nc("@title page", "Games") : i18nc("@title page", "Apps")
            }
            Row {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 10
                ComboBox {
                    implicitWidth: 170
                    Accessible.name: i18nc("@label:listbox", "Source")
                    model: [{value: "", text: i18nc("@item:inlistbox", "All sources")}, ...Library.remotes.filter(remote => remote.enabled).map(remote => ({value: remote.name, text: Catalog.remoteTitle(remote.name)}))]
                    chosen: grid.list.remote
                    onPicked: value => grid.list.remote = value
                }
                ComboBox {
                    implicitWidth: 170
                    Accessible.name: i18nc("@label:listbox", "Order")
                    model: [
                        {value: "popular", text: i18nc("@item:inlistbox order", "Most popular")},
                        {value: "updated", text: i18nc("@item:inlistbox order", "Recently updated")},
                        {value: "name", text: i18nc("@item:inlistbox order", "Name")},
                    ]
                    chosen: grid.list.order
                    onPicked: value => grid.list.order = value
                }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            Chip {
                text: i18nc("@option:radio every section", "All")
                checked: page.category === ""
                onClicked: page.opened(page.section)
            }
            Repeater {
                model: Catalog.categories(page.games)
                Chip {
                    required property var modelData
                    glyph: modelData.glyph
                    text: modelData.title
                    checked: page.category === modelData.id
                    onClicked: page.opened(page.section + "/" + modelData.id)
                }
            }
        }
        Label {
            dim: true
            text: i18ncp("@info", "%1 result", "%1 results", grid.count)
        }
    }
    AppGrid {
        id: grid
        anchors { left: parent.left; right: parent.right; top: head.bottom; topMargin: 8; bottom: parent.bottom }
        list {
            kind: "category"
            value: page.category || page.section
            order: "popular"
        }
        onOpened: where => page.opened(where)
    }
}
