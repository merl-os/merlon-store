import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** An RPM package. It is not a card that opens: everything there is to know is here. */
Rectangle {
    id: entry

    required property string name
    readonly property var pack: (SystemPackages.revision, SystemPackages.package(name))

    width: parent?.width ?? 0
    height: 60
    radius: 4
    color: Look.card
    border.width: 1
    border.color: pack.state === "chosen" || pack.state === "removing" ? Look.accent : Look.line

    AppIcon {
        x: 16
        anchors.verticalCenter: parent.verticalCenter
        size: 32
        visible: entry.pack.icon
        source: entry.pack.icon
    }
    Glyph {
        x: 22
        anchors.verticalCenter: parent.verticalCenter
        width: 20
        height: 20
        visible: !entry.pack.icon
        name: "package-x-generic-symbolic"
        opacity: 0.75
    }
    Column {
        anchors { left: parent.left; leftMargin: 64; right: side.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
        Row {
            spacing: 8
            Label {
                text: entry.pack.title
            }
            Label {
                visible: entry.pack.title !== entry.name
                dim: true
                text: entry.name
            }
        }
        Label {
            width: parent.width
            small: true
            dim: true
            text: entry.pack.summary
        }
    }
    Row {
        id: side
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 14
        Label {
            anchors.verticalCenter: parent.verticalCenter
            small: true
            dim: true
            text: switch (entry.pack.state) {
                case "base": return i18nc("@info:status", "Comes with the system");
                case "added": return i18nc("@info:status", "Installed");
                case "adding": return i18nc("@info:status", "After restarting");
                case "chosen": return i18nc("@info:status", "Will be installed");
                case "removing": return i18nc("@info:status", "Will be removed");
                default: return entry.pack.sizeText;
            }
        }
        QQC2.Button {
            anchors.verticalCenter: parent.verticalCenter
            visible: entry.pack.state !== "base"
            enabled: !SystemPackages.applying
            text: switch (entry.pack.state) {
                case "added":
                case "adding": return i18nc("@action:button", "Remove");
                case "chosen":
                case "removing": return i18nc("@action:button", "Undo");
                default: return i18nc("@action:button", "Add");
            }
            onClicked: {
                if (entry.pack.state === "added" || entry.pack.state === "adding") {
                    SystemPackages.chooseRemoval(entry.name);
                } else if (entry.pack.state === "none") {
                    SystemPackages.choose(entry.name);
                } else {
                    SystemPackages.forget(entry.name);
                }
            }
        }
    }
}
