import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** Install, open, update or how much is left, depending on what happens to an application. */
Item {
    id: button

    /** As Catalog.card() gives it. */
    required property var app
    /** The big one, of the page of the application. */
    property bool large: false
    readonly property var state_: (Library.revision, Library.state(app.id ?? ""))
    readonly property string now: state_.state
    readonly property bool working: now === "queued" || now === "working"

    implicitWidth: large ? 220 : Math.max(86, main.implicitWidth)
    implicitHeight: large ? 40 : 32

    QQC2.Button {
        id: main
        anchors.fill: parent
        visible: !button.working
        highlighted: button.large || button.now === "update"
        text: switch (button.now) {
            case "installed": return i18nc("@action:button", "Open");
            case "update": return i18nc("@action:button", "Update");
            case "failed": return i18nc("@action:button", "Try again");
            default: return button.large ? i18nc("@action:button", "Install") : i18nc("@action:button short", "Get");
        }
        Accessible.name: text + " " + button.app.name
        onClicked: {
            if (button.now === "installed") {
                Library.open(button.app.id);
            } else if (button.now === "update") {
                Library.update(button.app.id);
            } else {
                Library.install(button.app.id, button.app.name, button.app.remote, button.app.ref);
            }
        }
    }
    Item {
        anchors.fill: parent
        visible: button.working

        Label {
            id: text
            anchors { left: parent.left; right: stop.left; rightMargin: 4; verticalCenter: parent.verticalCenter; verticalCenterOffset: -5 }
            small: true
            text: button.now === "queued" ? i18nc("@info:progress", "Waiting…")
                : button.state_.kind === "remove" ? i18nc("@info:progress", "Uninstalling…")
                : button.state_.progress > 0 ? Math.floor(button.state_.progress * 100) + " %"
                : i18nc("@info:progress", "Preparing…")
        }
        Rectangle {
            id: track
            anchors { left: parent.left; right: stop.left; rightMargin: 4; top: text.bottom; topMargin: 4 }
            height: 3
            radius: 1.5
            color: Qt.alpha(Look.ink, 0.15)
            Rectangle {
                width: parent.width * Math.max(0.02, button.state_.progress ?? 0)
                height: parent.height
                radius: parent.radius
                color: Look.accent
                Behavior on width {
                    NumberAnimation { duration: 150 }
                }
            }
        }
        IconButton {
            id: stop
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            implicitWidth: 26
            implicitHeight: 26
            iconSize: 12
            icon.name: "dialog-close"
            text: i18nc("@action:button", "Cancel")
            onClicked: Library.cancelApp(button.app.id)
        }
    }
}
