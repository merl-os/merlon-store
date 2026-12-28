import QtQuick
import org.kde.kirigami as Kirigami

/** The icon of an application: a file of its catalogue or an address. */
Item {
    id: icon

    property string source
    property real size: 48

    implicitWidth: size
    implicitHeight: size

    Image {
        id: image
        anchors.fill: parent
        source: icon.source
        sourceSize: Qt.size(icon.size * Screen.devicePixelRatio, icon.size * Screen.devicePixelRatio)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: true
        mipmap: true
    }
    Kirigami.Icon {
        anchors.fill: parent
        visible: image.status !== Image.Ready && image.status !== Image.Loading
        source: "application-x-executable"
    }
}
