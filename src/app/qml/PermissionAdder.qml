import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** The last row of a list of permissions, to write one that is not there. */
SettingRow {
    id: adder

    required property string appId
    required property string kind
    /** As in "NAME=value" for the variables. */
    readonly property string name: (kind === "environment" ? field.text.split("=")[0] : field.text).trim()
    readonly property string value: kind === "environment" ? field.text.slice(field.text.indexOf("=") + 1) : kind === "persistent" ? "on" : "talk"
    readonly property bool good: (kind !== "environment" || field.text.includes("=")) && Library.isValidPermission(kind, name, value)

    function add() {
        if (good) {
            Library.setPermission(appId, kind, name, value);
            field.clear();
        }
    }

    QQC2.TextField {
        id: field
        anchors { left: parent.left; right: button.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        placeholderText: adder.kind === "environment" ? i18nc("@info:placeholder a variable and its value", "NAME=value")
            : adder.kind === "persistent" ? i18nc("@info:placeholder a folder", ".folder")
            : i18nc("@info:placeholder the name of a D-Bus service", "org.example.Service")
        onAccepted: adder.add()
    }
    QQC2.Button {
        id: button
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        enabled: adder.good
        text: i18nc("@action:button", "Add")
        onClicked: adder.add()
    }
}
