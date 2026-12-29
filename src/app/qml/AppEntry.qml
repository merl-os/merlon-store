import QtQuick
import org.appstore.core

/** An application in a list: small icon, what it does and its button. */
Card {
    id: entry

    required property var app
    /** Its place among the most popular ones; 0 for none. */
    property int place: 0

    implicitWidth: 330
    implicitHeight: 84
    text: app.name

    contentItem: Item {
        Label {
            id: number
            x: 14
            width: entry.place > 0 ? 22 : 0
            visible: entry.place > 0
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignHCenter
            font.weight: Font.DemiBold
            dim: true
            text: entry.place
        }
        AppIcon {
            id: icon
            x: number.x + (entry.place > 0 ? 32 : 0)
            anchors.verticalCenter: parent.verticalCenter
            size: 52
            source: entry.app.icon
        }
        Column {
            anchors { left: icon.right; leftMargin: 14; right: get.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
            spacing: 1
            Label {
                width: parent.width
                text: entry.app.name
                font.weight: Font.DemiBold
            }
            Label {
                width: parent.width
                small: true
                dim: true
                text: entry.app.summary
            }
            Row {
                id: facts
                width: parent.width
                spacing: 8
                Stars {
                    id: stars
                    anchors.verticalCenter: parent.verticalCenter
                    appId: entry.app.id
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, facts.width - (stars.visible ? stars.width + facts.spacing : 0))
                    small: true
                    dim: true
                    text: entry.app.remote === "flathub" ? entry.app.category : Catalog.remoteTitle(entry.app.remote)
                }
            }
        }
        GetButton {
            id: get
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            app: entry.app
        }
    }
}
