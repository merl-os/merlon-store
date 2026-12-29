pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import org.appstore.core

/** What an application that is installed can reach, to change it. What matters most is in sight, and the rest under "Advanced". */
ScrollPage {
    id: page

    property string appId
    required property ConfirmDialog confirmDialog

    readonly property var card: (Catalog.revision, Catalog.card(appId))
    readonly property string name: card.name ?? (Library.revision, Library.installed.find(app => app.id === appId)?.name) ?? appId
    readonly property var report: (Library.permissionsRevision, Library.permissions(appId))
    readonly property bool known: report.main !== undefined
    readonly property bool everything: known && report.main.some(entry => entry.name === "host" && entry.value !== "off")

    onAppIdChanged: contentY = 0
    spacing: 4

    Item {
        width: parent.width
        height: Math.max(56, heading.height) + 14
        AppIcon {
            id: icon
            size: 56
            source: page.card.icon ?? ""
        }
        Column {
            id: heading
            anchors { left: icon.right; leftMargin: 18; right: reset.visible ? reset.left : parent.right; rightMargin: 16 }
            spacing: 2
            Label {
                width: parent.width
                font.pointSize: Look.font.pointSize * 1.6
                font.weight: Font.DemiBold
                text: i18nc("@title page, %1 is an application", "Permissions of %1", page.name)
            }
            Label {
                width: parent.width
                dim: true
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                text: page.known ? i18nc("@info", "What you change is used the next time that you open it. If something stops working, leave it as it came.")
                    : i18nc("@info", "It is not installed.")
            }
        }
        QQC2.Button {
            id: reset
            anchors { right: parent.right; top: parent.top; topMargin: 6 }
            visible: page.known && page.report.changed > 0
            text: i18nc("@action:button", "Restore all")
            onClicked: page.confirmDialog.ask(i18nc("@title:window %1 is an application", "Restore the permissions of %1?", page.name), i18nc("@info", "They will be those that it came with, also if you had changed them with other programs."), i18nc("@action:button", "Restore"), () => Library.restorePermissions(page.appId))
        }
    }

    // The number of them, and not themselves: what is changed must not close the cards.
    Repeater {
        model: page.report.main?.length ?? 0
        SettingCard {
            id: main
            required property int index
            readonly property var entry: page.report.main?.[index] ?? {}
            width: parent?.width ?? 0
            glyph: entry.glyph ?? ""
            title: entry.title ?? ""
            description: entry.name === "home" && entry.value === "off" && page.everything ? i18nc("@info", "It can reach it anyway, with “All your files”") : entry.detail ?? ""
            control: PermissionControl {
                appId: page.appId
                entry: main.entry
            }
        }
    }
    SettingCard {
        width: parent.width
        visible: page.known
        glyph: "document-open-folder"
        title: i18nc("@title:group permissions", "Other folders")
        description: i18nc("@info", "Without permission, it only reaches the files that you open with it")
        value: page.report.folders?.filter(entry => entry.value !== "off").length || ""
        expandable: true
        Repeater {
            model: page.report.folders?.length ?? 0
            PermissionRow {
                required property int index
                appId: page.appId
                entry: page.report.folders?.[index] ?? {}
            }
        }
        SettingRow {
            QQC2.Button {
                anchors.verticalCenter: parent.verticalCenter
                text: i18nc("@action:button", "Add a folder…")
                onClicked: folders.open()
            }
        }
    }
    Label {
        topPadding: 18
        bottomPadding: 6
        visible: page.known
        font.weight: Font.DemiBold
        text: i18nc("@title:group", "Advanced")
    }
    Repeater {
        model: page.report.groups?.length ?? 0
        SettingCard {
            id: group
            required property int index
            readonly property var info: page.report.groups?.[index] ?? {}
            readonly property string kind: info.kind ?? ""
            readonly property int changed: info.entries?.filter(entry => entry.changed).length ?? 0
            width: parent?.width ?? 0
            glyph: info.glyph ?? ""
            title: info.title ?? ""
            description: info.detail ?? ""
            value: changed > 0 ? i18ncp("@info", "%1 change", "%1 changes", changed) : ""
            expandable: true
            Repeater {
                model: group.info.entries?.length ?? 0
                PermissionRow {
                    required property int index
                    appId: page.appId
                    entry: group.info.entries?.[index] ?? {}
                }
            }
            PermissionAdder {
                visible: ["session", "system", "persistent", "environment"].includes(group.kind)
                appId: page.appId
                kind: group.kind
            }
        }
    }
    Label {
        width: parent.width
        topPadding: 14
        visible: page.known
        small: true
        dim: true
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        text: i18nc("@info", "Many applications ask for the camera, the location or the screen when they need them, and those questions are not here: Plasma keeps the answers.")
    }

    FolderDialog {
        id: folders
        title: i18nc("@title:window", "Choose a folder")
        onAccepted: Library.setPermission(page.appId, "filesystems", Library.folderOf(selectedFolder), "ro")
    }
}
