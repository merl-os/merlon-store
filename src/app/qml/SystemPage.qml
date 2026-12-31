pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** The RPM packages, which become part of the system. It does not look like the rest on purpose. */
Item {
    id: page

    required property ConfirmDialog confirmDialog
    /** What was being searched among the applications. */
    property string asked
    property alias query: search.text
    readonly property var results: (SystemPackages.revision, query.trim().length > 1 ? SystemPackages.search(query, 80) : [])
    readonly property int changes: SystemPackages.toInstall.length + SystemPackages.toRemove.length

    onAskedChanged: if (asked) search.text = asked
    Component.onCompleted: SystemPackages.load()

    ScrollPage {
        id: scroll
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: bar.top }
        spacing: 22

        Column {
            width: parent.width
            spacing: 4
            Label {
                font.pointSize: Look.font.pointSize * 1.9
                font.weight: Font.DemiBold
                text: i18nc("@title page", "System packages")
            }
            Label {
                width: parent.width
                dim: true
                wrapMode: Text.Wrap
                text: i18nc("@info", "RPM packages from the repositories of the system, for what cannot work as an app. They are updated together with the system.")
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

    // The changes are applied together.
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: visible ? 68 : 0
        visible: page.changes > 0 || SystemPackages.applying || SystemPackages.restartPending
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
            visible: SystemPackages.applying
            running: visible
        }
        Column {
            anchors { left: parent.left; leftMargin: spinner.visible ? 66 : 28; right: buttons.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            Label {
                width: parent.width
                font.weight: Font.DemiBold
                text: SystemPackages.applying ? i18nc("@info:progress", "Preparing the new version of the system…")
                    : page.changes > 0 ? i18ncp("@info", "%1 change chosen", "%1 changes chosen", page.changes)
                    : i18nc("@info:status", "Restart to use the changes")
            }
            Label {
                width: parent.width
                small: true
                dim: true
                text: SystemPackages.applying ? SystemPackages.step
                    : page.changes > 0 ? [...SystemPackages.toInstall.map(name => "+ " + name), ...SystemPackages.toRemove.map(name => "− " + name)].join("   ")
                    : i18nc("@info", "The current version is kept, to go back if something goes wrong")
            }
        }
        Row {
            id: buttons
            anchors { right: parent.right; rightMargin: 24; verticalCenter: parent.verticalCenter }
            spacing: 8
            QQC2.Button {
                visible: SystemPackages.applying
                text: i18nc("@action:button", "Cancel")
                onClicked: SystemPackages.cancel()
            }
            QQC2.Button {
                visible: page.changes > 0 && !SystemPackages.applying
                text: i18nc("@action:button", "Discard")
                onClicked: SystemPackages.forgetAll()
            }
            QQC2.Button {
                visible: page.changes > 0 && !SystemPackages.applying
                highlighted: true
                text: i18nc("@action:button", "Apply")
                onClicked: page.confirmDialog.ask(i18nc("@title:window", "Change the system?"), i18nc("@info", "A new version of the system will be prepared with these changes. It takes a few minutes, you can go on working, and it is used the next time that you restart."), i18nc("@action:button", "Apply"), () => SystemPackages.apply())
            }
            QQC2.Button {
                visible: page.changes === 0 && !SystemPackages.applying && SystemPackages.restartPending
                highlighted: true
                text: i18nc("@action:button", "Restart…")
                onClicked: SystemPackages.restart()
            }
        }
    }
}
