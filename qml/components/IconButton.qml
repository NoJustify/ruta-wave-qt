import QtQuick
import QtQuick.Controls.Basic

AbstractButton {
    id: root
    property string glyph
    property real glyphSize: 20
    property color tint: Theme.text
    property color background_: "transparent"
    property string tip
    implicitWidth: 34
    implicitHeight: 34
    opacity: enabled ? 1 : 0.35
    Accessible.name: tip
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    background: Rectangle {
        radius: height / 2
        color: root.hovered && root.enabled ? Theme.hover : root.background_
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
    }
    contentItem: Item {
        scale: root.pressed ? 0.92 : 1
        Icon { anchors.centerIn: parent; name: root.glyph; size: root.glyphSize; color: root.tint }
    }
    ToolTip { visible: root.hovered && root.tip !== ""; text: root.tip; delay: 700 }
}
