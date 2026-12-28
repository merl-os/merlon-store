import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.appstore.core

/** As in Windows 11, the search box is part of the title bar. */
Item {
    id: bar

    required property Window target
    property bool maximized: false
    property bool canGoBack: false
    property alias searchText: search.text
    signal backRequested()

    function focusSearch() {
        search.forceActiveFocus();
        search.selectAll();
    }

    implicitHeight: Look.titleBar

    // Whatever is not a button moves the window.
    TapHandler {
        acceptedButtons: Qt.LeftButton
        gesturePolicy: TapHandler.DragThreshold
        onDoubleTapped: bar.maximized ? bar.target.showNormal() : bar.target.showMaximized()
    }
    DragHandler {
        target: null
        onActiveChanged: if (active) bar.target.startSystemMove()
    }
    // The button on the side of the mouse.
    TapHandler {
        acceptedButtons: Qt.BackButton
        onTapped: bar.backRequested()
    }

    IconButton {
        id: back
        x: 18
        anchors.verticalCenter: parent.verticalCenter
        enabled: bar.canGoBack
        icon.name: "go-previous-symbolic"
        text: i18nc("@action:button", "Back")
        onClicked: bar.backRequested()
    }
    Kirigami.Icon {
        id: icon
        x: 72
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        source: Qt.resolvedUrl("appstore.svg")
    }
    Label {
        x: 100
        anchors.verticalCenter: parent.verticalCenter
        width: search.x - x - 12
        small: true
        text: bar.target.title
        dim: !bar.target.active
    }

    SearchBox {
        id: search
        width: Math.max(200, Math.min(460, bar.width - 2 * 200))
        x: Math.round((bar.width - width) / 2)
        anchors.verticalCenter: parent.verticalCenter
    }

    Row {
        anchors.top: parent.top
        anchors.right: parent.right

        CaptionButton {
            shape: CaptionGlyph.Minimize
            activeWindow: bar.target.active
            text: i18nc("@action:button window", "Minimize")
            onClicked: bar.target.showMinimized()
        }
        CaptionButton {
            shape: bar.maximized ? CaptionGlyph.Restore : CaptionGlyph.Maximize
            activeWindow: bar.target.active
            text: bar.maximized ? i18nc("@action:button window", "Restore") : i18nc("@action:button window", "Maximize")
            onClicked: bar.maximized ? bar.target.showNormal() : bar.target.showMaximized()
        }
        CaptionButton {
            shape: CaptionGlyph.Close
            activeWindow: bar.target.active
            cornerRadius: bar.maximized ? 0 : Look.radius - 1
            text: i18nc("@action:button window", "Close")
            onClicked: bar.target.close()
        }
    }
}
