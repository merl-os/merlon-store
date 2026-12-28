import QtQuick
import org.appstore.core

/** An application in a row: a large icon, and under it what it is. */
Card {
    id: tile

    required property var app
    property bool showsSource: false

    implicitWidth: 168
    implicitHeight: 226
    text: app.name

    contentItem: Item {
        Rectangle {
            x: 1
            y: 1
            width: parent.width - 2
            height: 122
            topLeftRadius: 7
            topRightRadius: 7
            readonly property color chosen: Look.dark ? tile.app.darkColor : tile.app.lightColor
            color: chosen.a > 0 && tile.app.lightColor.valid ? Qt.alpha(chosen, Look.dark ? 0.55 : 0.45) : Qt.alpha(Look.ink, Look.dark ? 0.06 : 0.035)
            AppIcon {
                anchors.centerIn: parent
                size: 72
                source: tile.app.icon
                scale: tile.hovered ? 1.05 : 1
                Behavior on scale {
                    NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
                }
            }
        }
        Column {
            x: 12
            y: 132
            width: parent.width - 24
            spacing: 2
            Label {
                width: parent.width
                text: tile.app.name
                font.weight: Font.DemiBold
            }
            Label {
                width: parent.width
                small: true
                dim: true
                text: tile.app.category
            }
        }
        Stars {
            x: 12
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 14
            appId: tile.app.id
        }
        SourceTag {
            anchors { right: parent.right; rightMargin: 10; bottom: parent.bottom; bottomMargin: 11 }
            visible: tile.showsSource || tile.app.remote !== "flathub"
            remote: tile.app.remote
        }
    }
}
