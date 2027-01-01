import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.appstore.core

// The style only gives the main button of a page its colour if it knows that it is inside a window.
QQC2.ApplicationWindow {
    id: window

    /** Where one is, such as "home", "apps/office", "app/org.kde.kate" or "search/draw". */
    property string page: "home"
    property var history: []
    readonly property string section: page.split("/")[0]
    /** What comes after the first slash. */
    readonly property string part: page.includes("/") ? page.slice(page.indexOf("/") + 1) : ""
    readonly property bool maximized: visibility === Window.Maximized || visibility === Window.FullScreen
    /** It goes on with what it has started, and then quits. */
    readonly property bool busy: Library.active > 0 || SystemPackages.working
    property bool leaving: false

    function open(where: string) {
        if (where === "system" || where.startsWith("system/")) {
            where = "packages" + where.slice(6);
        }
        const sections = ["home", "apps", "games", "packages", "library", "settings", "app", "permissions", "search", "list"];
        const section = where.split("/")[0];
        if (!sections.includes(section) || where === page || (section === "packages" && !SystemPackages.available)) {
            return;
        }
        // Each letter that is typed is not a place to go back to.
        if (!(section === "search" && window.section === "search")) {
            history = [...history, page].slice(-50);
        }
        page = where;
    }
    function back() {
        if (history.length > 0) {
            const last = history[history.length - 1];
            history = history.slice(0, -1);
            if (window.section === "search") {
                title.searchText = "";
            }
            page = last;
            if (window.section === "search") {
                title.searchText = window.part;
            }
        }
    }
    function bring() {
        leaving = false;
        if (visibility === Window.Hidden || visibility === Window.Minimized) {
            showNormal();
        }
        raise();
        requestActivate();
    }

    width: Settings.value("Width", 1180)
    height: Settings.value("Height", 780)
    minimumWidth: 620
    minimumHeight: 460
    visible: true
    title: i18nc("@title:window", "Store")
    color: "transparent"
    background: null
    // Its title bar has a search box, which no decoration can have.
    flags: Qt.Window | Qt.FramelessWindowHint

    onClosing: event => {
        if (!maximized) {
            Settings.setValue("Width", width);
            Settings.setValue("Height", height);
        }
        if (busy) {
            event.accepted = false;
            leaving = true;
            hide();
        } else {
            Qt.quit();
        }
    }
    onBusyChanged: {
        if (leaving && !busy) {
            Qt.quit();
        }
    }

    // What is chosen in "Settings".
    Binding { target: Appearance; property: "theme"; value: Options.theme }
    Binding { target: Library; property: "everyone"; value: Options.everyone }

    WindowFrame {
        window: window
        shadow: !window.maximized
    }

    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: title.focusSearch()
    }
    Shortcut {
        sequences: [StandardKey.Back, "Alt+Left"]
        onActivated: window.back()
    }

    Rectangle {
        id: back

        // Of the theme; the rest of the files take them from Look. The accent is that of the focus
        // because that of the selection fades when the window is not the active one.
        Kirigami.Theme.inherit: false
        Kirigami.Theme.colorSet: Kirigami.Theme.Window

        anchors.fill: parent
        radius: window.maximized ? 0 : Look.radius
        color: Look.window

        Binding { target: Look; property: "ink"; value: back.Kirigami.Theme.textColor }
        Binding { target: Look; property: "accent"; value: Appearance.accent.valid ? Appearance.accent : back.Kirigami.Theme.focusColor }
        Binding { target: Look; property: "window"; value: back.Kirigami.Theme.backgroundColor }
        Binding { target: Look; property: "negative"; value: back.Kirigami.Theme.negativeTextColor }
        Binding { target: Look; property: "neutral"; value: back.Kirigami.Theme.neutralTextColor }
        Binding { target: Look; property: "positive"; value: back.Kirigami.Theme.positiveTextColor }
        Binding { target: Look; property: "font"; value: back.Kirigami.Theme.defaultFont }
        Binding { target: Look; property: "smallFont"; value: back.Kirigami.Theme.smallFont }
        Binding { target: Look; property: "view"; value: card.Kirigami.Theme.backgroundColor }

        TitleBar {
            id: title
            width: parent.width
            target: window
            maximized: window.maximized
            canGoBack: window.history.length > 0
            onBackRequested: window.back()
            onSearchTextChanged: {
                if (searchText.trim().length > 1) {
                    window.open("search/" + searchText.trim());
                } else if (searchText.length === 0 && window.section === "search") {
                    window.back();
                }
            }
        }
        NavRail {
            id: rail
            anchors { left: parent.left; top: title.bottom; bottom: parent.bottom }
            page: ["app", "permissions", "search", "list"].includes(window.section) ? "" : window.section
            onOpened: page => {
                title.searchText = "";
                window.open(page);
            }
        }
        Rectangle {
            id: card

            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: Kirigami.Theme.View

            anchors { left: rail.right; top: title.bottom; right: parent.right; bottom: parent.bottom }
            topLeftRadius: 8
            bottomRightRadius: back.radius
            color: Look.page
            border.width: 1
            border.color: Look.line
            clip: true

            ConnectionBar {
                id: connection
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 1 }
                topLeftRadius: 7
            }
            Item {
                anchors { left: parent.left; right: parent.right; top: connection.bottom; bottom: parent.bottom; margins: 1 }

                Page {
                    anchors.fill: parent
                    open: window.section === "home"
                    sourceComponent: HomePage {
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "apps"
                    sourceComponent: BrowsePage {
                        games: false
                        category: window.section === "apps" ? window.part : category
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "games"
                    sourceComponent: BrowsePage {
                        games: true
                        category: window.section === "games" ? window.part : category
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "list"
                    sourceComponent: ListPage {
                        list: window.section === "list" ? window.part : list
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "search"
                    sourceComponent: SearchPage {
                        query: window.section === "search" ? window.part : query
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "app"
                    sourceComponent: AppPage {
                        appId: window.section === "app" ? window.part : appId
                        confirmDialog: confirm
                        removeDialog: removal
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "library"
                    sourceComponent: LibraryPage {
                        removeDialog: removal
                        onOpened: where => window.open(where)
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "packages"
                    sourceComponent: PackagesPage {
                        asked: window.section === "packages" ? window.part : asked
                        confirmDialog: confirm
                    }
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "settings"
                    sourceComponent: SettingsPage {}
                }
                Page {
                    anchors.fill: parent
                    open: window.section === "permissions"
                    sourceComponent: PermissionsPage {
                        appId: window.section === "permissions" ? window.part : appId
                        confirmDialog: confirm
                    }
                }
            }
        }

        // Around everything, like the line that the decoration draws.
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            visible: !window.maximized
            color: "transparent"
            border.width: 1
            border.color: Look.dark ? Qt.alpha("white", window.active ? 0.20 : 0.13) : Qt.alpha("black", window.active ? 0.20 : 0.13)
        }
        ResizeHandles {
            anchors.fill: parent
            target: window
            enabled: !window.maximized
        }
    }

    ConfirmDialog {
        id: confirm
    }
    RemoveDialog {
        id: removal
    }
    Notice {
        id: notice
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 24 }
    }
    Connections {
        target: Library
        function onFailed(message) {
            notice.show(message);
        }
    }
}
