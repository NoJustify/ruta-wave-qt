import QtQuick
import QtQuick.Controls.Basic

// The veil over the user's picture: from black through none to white.
Column {
    id: root
    readonly property int usual: -72 // the default in settings.h
    spacing: 6
    Slider {
        id: slider
        width: parent.width; height: 34
        padding: 0
        from: -100; to: 100; stepSize: 1
        value: Settings.themeShade
        Accessible.name: App.t("Dimming")
        // The usual value and none at all are easy to find again.
        onMoved: { const at = [root.usual, 0].find(v => Math.abs(value - v) < 3); Settings.themeShade = pressed && at !== undefined ? at : value }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Item {
            Image { id: under; anchors.fill: parent; source: App.themeImage; sourceSize.width: 640; fillMode: Image.PreserveAspectCrop; asynchronous: true }
            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#000000" }
                    GradientStop { position: 0.4999; color: "#00000000" }
                    GradientStop { position: 0.5; color: "#00ffffff" }
                    GradientStop { position: 1; color: "#ffffff" }
                }
                border.color: slider.visualFocus ? Theme.link : Theme.stroke
            }
        }
        handle: Rectangle {
            x: slider.visualPosition * (slider.width - width)
            y: -2; width: 10; height: 38; radius: 5
            color: "#ffffff"
            border { width: 1; color: "#99000000" }
        }
    }
    Item {
        width: parent.width; height: 16
        Caption { text: App.t("Darker"); font.pixelSize: 12; color: Theme.textSecondary }
        Caption { anchors.horizontalCenter: parent.horizontalCenter; text: Math.abs(Settings.themeShade) + "%"; font.pixelSize: 12; color: Theme.textSecondary }
        Caption { anchors.right: parent.right; text: App.t("Lighter"); font.pixelSize: 12; color: Theme.textSecondary }
    }
}
