import QtQuick
import org.appstore.core

/** What people think of an application. */
Row {
    id: stars

    required property string appId
    property bool compact: true
    readonly property var rating: (Curated.popular, Curated.rating(appId))

    spacing: 3
    visible: rating.votes > 0
    Accessible.role: Accessible.StaticText
    Accessible.name: i18nc("@info:tooltip %1 is a number from 1 to 5", "%1 out of 5 stars", rating.stars.toFixed(1))

    Label {
        anchors.verticalCenter: parent.verticalCenter
        small: true
        dim: true
        text: stars.rating.stars.toLocaleString(Qt.locale(), "f", 1)
    }
    Glyph {
        anchors.verticalCenter: parent.verticalCenter
        width: 12
        height: 12
        name: "rating"
        color: Look.star
    }
    Label {
        anchors.verticalCenter: parent.verticalCenter
        visible: !stars.compact
        small: true
        dim: true
        text: i18nc("@info %1 is how many people have voted", "(%1)", stars.rating.votes.toLocaleString(Qt.locale(), "f", 0))
    }
}
