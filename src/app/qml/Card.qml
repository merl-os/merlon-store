import QtQuick
import QtQuick.Templates as T

/** The background of everything that can be clicked to see more. */
T.AbstractButton {
    id: card

    property int radius: 8

    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    background: Rectangle {
        radius: card.radius
        color: card.hovered && !card.down ? Look.cardHover : Look.card
        border.width: card.visualFocus ? 2 : 1
        border.color: card.visualFocus ? Look.ink : card.hovered ? Qt.alpha(Look.ink, 0.16) : Look.line
    }
}
