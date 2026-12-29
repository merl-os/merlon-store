import QtQuick
import QtQuick.Templates as T

/** Title of a group of applications. It takes to all of them, if there are more. */
T.AbstractButton {
    id: section

    property string detail
    property bool more: true

    implicitHeight: detail ? 50 : 32
    implicitWidth: Math.max(name.implicitWidth + 30, note.implicitWidth)
    enabled: more
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: click()

    contentItem: Item {
        Label {
            id: name
            text: section.text
            font.pointSize: Look.font.pointSize * 1.38
            font.weight: Font.DemiBold
            font.underline: section.visualFocus
        }
        Glyph {
            anchors { left: name.right; leftMargin: section.hovered ? 10 : 7; verticalCenter: name.verticalCenter; verticalCenterOffset: 1 }
            visible: section.more
            width: 14
            height: 14
            name: "go-next-symbolic"
            Behavior on anchors.leftMargin {
                NumberAnimation { duration: 120 }
            }
        }
        Label {
            id: note
            anchors.top: name.bottom
            anchors.topMargin: 1
            visible: section.detail
            dim: true
            small: true
            text: section.detail
        }
    }
}
