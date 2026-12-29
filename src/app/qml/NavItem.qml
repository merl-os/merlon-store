import QtQuick
import QtQuick.Templates as T

/** An entry of the bar on the left. */
T.AbstractButton {
    id: item

    property string glyph
    property bool current: false
    /** In a circle over the icon, if it is not zero. */
    property int count: 0
    property bool busy: false

    implicitHeight: 56
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: 4
        color: item.current ? Qt.alpha(Look.ink, item.hovered ? 0.07 : 0.05)
             : item.down ? Look.pressed : item.hovered ? Look.hover : "transparent"
        border.width: item.visualFocus ? 2 : 0
        border.color: Look.ink

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: item.down ? 14 : 24
            radius: 1.5
            visible: item.current
            color: Look.accent
            Behavior on height {
                NumberAnimation { duration: 120 }
            }
        }
    }
    contentItem: Item {
        Glyph {
            id: glyph
            anchors.horizontalCenter: parent.horizontalCenter
            y: 10
            width: 20
            height: 20
            name: item.glyph
            color: item.current ? Look.accent : Look.ink
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 33
            width: Math.min(implicitWidth, parent.width - 2)
            small: true
            font.pointSize: Look.smallFont.pointSize * 0.94
            text: item.text
            color: item.current ? Look.accent : Look.ink
        }
        Rectangle {
            x: glyph.x + 12
            y: 4
            width: Math.max(height, number.implicitWidth + 8)
            height: 16
            radius: 8
            visible: item.count > 0
            color: Look.accent
            Label {
                id: number
                anchors.centerIn: parent
                small: true
                font.pointSize: Look.smallFont.pointSize * 0.85
                text: item.count
                color: Look.accentInk
            }
        }
    }
}
