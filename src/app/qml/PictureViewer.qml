import QtQuick
import QtQuick.Controls as QQC2

/** A screenshot, as large as the window. */
QQC2.Popup {
    id: viewer

    property var pictures: []
    property int current: 0
    readonly property var picture: pictures[current]

    function show(index: int) {
        current = index;
        open();
    }
    function move(step: int) {
        current = (current + step + pictures.length) % pictures.length;
    }

    parent: QQC2.Overlay.overlay
    width: parent?.width ?? 0
    height: parent?.height ?? 0
    padding: 0
    modal: true
    focus: true
    background: Rectangle {
        color: Qt.alpha("black", 0.86)
        radius: Look.radius
    }
    contentItem: Item {
        focus: true
        Keys.onLeftPressed: viewer.move(-1)
        Keys.onRightPressed: viewer.move(1)
        TapHandler {
            onTapped: viewer.close()
        }
        // The small one, which is already there, while the large one comes.
        Image {
            anchors.fill: large
            visible: large.status !== Image.Ready
            source: viewer.opened ? viewer.picture?.thumbnail ?? "" : ""
            fillMode: Image.PreserveAspectFit
        }
        Image {
            id: large
            anchors { fill: parent; margins: 64 }
            source: viewer.opened ? viewer.picture?.image ?? "" : ""
            asynchronous: true
            mipmap: true
            fillMode: Image.PreserveAspectFit
        }
        Label {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 22 }
            width: Math.min(implicitWidth, parent.width - 160)
            color: "white"
            text: viewer.picture?.caption ?? ""
        }
        Repeater {
            model: viewer.pictures.length > 1 ? 2 : 0
            Rectangle {
                id: arrow
                required property int index
                x: index ? parent.width - width - 14 : 14
                anchors.verticalCenter: parent.verticalCenter
                width: 40
                height: 40
                radius: 20
                color: Qt.alpha("white", over.hovered ? 0.3 : 0.16)
                Glyph {
                    anchors.centerIn: parent
                    color: "white"
                    name: arrow.index ? "go-next-symbolic" : "go-previous-symbolic"
                }
                HoverHandler {
                    id: over
                }
                TapHandler {
                    gesturePolicy: TapHandler.WithinBounds
                    onTapped: viewer.move(arrow.index ? 1 : -1)
                }
            }
        }
    }
}
