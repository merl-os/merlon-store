import QtQuick
import QtQuick.Templates as T

/** One of several to choose from, in a row. */
T.AbstractButton {
    id: chip

    property string glyph

    implicitWidth: row.implicitWidth + 24
    implicitHeight: 32
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: 16
        color: chip.checked ? Look.accent : chip.hovered ? Look.hover : Look.card
        border.width: chip.visualFocus ? 2 : chip.checked ? 0 : 1
        border.color: chip.visualFocus ? Look.ink : Look.line
    }
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 7
            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                visible: chip.glyph
                width: 14
                height: 14
                name: chip.glyph
                color: chip.checked ? Look.accentInk : Look.ink
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: chip.text
                color: chip.checked ? Look.accentInk : Look.ink
            }
        }
    }
}
