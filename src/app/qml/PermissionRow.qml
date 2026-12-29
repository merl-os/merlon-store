import QtQuick

/** A permission inside a card. */
SettingRow {
    id: row

    required property string appId
    required property var entry

    implicitHeight: Math.max(54, texts.height + 18)

    Column {
        id: texts
        anchors { left: parent.left; right: control.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
        Label {
            width: parent.width
            elide: Text.ElideMiddle
            text: row.entry.title ?? ""
        }
        Label {
            width: parent.width
            visible: text
            small: true
            dim: true
            wrapMode: Text.Wrap
            elide: Text.ElideNone
            text: row.entry.detail ?? ""
        }
    }
    PermissionControl {
        id: control
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        appId: row.appId
        entry: row.entry
    }
}
