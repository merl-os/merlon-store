pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** How this program behaves. What is chosen is kept in Options. */
ScrollPage {
    id: page

    readonly property var themes: [
        {value: "light", text: i18nc("@option:radio colours of the application", "Light")},
        {value: "dark", text: i18nc("@option:radio colours of the application", "Dark")},
        {value: "system", text: i18nc("@option:radio colours of the application", "Use system setting")},
    ]

    spacing: 4

    Label {
        bottomPadding: 12
        font.pointSize: Look.font.pointSize * 1.9
        font.weight: Font.DemiBold
        text: i18nc("@title page", "Settings")
    }
    SettingCard {
        width: parent.width
        glyph: "draw-brush"
        title: i18nc("@title:group", "App theme")
        description: i18nc("@info", "Select which app theme to display")
        control: ComboBox {
            implicitWidth: 250
            Accessible.name: i18nc("@title:group", "App theme")
            model: page.themes
            chosen: Options.theme
            onPicked: value => Options.set("theme", value)
        }
    }
    SettingCard {
        width: parent.width
        glyph: "system-users"
        title: i18nc("@title:group", "Install for everyone")
        description: i18nc("@info", "The apps will be there for all the accounts of the computer, and may ask for the administrator password. It needs the source to be added for the whole computer too.")
        control: QQC2.Switch {
            Accessible.name: i18nc("@title:group", "Install for everyone")
            checked: Options.everyone
            onToggled: Options.set("everyone", checked)
        }
    }
    Label {
        topPadding: 18
        bottomPadding: 6
        font.weight: Font.DemiBold
        text: i18nc("@title:group where the applications come from", "Sources")
    }
    Repeater {
        model: Library.remotes
        SettingCard {
            id: source
            required property var modelData
            width: parent?.width ?? 0
            glyph: "globe"
            title: Catalog.remoteTitle(modelData.name)
            description: modelData.name === "flathub" ? i18nc("@info", "The main store of Linux applications")
                : modelData.name === "flatpark" ? i18nc("@info", "Official versions of the developers, packaged by the community. Not related to Flathub") : modelData.url
            control: QQC2.Switch {
                Accessible.name: source.title
                checked: source.modelData.enabled
                onToggled: Library.setRemoteEnabled(source.modelData.name, checked)
            }
        }
    }
    Label {
        width: parent.width
        topPadding: 18
        small: true
        dim: true
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        text: i18nc("@info", "The recommendations come from flathub.org and the ratings from odrs.gnome.org. They are only asked for their lists: what you search or install is not sent to them.")
    }
}
