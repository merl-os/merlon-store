import QtQuick
import QtQuick.Layouts
import org.appstore.core

/** The sections of the store, with their names under the icons. */
Item {
    id: rail

    property string page
    signal opened(string page)

    implicitWidth: 80

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4
        anchors.bottomMargin: 8
        spacing: 4

        NavItem {
            Layout.fillWidth: true
            glyph: "go-home"
            text: i18nc("@title page", "Home")
            current: rail.page === "home"
            onClicked: rail.opened("home")
        }
        NavItem {
            Layout.fillWidth: true
            glyph: "view-list-icons"
            text: i18nc("@title page", "Apps")
            current: rail.page === "apps"
            onClicked: rail.opened("apps")
        }
        NavItem {
            Layout.fillWidth: true
            glyph: "input-gamepad"
            text: i18nc("@title page", "Games")
            current: rail.page === "games"
            onClicked: rail.opened("games")
        }
        // It is another kind of thing: that is why it is apart.
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            implicitHeight: 1
            visible: SystemPackages.available
            color: Look.line
        }
        NavItem {
            Layout.fillWidth: true
            visible: SystemPackages.available
            glyph: "computer-symbolic"
            text: i18nc("@title page, packages of the operating system", "System")
            current: rail.page === "system"
            count: SystemPackages.toInstall.length + SystemPackages.toRemove.length
            onClicked: rail.opened("system")
        }
        Item {
            Layout.fillHeight: true
        }
        NavItem {
            Layout.fillWidth: true
            glyph: "download"
            text: i18nc("@title page, what is installed and downloaded", "Library")
            current: rail.page === "library"
            count: Library.active > 0 ? Library.active : Library.updates.length
            busy: Library.active > 0
            onClicked: rail.opened("library")
        }
        NavItem {
            Layout.fillWidth: true
            glyph: "configure"
            text: i18nc("@title page", "Settings")
            current: rail.page === "settings"
            onClicked: rail.opened("settings")
        }
    }
}
