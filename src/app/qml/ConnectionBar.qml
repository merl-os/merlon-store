import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** Over the page, while there is no network. */
Rectangle {
    id: bar

    height: visible ? texts.height + 24 : 0
    visible: Connection.failing
    color: Qt.alpha(Look.neutral, Look.dark ? 0.16 : 0.09)

    Glyph {
        x: 24
        anchors.verticalCenter: parent.verticalCenter
        width: 20
        height: 20
        name: "network-disconnect"
        color: Look.neutral
    }
    Column {
        id: texts
        anchors { left: parent.left; leftMargin: 60; right: again.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
        Label {
            width: parent.width
            font.weight: Font.DemiBold
            text: i18nc("@info:status", "The Store cannot connect to the Internet")
        }
        Label {
            width: parent.width
            small: true
            wrapMode: Text.Wrap
            elide: Text.ElideNone
            text: i18nc("@info", "Pictures and recommendations are missing. If you use a firewall that asks for each program, such as OpenSnitch, let the Store through.")
        }
    }
    QQC2.Button {
        id: again
        anchors { right: parent.right; rightMargin: 24; verticalCenter: parent.verticalCenter }
        text: i18nc("@action:button", "Try again")
        onClicked: Connection.retry()
    }
}
