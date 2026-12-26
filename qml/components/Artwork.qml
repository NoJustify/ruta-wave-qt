import QtQuick
import QtQuick.Window
import RutaWave.Core

Item {
    id: root
    property string url
    property int radius: 6 // percent of the side; 50 is a circle
    property string placeholder: "note"
    Rectangle {
        anchors.fill: parent
        visible: image.status !== Image.Ready
        radius: Math.min(width, height) * root.radius / 100
        color: Theme.fill
        Icon { anchors.centerIn: parent; name: root.placeholder; size: Math.min(parent.width, parent.height) * 0.4; color: Theme.textSecondary }
    }
    Image {
        id: image
        anchors.fill: parent
        source: width > 0 ? App.art(root.url, root.radius) : ""
        // Rounded to 16 px, so a window resize does not reload every cover.
        sourceSize: Qt.size(step(root.width), step(root.height))
        asynchronous: true
        function step(side) { return Math.ceil(side * Screen.devicePixelRatio / 16) * 16 }
    }
}
