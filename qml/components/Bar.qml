import QtQuick

// Thin slider for position and volume; reports `moved` on release, or live when `live` is set.
Item {
    id: root
    property real value: 0 // 0…1
    property bool live: false
    property bool handle: false
    readonly property bool dragging: area.pressed
    property real preview: 0
    readonly property real shown: dragging ? preview : value
    signal moved(real value)
    implicitHeight: 16
    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: area.containsMouse || area.pressed ? 5 : 3
        radius: height / 2
        color: Theme.field
        Rectangle { height: parent.height; radius: parent.radius; width: parent.width * Math.max(0, Math.min(1, root.shown)); color: Theme.accent }
    }
    Rectangle {
        visible: root.enabled && (root.handle || area.containsMouse || area.pressed)
        width: 12; height: 12; radius: 6; color: Theme.text
        anchors.verticalCenter: parent.verticalCenter
        x: (parent.width - width) * Math.max(0, Math.min(1, root.shown))
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        function at(mouse) { root.preview = Math.max(0, Math.min(1, mouse.x / width)); if (root.live) root.moved(root.preview) }
        onPressed: mouse => at(mouse)
        onPositionChanged: mouse => { if (pressed) at(mouse) }
        onReleased: if (!root.live) root.moved(root.preview)
    }
}
