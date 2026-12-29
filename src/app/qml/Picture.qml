import QtQuick
import org.appstore.core

/** A picture that comes from the network, or from a file. If it cannot be loaded it says so, and it is asked for again later. */
Item {
    id: picture

    property string source
    property alias status: image.status
    property alias fillMode: image.fillMode
    property alias sourceSize: image.sourceSize
    /** Where there is something else to show instead. */
    property bool quiet: false

    implicitWidth: image.implicitWidth
    implicitHeight: image.implicitHeight

    Image {
        id: image
        anchors.fill: parent
        source: picture.source
        asynchronous: true
        mipmap: true
        fillMode: Image.PreserveAspectFit
    }
    Connections {
        target: Connection
        function onAttemptChanged() {
            if (image.status === Image.Error) {
                image.source = "";
                image.source = Qt.binding(() => picture.source);
            }
        }
    }
    Column {
        anchors.centerIn: parent
        visible: !picture.quiet && image.status === Image.Error
        spacing: 8
        Glyph {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 32
            height: 32
            name: "view-preview"
            color: Look.dimInk
        }
        Label {
            width: Math.min(implicitWidth, picture.width - 24)
            small: true
            dim: true
            text: i18nc("@info:status", "The picture could not be loaded")
        }
    }
}
