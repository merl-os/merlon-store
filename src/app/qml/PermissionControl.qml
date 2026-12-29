pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** What changes a permission, according to its kind, and the button that leaves it as it came. */
Row {
    id: control

    required property string appId
    /** One of those of Library.permissions(). */
    required property var entry
    readonly property string kind: entry.kind ?? ""
    readonly property string value: entry.value ?? ""
    /** What the user has added and the application does not ask for. */
    readonly property bool added: (entry.changed ?? false) && !["shared", "sockets", "devices", "features"].includes(kind)
        && (entry.original === undefined || entry.original === null || ["", "off", "none"].includes(entry.original))
    readonly property bool service: kind === "session" || kind === "system"
    readonly property bool leaving: entry.name === "org.freedesktop.Flatpak"

    function set(value: string) {
        Library.setPermission(appId, kind, entry.name, value);
    }

    spacing: 8

    IconButton {
        anchors.verticalCenter: parent.verticalCenter
        visible: control.entry.changed ?? false
        icon.name: control.added && !control.leaving ? "edit-delete" : "edit-undo"
        text: control.added && !control.leaving ? i18nc("@action:button", "Remove") : i18nc("@action:button", "Leave it as it came")
        onClicked: Library.restorePermission(control.appId, control.kind, control.entry.name)
    }
    ComboBox {
        anchors.verticalCenter: parent.verticalCenter
        visible: control.kind === "filesystems"
        implicitWidth: 170
        Accessible.name: control.entry.title ?? ""
        model: [
            {value: "off", text: i18nc("@item:inlistbox access to a folder", "No access")},
            {value: "ro", text: i18nc("@item:inlistbox access to a folder", "Only read")},
            {value: "rw", text: i18nc("@item:inlistbox access to a folder", "Read and change")},
        ]
        // "create" also makes the folder if it is not there.
        chosen: control.value === "create" ? "rw" : control.value
        onPicked: value => control.set(value)
    }
    ComboBox {
        anchors.verticalCenter: parent.verticalCenter
        visible: control.service && !control.leaving
        implicitWidth: 170
        Accessible.name: control.entry.title ?? ""
        model: [
            {value: "none", text: i18nc("@item:inlistbox access to a service", "No access")},
            {value: "see", text: i18nc("@item:inlistbox access to a service", "See it")},
            {value: "talk", text: i18nc("@item:inlistbox access to a service", "Talk to it")},
            {value: "own", text: i18nc("@item:inlistbox access to a service", "Be it")},
        ]
        chosen: control.value
        onPicked: value => control.set(value)
    }
    QQC2.TextField {
        id: field
        anchors.verticalCenter: parent.verticalCenter
        visible: control.kind === "environment"
        width: 220
        Accessible.name: control.entry.title ?? ""
        text: control.value
        placeholderText: control.entry.value === null || control.entry.value === undefined ? i18nc("@info:placeholder a variable", "Not set") : i18nc("@info:placeholder a variable", "Empty")
        onEditingFinished: {
            if (text !== control.value) {
                control.set(text);
            }
        }
    }
    QQC2.Switch {
        anchors.verticalCenter: parent.verticalCenter
        visible: ["shared", "sockets", "devices", "features"].includes(control.kind) || control.leaving
        Accessible.name: control.entry.title ?? ""
        checked: control.leaving ? control.value === "talk" || control.value === "own" : control.value === "on"
        onToggled: control.set(control.leaving ? (checked ? "talk" : "none") : checked ? "on" : "off")
    }
}
