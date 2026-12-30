import QtQuick
import QtQuick.Controls.Basic

// A field of saturation and brightness over a strip of hues. The field covers brightness from `darkest` to
// `lightest` only, so that it shows just the colours one can get.
Column {
    id: root
    property real darkest: 0
    property real lightest: 1
    property real hue: 0
    property real saturation: 0
    property real brightness: 0
    readonly property real shown: Math.max(darkest, Math.min(lightest, brightness)) // the limits can change after the colour
    property bool marked: true // the colour is in use
    signal picked(color value)

    function load(value) {
        const color = Qt.color(value)
        if (color.hsvHue >= 0) hue = color.hsvHue // grey has none: the strip stays where it was
        saturation = color.hsvSaturation
        brightness = color.hsvValue
    }
    function pick(s, v) {
        saturation = Math.max(0, Math.min(1, s))
        brightness = Math.max(darkest, Math.min(lightest, v))
        picked(Qt.hsva(hue, saturation, brightness, 1))
    }
    spacing: 10

    Rectangle {
        id: field
        readonly property real range: root.lightest - root.darkest
        width: parent.width; height: 110; radius: 10
        activeFocusOnTab: true
        Accessible.role: Accessible.ColorChooser
        Accessible.name: App.t("Saturation and brightness")
        Keys.onLeftPressed: root.pick(root.saturation - 0.02, root.shown)
        Keys.onRightPressed: root.pick(root.saturation + 0.02, root.shown)
        Keys.onUpPressed: root.pick(root.saturation, root.shown + range / 50)
        Keys.onDownPressed: root.pick(root.saturation, root.shown - range / 50)
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.hsva(0, 0, root.lightest, 1) }
            GradientStop { position: 1; color: Qt.hsva(root.hue, 1, root.lightest, 1) }
        }
        Rectangle {
            anchors.fill: parent; radius: parent.radius
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 1 - root.darkest / root.lightest) }
            }
            border.width: field.activeFocus ? 2 : 1
            border.color: field.activeFocus ? Theme.link : Theme.stroke
        }
        Rectangle {
            x: root.saturation * field.width - width / 2
            y: (root.lightest - root.shown) / field.range * field.height - height / 2
            visible: root.marked
            width: 16; height: 16; radius: 8
            color: Qt.hsva(root.hue, root.saturation, root.shown, 1)
            // Seen on the lightest colours as on the darkest.
            border { width: 2; color: "#ffffff" }
            Rectangle { anchors { fill: parent; margins: -1 } radius: 9; color: "transparent"; border.color: "#99000000" }
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true // from the list the popup scrolls in
            cursorShape: Qt.CrossCursor
            function at(mouse) { root.pick(mouse.x / width, root.lightest - mouse.y / height * field.range) }
            onPressed: mouse => { field.forceActiveFocus(Qt.MouseFocusReason); at(mouse) }
            onPositionChanged: mouse => at(mouse)
        }
    }

    Slider {
        id: strip
        width: parent.width; height: 18
        padding: 0
        stepSize: 0.005
        value: root.hue
        Accessible.name: App.t("Hue")
        onMoved: { root.hue = Math.min(value, 0.999); root.picked(Qt.hsva(root.hue, root.saturation, root.shown, 1)) }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle {
            y: 4; width: strip.width; height: 10; radius: 5
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ff0000" }
                GradientStop { position: 0.167; color: "#ffff00" }
                GradientStop { position: 0.333; color: "#00ff00" }
                GradientStop { position: 0.5; color: "#00ffff" }
                GradientStop { position: 0.667; color: "#0000ff" }
                GradientStop { position: 0.833; color: "#ff00ff" }
                GradientStop { position: 1; color: "#ff0000" }
            }
        }
        handle: Rectangle {
            x: strip.visualPosition * (strip.width - width)
            width: 18; height: 18; radius: 9
            color: Qt.hsva(root.hue, 1, 1, 1)
            border { width: 2; color: strip.visualFocus ? Theme.link : "#ffffff" }
        }
    }
}
