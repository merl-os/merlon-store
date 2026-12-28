import QtQuick
import org.appstore.core

/** A line of the library, with its buttons on the right. */
Card {
    id: entry

    /** With id and name. */
    required property var app
    property string detail
    property bool bad: false
    /** From 0 to 1; negative if there is nothing to tell. */
    property real progress: -1
    default property alias buttons: row.data
    readonly property var card: (Catalog.revision, Catalog.card(app.id))

    width: parent?.width ?? 0
    implicitHeight: 64
    radius: 4
    text: app.name

    contentItem: Item {
        AppIcon {
            id: icon
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            size: 36
            visible: entry.app.id
            source: entry.card.icon ?? ""
        }
        Glyph {
            anchors.centerIn: icon
            width: 24
            height: 24
            visible: !entry.app.id
            name: "plugins"
        }
        Column {
            anchors { left: icon.right; leftMargin: 16; right: row.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            Label {
                width: parent.width
                text: entry.card.name ?? entry.app.name
            }
            Label {
                width: parent.width
                small: true
                dim: !entry.bad
                color: entry.bad ? Look.negative : Look.dimInk
                text: entry.detail
            }
        }
        Row {
            id: row
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 8
        }
        Rectangle {
            anchors { left: parent.left; bottom: parent.bottom; leftMargin: 2; bottomMargin: 1 }
            width: (parent.width - 4) * entry.progress
            height: 3
            radius: 1.5
            visible: entry.progress >= 0
            color: Look.accent
        }
    }
}
