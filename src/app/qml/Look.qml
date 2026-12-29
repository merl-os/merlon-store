pragma Singleton

import QtQuick

/**
 * Colours and measures. Those of the theme are filled in by Main.qml, because Kirigami.Theme only
 * works in items that are in a window.
 */
QtObject {
    property color ink: "black"
    property color accent: "#0067c0"
    property color window: "#f3f3f3"
    property color view: "white"
    property color negative: "#c42b1c"
    property color neutral: "#9d5d00"
    property color positive: "#0f7b0f"
    property font font
    property font smallFont
    readonly property real tableSize: font.pointSize * 0.93

    readonly property bool dark: ink.hslLightness > 0.5
    /** For what is written over the accent. */
    readonly property color accentInk: accent.hslLightness > 0.55 ? "black" : "white"
    readonly property color dimInk: Qt.alpha(ink, dark ? 0.72 : 0.62)
    readonly property color line: Qt.alpha(ink, dark ? 0.09 : 0.09)
    readonly property color hover: Qt.alpha(ink, 0.05)
    readonly property color pressed: Qt.alpha(ink, 0.03)
    /** What is above the page, like a notice. */
    readonly property color raised: dark ? Qt.lighter(view, 1.12) : "#fbfbfb"

    /** Behind the cards. */
    readonly property color page: dark ? Qt.lighter(window, 1.18) : "#f9f9f9"
    readonly property color card: dark ? Qt.alpha("white", 0.055) : "white"
    readonly property color cardHover: dark ? Qt.alpha("white", 0.085) : "#fdfdfd"
    readonly property color star: dark ? "#fcd116" : "#c19c00"

    readonly property int titleBar: 48
    readonly property int radius: 8
}
