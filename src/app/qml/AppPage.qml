pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** All about an application. */
ScrollPage {
    id: page

    property string appId
    required property ConfirmDialog confirmDialog
    required property RemoveDialog removeDialog
    signal opened(string where)

    /** Chosen by the user, when it is in several. */
    property string remote
    readonly property var remotes: (Catalog.revision, Catalog.remotesOf(appId))
    readonly property var app: (Catalog.revision, Catalog.details(appId, remote))
    readonly property bool known: app.id !== undefined
    readonly property var status: (Library.revision, Library.state(appId))
    readonly property bool installed: status.state === "installed" || status.state === "update"
    /** Sizes and permissions. They take a while to come. */
    property var facts: ({})
    /** What it asks for; if it is installed, what it has now. */
    readonly property var permissions: (Library.permissionsRevision, installed ? Library.permissions(appId) : facts.permissions) ?? {}
    readonly property int level: permissions.level ?? 0
    readonly property color levelColor: level === 2 ? Look.negative : level === 1 ? Look.neutral : Look.positive

    function askFacts() {
        facts = {};
        if (known) {
            Library.askDetails(app.id, app.remote, app.ref);
        }
    }

    onAppIdChanged: {
        contentY = 0;
        remote = Library.remoteOf(appId);
        more.checked = false;
        all.checked = false;
    }
    readonly property string which: known ? app.ref + app.remote : ""
    onWhichChanged: askFacts()
    Component.onCompleted: {
        remote = Library.remoteOf(appId);
        askFacts();
    }
    Connections {
        target: Library
        function onDetailsFound(details) {
            if (details.id === page.appId && details.remote === page.app.remote) {
                page.facts = details;
            }
        }
    }

    Connections {
        target: Connection
        function onAttemptChanged() {
            if (page.facts.error) {
                page.askFacts();
            }
        }
    }

    spacing: 20

    Label {
        width: parent.width
        visible: !page.known
        wrapMode: Text.Wrap
        text: Catalog.ready ? i18nc("@info %1 is the identifier of an application", "“%1” is not in any of the catalogues.", page.appId) : i18nc("@info:progress", "Loading…")
    }

    // Name, button and what matters most.
    Rectangle {
        id: head
        readonly property bool narrow: width < 720
        width: parent.width
        height: (narrow ? texts.y + texts.height + 72 : Math.max(texts.height, 128)) + 56
        visible: page.known
        radius: 8
        readonly property color chosen: Look.dark ? page.app.darkColor ?? "transparent" : page.app.lightColor ?? "transparent"
        color: Look.card
        border.width: 1
        border.color: Look.line
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: 7
            visible: head.chosen.valid && head.chosen.a > 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(head.chosen, 0.42) }
                GradientStop { position: 1; color: Qt.alpha(head.chosen, 0.08) }
            }
        }
        AppIcon {
            id: icon
            x: 28
            y: 28
            size: head.narrow ? 72 : 112
            source: page.app.icon ?? ""
        }
        Column {
            id: texts
            anchors { left: icon.right; leftMargin: 26; right: head.narrow ? parent.right : actions.left; rightMargin: 24 }
            y: 28
            spacing: 6
            Label {
                width: parent.width
                text: page.app.name ?? ""
                font.pointSize: Look.font.pointSize * 2
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 2
            }
            Row {
                spacing: 6
                Label {
                    text: page.app.developer || i18nc("@info", "Unknown developer")
                    color: Look.accent
                }
                Glyph {
                    id: seal
                    anchors.verticalCenter: parent.verticalCenter
                    visible: page.app.verified ?? false
                    name: "security-high"
                    color: Look.accent
                    HoverHandler {
                        id: sealHover
                    }
                    Tip {
                        visible: sealHover.hovered
                        text: i18nc("@info:tooltip", "Verified: published by its developer")
                    }
                }
            }
            Label {
                width: parent.width
                text: page.app.summary ?? ""
                wrapMode: Text.Wrap
                maximumLineCount: 3
            }
            Row {
                topPadding: 4
                spacing: 12
                Stars {
                    anchors.verticalCenter: parent.verticalCenter
                    appId: page.appId
                    compact: false
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    dim: true
                    text: page.app.category ?? ""
                }
                SourceTag {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: page.known
                    remote: page.app.remote ?? ""
                }
                LinkButton {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: access.known
                    color: page.levelColor
                    text: page.level === 2 ? i18nc("@info what an application can reach", "Broad access") : page.level === 1 ? i18nc("@info what an application can reach", "Some access") : i18nc("@info what an application can reach", "Isolated")
                    onClicked: page.contentY = Math.max(0, Math.min(access.y + 12, page.contentHeight - page.height))
                }
            }
        }
        Column {
            id: actions
            anchors { right: parent.right; rightMargin: 28 }
            y: head.narrow ? texts.y + texts.height + 16 : 28
            spacing: 8
            GetButton {
                large: true
                app: page.known ? page.app : ({id: page.appId, name: ""})
            }
            QQC2.Button {
                width: 220
                height: 34
                visible: page.installed && !head.narrow
                text: i18nc("@action:button", "Uninstall")
                onClicked: page.removeDialog.ask(page.appId, page.app.name)
            }
            ComboBox {
                width: 220
                visible: page.remotes.length > 1 && !page.installed && !head.narrow
                Accessible.name: i18nc("@label:listbox", "Source")
                model: page.remotes.map(remote => ({value: remote.name, text: i18nc("@item:inlistbox %1 is Flathub or FlatPark", "From %1", remote.title)}))
                chosen: page.app.remote ?? ""
                onPicked: value => page.remote = value
            }
            Label {
                width: 220
                visible: !head.narrow
                horizontalAlignment: Text.AlignHCenter
                small: true
                dim: true
                text: page.installed && page.facts.installed ? i18nc("@info", "Takes up %1", page.facts.installed)
                    : !page.installed && page.facts.download ? i18nc("@info", "Download of about %1", page.facts.download) : " "
            }
        }
    }

    ListView {
        id: shots
        width: parent.width
        height: Math.min(330, Math.max(200, page.height * 0.42))
        visible: count > 0
        orientation: ListView.Horizontal
        spacing: 12
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: page.app.screenshots ?? []
        delegate: Card {
            id: shot
            required property var modelData
            required property int index
            width: Math.round(Math.max(0.4, Math.min(2.4, modelData.ratio)) * height)
            height: ListView.view?.height ?? 0
            text: modelData.caption || i18nc("@action:button", "See the picture")
            onClicked: viewer.show(index)
            contentItem: Item {
                Picture {
                    anchors.fill: parent
                    anchors.margins: 1
                    source: shot.modelData.thumbnail
                }
            }
        }
        IconButton {
            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
            visible: !shots.atXBeginning
            icon.name: "go-previous-symbolic"
            text: i18nc("@action:button", "Previous")
            onClicked: shots.flick(1800, 0)
        }
        IconButton {
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            visible: !shots.atXEnd
            icon.name: "go-next-symbolic"
            text: i18nc("@action:button", "Next")
            onClicked: shots.flick(-1800, 0)
        }
    }

    Panel {
        title: i18nc("@title:group", "Description")
        visible: page.app.description?.length > 0
        Item {
            width: parent.width
            height: more.checked ? description.implicitHeight : Math.min(description.implicitHeight, 190)
            clip: true
            Text {
                id: description
                width: parent.width
                // Of the catalogue, where everything but its paragraphs has already been taken out.
                textFormat: Text.RichText
                text: page.app.description ?? ""
                color: Look.ink
                font: Look.font
                wrapMode: Text.Wrap
                lineHeight: 1.12
            }
        }
        LinkButton {
            id: more
            checkable: true
            visible: description.implicitHeight > 190
            text: checked ? i18nc("@action:button", "Show less") : i18nc("@action:button", "Show more")
        }
    }
    Panel {
        id: access
        title: i18nc("@title:group", "Permissions")
        detail: !known ? i18nc("@info", "They could not be read. They will be here when there is a connection")
            : page.level === 2 ? i18nc("@info", "It can reach sensitive parts of your computer. Use it only if you trust its developer")
            : page.level === 1 ? i18nc("@info", "It can reach some things outside its sandbox") : i18nc("@info", "It is isolated from the rest of your computer")
        readonly property bool known: (page.permissions.summary ?? []).length > 0
        visible: known || Boolean(page.facts.error)
        Flow {
            width: parent.width
            spacing: 10
            Repeater {
                model: page.permissions.summary ?? []
                Rectangle {
                    id: permission
                    required property var modelData
                    readonly property color tint: modelData.level === 2 ? Look.negative : modelData.level === 1 ? Look.neutral : Look.ink
                    width: (parent.width - 10 * (columns - 1)) / columns
                    readonly property int columns: Math.max(1, Math.floor(parent.width / 300))
                    height: Math.max(70, lines.height + 20)
                    radius: 6
                    color: modelData.level > 0 ? Qt.alpha(tint, 0.08) : Qt.alpha(Look.ink, 0.03)
                    Glyph {
                        x: 16
                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        name: permission.modelData.glyph
                        color: permission.tint
                    }
                    Column {
                        id: lines
                        x: 50
                        width: parent.width - x - 12
                        anchors.verticalCenter: parent.verticalCenter
                        Label {
                            width: parent.width
                            text: permission.modelData.title
                        }
                        Label {
                            width: parent.width
                            small: true
                            dim: true
                            wrapMode: Text.Wrap
                            maximumLineCount: 4
                            text: permission.modelData.detail
                        }
                    }
                }
            }
        }
        // Everything, as Flatpak calls it, for those who want to know.
        Column {
            width: parent.width
            visible: all.checked && access.known
            spacing: 6
            Repeater {
                model: !all.checked || !access.known ? [] : [
                    {title: i18nc("@label permissions", "Folders"), entries: [...page.permissions.main.filter(entry => entry.kind === "filesystems"), ...page.permissions.folders]},
                    ...page.permissions.groups.map(group => ({title: group.title, entries: [
                        ...page.permissions.main.filter(entry => entry.kind === group.kind || entry.kind === "devices" && group.kind === "devices" || group.kind === "connections" && ["shared", "sockets"].includes(entry.kind)),
                        ...group.entries]})),
                ].map(group => ({title: group.title, text: group.entries.filter(entry => !["off", "none"].includes(entry.value))
                    .map(entry => entry.kind === "environment" ? entry.name + "=" + (entry.value ?? "") : entry.value === "on" ? entry.name : entry.name + ":" + entry.value).join(",  ")})).filter(group => group.text)
                Item {
                    id: line
                    required property var modelData
                    width: parent?.width ?? 0
                    height: Math.max(kind.height, names.height)
                    Label {
                        id: kind
                        width: 210
                        small: true
                        dim: true
                        text: line.modelData.title
                    }
                    Label {
                        id: names
                        x: 222
                        width: parent.width - x
                        small: true
                        wrapMode: Text.Wrap
                        elide: Text.ElideNone
                        text: line.modelData.text
                    }
                }
            }
        }
        Row {
            visible: access.known
            spacing: 22
            QQC2.Button {
                visible: page.installed
                text: i18nc("@action:button", "Change permissions")
                onClicked: page.opened("permissions/" + page.appId)
            }
            LinkButton {
                id: all
                anchors.verticalCenter: parent.verticalCenter
                checkable: true
                text: checked ? i18nc("@action:button", "Hide the details") : i18nc("@action:button", "Show all the details")
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                visible: !page.installed || page.permissions.changed > 0
                small: true
                dim: true
                text: page.installed ? i18ncp("@info", "You have changed %1", "You have changed %1", page.permissions.changed ?? 0) : i18nc("@info", "You can change them when it is installed")
            }
        }
    }
    Panel {
        title: i18nc("@title:group", "What's new")
        detail: page.app.releases?.length > 0 ? [page.app.releases[0].version, page.app.releases[0].date].filter(text => text).join("  ·  ") : ""
        visible: page.app.releases?.length > 0 && page.app.releases[0].notes.length > 0
        Text {
            width: parent.width
            textFormat: Text.RichText
            text: page.app.releases?.[0]?.notes ?? ""
            color: Look.ink
            font: Look.font
            wrapMode: Text.Wrap
        }
    }
    Panel {
        title: i18nc("@title:group", "Additional information")
        visible: page.known
        Flow {
            width: parent.width
            spacing: 24
            Repeater {
                model: [
                    {title: i18nc("@label", "Developer"), text: page.app.developer},
                    {title: i18nc("@label", "Version"), text: page.app.releases?.[0]?.version},
                    {title: i18nc("@label", "Updated"), text: page.app.releases?.[0]?.date},
                    {title: i18nc("@label", "Size on disk"), text: page.facts.installed},
                    {title: i18nc("@label", "License"), text: page.app.license?.startsWith("LicenseRef-proprietary") ? i18nc("@info licence", "Proprietary") : page.app.license},
                    {title: i18nc("@label where it comes from", "Source"), text: page.known ? Catalog.remoteTitle(page.app.remote) : ""},
                    {title: i18nc("@label", "Identifier"), text: page.app.id},
                ].filter(entry => entry.text)
                Column {
                    id: fact
                    required property var modelData
                    width: 210
                    Label {
                        width: parent.width
                        font.weight: Font.DemiBold
                        text: fact.modelData.title
                    }
                    Label {
                        width: parent.width
                        dim: true
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        text: fact.modelData.text
                    }
                }
            }
        }
        Row {
            spacing: 22
            Repeater {
                model: [
                    {id: "homepage", title: i18nc("@action:button link", "Website")},
                    {id: "help", title: i18nc("@action:button link", "Help")},
                    {id: "bugtracker", title: i18nc("@action:button link", "Report a problem")},
                    {id: "donation", title: i18nc("@action:button link", "Donate")},
                    {id: "vcs-browser", title: i18nc("@action:button link", "Source code")},
                ].filter(link => page.app.urls?.[link.id])
                LinkButton {
                    required property var modelData
                    text: modelData.title
                    onClicked: Qt.openUrlExternally(page.app.urls[modelData.id])
                }
            }
        }
    }

    PictureViewer {
        id: viewer
        pictures: page.app.screenshots ?? []
    }
}
