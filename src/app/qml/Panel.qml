import QtQuick

/** A part of the page of an application. */
Rectangle {
    id: panel

    property string title
    property string detail
    default property alias content: column.data

    width: parent?.width ?? 0
    height: column.height + column.y + 22
    radius: 8
    color: Look.card
    border.width: 1
    border.color: Look.line

    Label {
        id: heading
        x: 24
        y: 18
        font.pointSize: Look.font.pointSize * 1.25
        font.weight: Font.DemiBold
        text: panel.title
    }
    Label {
        id: note
        anchors { left: heading.left; top: heading.bottom; topMargin: 1 }
        visible: panel.detail
        small: true
        dim: true
        text: panel.detail
    }
    Column {
        id: column
        x: 24
        y: heading.y + heading.height + (note.visible ? note.height : 0) + 12
        width: panel.width - 48
        spacing: 14
    }
}
