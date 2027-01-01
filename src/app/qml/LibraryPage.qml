pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** What is installed, what has a new version and what is being downloaded. */
ScrollPage {
    id: page

    required property RemoveDialog removeDialog
    signal opened(string where)
    property string filter
    property string order: "name"

    readonly property bool updating: Library.jobs.some(job => job.kind === "update" && (job.state === "queued" || job.state === "working"))
    readonly property var shown: {
        const text = filter.toLowerCase();
        const apps = Library.installed.filter(app => app.name.toLowerCase().includes(text) || app.id.toLowerCase().includes(text));
        return order === "size" ? apps.sort((a, b) => b.size - a.size) : order === "date" ? apps.sort((a, b) => b.time - a.time) : apps;
    }

    spacing: 22

    Item {
        width: parent.width
        height: 40
        Label {
            font.pointSize: Look.font.pointSize * 1.9
            font.weight: Font.DemiBold
            text: i18nc("@title page, what is installed and downloaded", "Library")
        }
        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 12
            Label {
                anchors.verticalCenter: parent.verticalCenter
                small: true
                dim: true
                text: Library.checking ? i18nc("@info:progress", "Looking for updates…") : Library.lastCheck ? i18nc("@info %1 is a time", "Checked: %1", Library.lastCheck) : ""
            }
            QQC2.Button {
                enabled: !Library.checking
                text: i18nc("@action:button", "Get updates")
                onClicked: Library.check()
            }
        }
    }

    Column {
        width: parent.width
        visible: Library.jobs.length > 0
        spacing: 4
        Item {
            width: parent.width
            height: 34
            SectionTitle {
                more: false
                text: i18nc("@title:group", "Downloads")
            }
            LinkButton {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: Library.jobs.length > Library.active
                text: i18nc("@action:button", "Clear the finished ones")
                onClicked: Library.clearFinished()
            }
        }
        Repeater {
            model: Library.jobs
            LibraryEntry {
                id: job
                required property var modelData
                readonly property bool going: modelData.state === "queued" || modelData.state === "working"
                app: modelData
                detail: switch (modelData.state) {
                    case "queued": return i18nc("@info:progress", "Waiting…");
                    case "working": return modelData.kind === "remove" ? i18nc("@info:progress", "Uninstalling…")
                        : modelData.progress < 0 ? i18nc("@info:progress", "Preparing…")
                        : modelData.sizeText ? i18nc("@info:progress %1 is a percentage and %2 a size", "%1% of %2", Math.floor(modelData.progress * 100), modelData.sizeText) : "";
                    case "done": return modelData.kind === "remove" ? i18nc("@info:status", "Uninstalled") : modelData.kind === "install" ? i18nc("@info:status", "Installed") : i18nc("@info:status", "Updated");
                    case "cancelled": return i18nc("@info:status", "Cancelled");
                    default: return modelData.error;
                }
                bad: modelData.state === "failed"
                progress: modelData.state === "working" ? Math.max(0.01, modelData.progress) : -1
                onClicked: if (modelData.id) page.opened("app/" + modelData.id)
                QQC2.Button {
                    visible: job.going
                    text: i18nc("@action:button", "Cancel")
                    onClicked: Library.cancel(job.modelData.number)
                }
            }
        }
    }

    Column {
        width: parent.width
        visible: Library.updates.length > 0 || Boolean(Library.checkError) || !page.updating
        spacing: 4
        Item {
            width: parent.width
            height: 36
            SectionTitle {
                more: false
                text: Library.updates.length > 0 ? i18ncp("@title:group", "%1 update available", "%1 updates available", Library.updates.length) : i18nc("@title:group", "Updates")
            }
            QQC2.Button {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                visible: Library.updates.length > 0
                highlighted: true
                text: i18nc("@action:button", "Update all")
                onClicked: Library.updateAll()
            }
        }
        Label {
            width: parent.width
            visible: Library.updates.length === 0
            dim: true
            wrapMode: Text.Wrap
            text: Library.checkError ? i18nc("@info %1 is what went wrong", "The updates could not be checked: %1", Library.checkError) : i18nc("@info:status", "Your apps are up to date.")
        }
        Repeater {
            model: Library.updates
            LibraryEntry {
                id: update
                required property var modelData
                app: modelData
                detail: modelData.id ? [modelData.version, modelData.sizeText].filter(text => text).join("  ·  ")
                    : i18nc("@info %1 is a size", "Used by several apps  ·  %1", modelData.sizeText)
                onClicked: if (modelData.id) page.opened("app/" + modelData.id)
                QQC2.Button {
                    text: i18nc("@action:button", "Update")
                    onClicked: Library.update(update.modelData.id)
                }
            }
        }
    }

    Column {
        width: parent.width
        spacing: 4
        Item {
            width: parent.width
            height: 40
            SectionTitle {
                more: false
                text: i18nc("@title:group %1 is a number", "Installed (%1)", Library.installed.length)
            }
            Row {
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 10
                SearchBox {
                    width: 210
                    placeholderText: i18nc("@info:placeholder", "Search in your library")
                    onTextChanged: page.filter = text
                }
                ComboBox {
                    implicitWidth: 150
                    Accessible.name: i18nc("@label:listbox", "Order")
                    model: [
                        {value: "name", text: i18nc("@item:inlistbox order", "Name")},
                        {value: "date", text: i18nc("@item:inlistbox order", "Date")},
                        {value: "size", text: i18nc("@item:inlistbox order", "Size")},
                    ]
                    chosen: page.order
                    onPicked: value => page.order = value
                }
            }
        }
        Label {
            width: parent.width
            visible: Library.installed.length === 0
            dim: true
            text: i18nc("@info", "The apps that you install will be here.")
        }
        Repeater {
            model: page.shown
            LibraryEntry {
                id: app
                required property var modelData
                app: modelData
                detail: [modelData.version, modelData.sizeText, Catalog.remoteTitle(modelData.remote), modelData.user ? "" : i18nc("@info", "For everyone")].filter(text => text).join("  ·  ")
                onClicked: page.opened("app/" + modelData.id)
                QQC2.Button {
                    text: i18nc("@action:button", "Open")
                    onClicked: Library.open(app.modelData.id)
                }
                IconButton {
                    icon.name: "configure"
                    text: i18nc("@action:button", "Permissions")
                    onClicked: page.opened("permissions/" + app.modelData.id)
                }
                IconButton {
                    icon.name: "edit-delete"
                    text: i18nc("@action:button", "Uninstall")
                    onClicked: page.removeDialog.ask(app.modelData.id, app.modelData.name)
                }
            }
        }
    }
}
