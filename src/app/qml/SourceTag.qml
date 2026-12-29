import QtQuick
import org.appstore.core

/** Where an application comes from. */
Rectangle {
    id: tag

    required property string remote

    implicitWidth: label.implicitWidth + 14
    implicitHeight: 20
    radius: 10
    color: Qt.alpha(remote === "flatpark" ? Look.neutral : Look.accent, Look.dark ? 0.22 : 0.11)

    Label {
        id: label
        anchors.centerIn: parent
        small: true
        color: tag.remote === "flatpark" ? Look.neutral : Look.accent
        text: Catalog.remoteTitle(tag.remote)
    }
}
