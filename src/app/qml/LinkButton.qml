import QtQuick
import QtQuick.Templates as T

/** Text that takes you somewhere, or does something of little weight. */
T.AbstractButton {
    id: link

    property color color: Look.accent

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    contentItem: Label {
        id: label
        small: true
        color: link.color
        opacity: link.down ? 0.7 : 1
        font.underline: link.hovered || link.visualFocus
        text: link.text
    }
    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
}
