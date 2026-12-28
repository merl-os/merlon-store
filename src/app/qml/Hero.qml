pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.appstore.core

/** What Flathub recommends today and this week, one after the other. */
Item {
    id: hero

    signal opened(string where)
    property int current: 0
    readonly property int count: apps.count

    implicitHeight: 304

    AppList {
        id: apps
        catalog: Catalog
        curated: Curated
        ids: Curated.featured.length > 0 ? Curated.featured : Curated.popular.slice(0, 5)
        limit: 6
        onCounted: hero.current = 0
    }
    Timer {
        interval: 8000
        repeat: true
        running: hero.visible && hero.count > 1 && !hover.hovered && hero.Window.active
        onTriggered: hero.current = (hero.current + 1) % hero.count
    }
    HoverHandler {
        id: hover
    }

    Repeater {
        model: apps
        Card {
            id: slide

            required property var app
            required property int index
            readonly property color chosen: app.darkColor.valid ? app.darkColor : app.lightColor.valid ? Qt.darker(app.lightColor, 2.4) : "#20415f"
            // Always dark enough for white letters.
            readonly property color base: Qt.hsla(Math.max(0, chosen.hslHue), Math.min(0.62, chosen.hslSaturation), Math.min(0.24, Math.max(0.15, chosen.hslLightness)), 1)

            anchors.fill: parent
            radius: 8
            opacity: index === hero.current ? 1 : 0
            visible: opacity > 0
            text: app.name
            onClicked: hero.opened("app/" + app.id)
            Behavior on opacity {
                NumberAnimation { duration: 350 }
            }

            background: Rectangle {
                radius: 8
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.lighter(slide.base, 1.15) }
                    GradientStop { position: 1; color: Qt.lighter(slide.base, 2.1) }
                }
                border.width: slide.visualFocus ? 2 : 0
                border.color: Look.ink
            }
            contentItem: Item {
                clip: true
                Column {
                    x: 36
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: -8
                    width: Math.min(420, parent.width * (shot.visible ? 0.42 : 0.8))
                    spacing: 10
                    Label {
                        small: true
                        color: Qt.alpha("white", 0.8)
                        text: slide.app.id === Curated.featured[0] ? i18nc("@info over the name of an application", "App of the day") : i18nc("@info over the name of an application", "Chosen this week")
                    }
                    Row {
                        spacing: 14
                        AppIcon {
                            size: 56
                            source: slide.app.icon
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, 330)
                            color: "white"
                            font.pointSize: Look.font.pointSize * 2
                            font.weight: Font.DemiBold
                            text: slide.app.name
                        }
                    }
                    Label {
                        width: parent.width
                        color: Qt.alpha("white", 0.9)
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        text: slide.app.summary
                    }
                    Rectangle {
                        width: see.implicitWidth + 32
                        height: 34
                        radius: 4
                        color: slide.hovered ? "white" : Qt.alpha("white", 0.92)
                        Label {
                            id: see
                            anchors.centerIn: parent
                            color: "#1b1b1b"
                            text: i18nc("@action:button", "See details")
                        }
                    }
                }
                Rectangle {
                    id: shot
                    x: parent.width * 0.5
                    y: 36
                    width: Math.max(parent.width * 0.5 - 36, 430)
                    height: width * (picture.implicitHeight / Math.max(1, picture.implicitWidth))
                    visible: picture.status === Image.Ready && parent.width > 640
                    radius: 8
                    color: "transparent"
                    Image {
                        id: picture
                        anchors.fill: parent
                        source: slide.app.screenshot
                        asynchronous: true
                        fillMode: Image.PreserveAspectFit
                        mipmap: true
                    }
                }
            }
        }
    }
    Row {
        anchors { left: parent.left; leftMargin: 36; bottom: parent.bottom; bottomMargin: 14 }
        spacing: 6
        z: 2
        Repeater {
            model: hero.count > 1 ? hero.count : 0
            Rectangle {
                id: dot
                required property int index
                width: index === hero.current ? 18 : 8
                height: 8
                radius: 4
                color: Qt.alpha("white", index === hero.current ? 1 : 0.5)
                Behavior on width {
                    NumberAnimation { duration: 150 }
                }
                TapHandler {
                    onTapped: hero.current = dot.index
                }
            }
        }
    }
}
