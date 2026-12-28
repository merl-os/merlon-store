import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.appstore.core

Dialog {
    id: dialog

    property string appId
    property string name

    function ask(id: string, name: string) {
        appId = id;
        dialog.name = name;
        data.checked = false;
        open();
    }

    title: i18nc("@title:window %1 is an application", "Uninstall %1?", name)
    acceptText: i18nc("@action:button", "Uninstall")
    onAccepted: Library.remove(appId, data.checked)

    Label {
        Layout.fillWidth: true
        text: i18nc("@info", "Your documents stay where they are.")
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }
    QQC2.CheckBox {
        id: data
        Layout.fillWidth: true
        text: i18nc("@option:check", "Also delete its settings and data")
    }
}
