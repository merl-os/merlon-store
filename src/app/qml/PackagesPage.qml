pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** The RPM packages, which become part of the system, and their updates. It does not look like the rest on purpose. */
Item {
    id: page

    required property ConfirmDialog confirmDialog
    /** What was being searched among the applications. */
    property string asked
    property alias query: search.text
    readonly property var results: (SystemPackages.revision, query.trim().length > 1 ? SystemPackages.search(query, 80) : [])
    readonly property int changes: SystemPackages.toInstall.length + SystemPackages.toRemove.length
    readonly property bool hasUpdate: Boolean(SystemPackages.update.available)

    onAskedChanged: if (asked) search.text = asked
    onVisibleChanged: if (visible) SystemPackages.refresh()
    Component.onCompleted: SystemPackages.load()

    ScrollPage {
        id: scroll
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
        spacing: 22

        Item {
            width: parent.width
            height: Math.max(heading.height, headerActions.height)
            Column {
                id: heading
                anchors { left: parent.left; right: headerActions.left; rightMargin: 16 }
                spacing: 4
                Label {
                    width: parent.width
                    font.pointSize: Look.font.pointSize * 1.9
                    font.weight: Font.DemiBold
                    text: i18nc("@title page", "Packages")
                }
                Label {
                    width: parent.width
                    dim: true
                    wrapMode: Text.Wrap
                    text: i18nc("@info", "RPM packages from the repositories of the system, for what cannot work as an app. They are updated together with the system.")
                }
            }
            Row {
                id: headerActions
                anchors { right: parent.right; top: parent.top; topMargin: 6 }
                spacing: 12
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    dim: true
                    text: SystemPackages.checkingUpdates ? i18nc("@info:progress", "Looking for updates…")
                        : SystemPackages.lastUpdateCheck ? i18nc("@info %1 is a time", "Checked: %1", SystemPackages.lastUpdateCheck) : ""
                }
                QQC2.Button {
                    enabled: !SystemPackages.busy
                    text: i18nc("@action:button", "Get updates")
                    onClicked: SystemPackages.checkUpdates()
                }
            }
        }

        // Available update, check error, or up-to-date confirmation after checking.
        Column {
            width: parent.width
            visible: page.hasUpdate
                || (Boolean(SystemPackages.updateError) && !SystemPackages.checkingUpdates)
                || (Boolean(SystemPackages.lastUpdateCheck) && !SystemPackages.checkingUpdates && !SystemPackages.upgrading && !SystemPackages.externalBusy && !SystemPackages.restartPending)
            spacing: 8

            Label {
                width: parent.width
                visible: !page.hasUpdate && Boolean(SystemPackages.updateError) && !SystemPackages.checkingUpdates
                dim: true
                wrapMode: Text.Wrap
                text: i18nc("@info %1 is what went wrong", "The updates could not be checked: %1", SystemPackages.updateError)
            }
            Label {
                width: parent.width
                visible: !page.hasUpdate && !SystemPackages.updateError && Boolean(SystemPackages.lastUpdateCheck) && !SystemPackages.checkingUpdates && !SystemPackages.upgrading && !SystemPackages.externalBusy && !SystemPackages.restartPending
                dim: true
                wrapMode: Text.Wrap
                text: i18nc("@info:status", "The system and its packages are up to date.")
            }
            Rectangle {
                id: updateCard
                width: parent.width
                height: updateHead.height + (updateChanges.visible ? updateChanges.height : 0)
                visible: page.hasUpdate
                radius: 4
                color: Look.card
                border.width: 1
                border.color: SystemPackages.upgrading ? Look.accent : Look.line
                clip: true
                onVisibleChanged: if (!visible) showChanges.checked = false

                Item {
                    id: updateHead
                    width: parent.width
                    height: Math.max(64, updateTexts.height + 20)
                    Glyph {
                        x: 20
                        anchors.verticalCenter: parent.verticalCenter
                        width: 22
                        height: 22
                        name: SystemPackages.update.newBase ? "computer-symbolic" : "package-x-generic-symbolic"
                        color: Look.accent
                    }
                    Column {
                        id: updateTexts
                        anchors { left: parent.left; leftMargin: 58; right: updateActions.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                        spacing: 2
                        Label {
                            width: parent.width
                            font.weight: Font.DemiBold
                            text: SystemPackages.update.title ?? ""
                        }
                        Label {
                            width: parent.width
                            visible: text.length > 0
                            small: true
                            dim: true
                            text: SystemPackages.update.detail ?? ""
                        }
                    }
                    Row {
                        id: updateActions
                        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                        spacing: 12
                        LinkButton {
                            id: showChanges
                            anchors.verticalCenter: parent.verticalCenter
                            checkable: true
                            visible: (SystemPackages.update.changes ?? []).length > 0
                            text: checked ? i18nc("@action:button", "Hide the details") : i18nc("@action:button", "See details")
                        }
                        QQC2.Button {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !SystemPackages.upgrading
                            enabled: !SystemPackages.busy
                            highlighted: true
                            text: i18nc("@action:button", "Update")
                            onClicked: SystemPackages.upgrade()
                        }
                    }
                }
                Column {
                    id: updateChanges
                    anchors { left: parent.left; right: parent.right; top: updateHead.bottom }
                    visible: showChanges.checked && (SystemPackages.update.changes ?? []).length > 0
                    Rectangle {
                        width: parent.width
                        height: 1
                        color: Look.line
                    }
                    Column {
                        width: parent.width
                        topPadding: 10
                        bottomPadding: 12
                        leftPadding: 58
                        rightPadding: 18
                        spacing: 3
                        Repeater {
                            model: SystemPackages.update.changes ?? []
                            Label {
                                required property string modelData
                                width: parent.width - 76
                                small: true
                                dim: true
                                text: modelData
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: warning.height + 28
            radius: 6
            color: Qt.alpha(Look.neutral, Look.dark ? 0.16 : 0.09)
            border.width: 1
            border.color: Qt.alpha(Look.neutral, 0.3)
            Glyph {
                x: 18
                y: 16
                width: 18
                height: 18
                name: "dialog-warning"
                color: Look.neutral
            }
            Label {
                id: warning
                x: 50
                y: 14
                width: parent.width - x - 18
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                text: i18nc("@info", "These packages become part of the operating system: they are not isolated, they are used after restarting, and each one makes system updates slower. If what you are looking for is an app, install it from Apps.")
            }
        }
        SearchBox {
            id: search
            width: Math.min(560, parent.width)
            placeholderText: i18nc("@info:placeholder", "Search packages by name or by what they do")
            enabled: SystemPackages.state === SystemPackages.Ready
        }
        Row {
            visible: SystemPackages.state === SystemPackages.Loading
            spacing: 12
            QQC2.BusyIndicator {
                implicitWidth: 24
                implicitHeight: 24
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: i18nc("@info:progress", "Reading the repositories…")
            }
        }
        Column {
            visible: SystemPackages.state === SystemPackages.Failed
            width: parent.width
            spacing: 10
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                text: i18nc("@info %1 is what went wrong", "The repositories could not be read. %1", SystemPackages.error)
            }
            QQC2.Button {
                text: i18nc("@action:button", "Try again")
                onClicked: SystemPackages.load()
            }
        }

        // What was found.
        Column {
            width: parent.width
            visible: page.query.trim().length > 1 && SystemPackages.state === SystemPackages.Ready
            spacing: 4
            Label {
                bottomPadding: 4
                dim: true
                text: page.results.length === 80 ? i18nc("@info", "The best 80 results") : i18ncp("@info", "%1 result", "%1 results", page.results.length)
            }
            Repeater {
                model: page.query.trim().length > 1 ? page.results : []
                PackageEntry {
                    required property string modelData
                    name: modelData
                }
            }
        }
        // And without searching.
        Column {
            width: parent.width
            visible: page.query.trim().length < 2
            spacing: 4
            SectionTitle {
                more: false
                text: i18nc("@title:group", "Added by you")
            }
            Label {
                visible: SystemPackages.added.length === 0
                dim: true
                text: i18nc("@info", "Nothing: the system is as it came.")
            }
            Repeater {
                model: SystemPackages.added
                PackageEntry {
                    required property var modelData
                    name: modelData.name
                }
            }
        }
        Repeater {
            model: page.query.trim().length < 2 && SystemPackages.state === SystemPackages.Ready ? SystemPackages.suggestions() : []
            Column {
                id: group
                required property var modelData
                width: parent?.width ?? 0
                spacing: 4
                SectionTitle {
                    more: false
                    text: group.modelData.title
                    detail: group.modelData.description
                }
                Repeater {
                    model: group.modelData.packages
                    PackageEntry {
                        required property string modelData
                        name: modelData
                    }
                }
            }
        }
    }

    // The changes and system updates are applied one transaction at a time.
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: visible ? 68 : 0
        visible: page.changes > 0 || SystemPackages.working || SystemPackages.externalBusy || SystemPackages.restartPending
        color: Look.raised
        Rectangle {
            width: parent.width
            height: 1
            color: Look.line
        }
        QQC2.BusyIndicator {
            id: spinner
            x: 24
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 28
            visible: SystemPackages.working || SystemPackages.externalBusy
            running: visible
        }
        Column {
            anchors { left: parent.left; leftMargin: spinner.visible ? 66 : 28; right: buttons.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            Label {
                width: parent.width
                font.weight: Font.DemiBold
                text: SystemPackages.upgrading ? i18nc("@info:progress", "Updating the system and its packages…")
                    : SystemPackages.applying ? i18nc("@info:progress", "Preparing the new version of the system…")
                    : SystemPackages.externalBusy ? i18nc("@info:progress", "The system is finishing another change…")
                    : page.changes > 0 ? i18ncp("@info", "%1 change chosen", "%1 changes chosen", page.changes)
                    : i18nc("@info:status", "Restart to use the changes")
            }
            Label {
                width: parent.width
                small: true
                dim: true
                text: SystemPackages.working ? SystemPackages.step
                    : SystemPackages.externalBusy ? i18nc("@info", "You can make changes here once it ends.")
                    : page.changes > 0 ? [...SystemPackages.toInstall.map(name => "+ " + name), ...SystemPackages.toRemove.map(name => "− " + name)].join("   ")
                    : i18nc("@info", "The current version is kept, to go back if something goes wrong")
            }
        }
        Row {
            id: buttons
            anchors { right: parent.right; rightMargin: 24; verticalCenter: parent.verticalCenter }
            spacing: 8
            QQC2.Button {
                visible: SystemPackages.working
                text: i18nc("@action:button", "Cancel")
                onClicked: SystemPackages.cancel()
            }
            QQC2.Button {
                visible: page.changes > 0 && !SystemPackages.working && !SystemPackages.externalBusy
                text: i18nc("@action:button", "Discard")
                onClicked: SystemPackages.forgetAll()
            }
            QQC2.Button {
                visible: page.changes > 0 && !SystemPackages.working && !SystemPackages.externalBusy
                enabled: !SystemPackages.busy
                highlighted: true
                text: i18nc("@action:button", "Apply")
                onClicked: page.confirmDialog.ask(i18nc("@title:window", "Change the system?"), i18nc("@info", "A new version of the system will be prepared with these changes. It takes a few minutes, you can go on working, and it is used the next time that you restart."), i18nc("@action:button", "Apply"), () => SystemPackages.apply())
            }
            QQC2.Button {
                visible: page.changes === 0 && !SystemPackages.working && !SystemPackages.externalBusy && SystemPackages.restartPending
                highlighted: true
                text: i18nc("@action:button", "Restart…")
                onClicked: SystemPackages.restart()
            }
        }
    }
}
