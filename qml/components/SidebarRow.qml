import QtQuick
import QtQuick.Controls.Basic

AbstractButton {
    id: root
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    property string glyph
    property string thumb
    property bool current: false
    property bool slim: false
    height: 40
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle { radius: 10; color: root.current ? Theme.raised : root.hovered ? Theme.fill : "transparent"; border.width: root.visualFocus ? 2 : 0; border.color: Theme.text }
    contentItem: Item {
        Icon { id: icon; visible: root.glyph !== ""; name: root.glyph; size: 22; x: root.slim ? (parent.width - 22) / 2 : 12; anchors.verticalCenter: parent.verticalCenter }
        Artwork { visible: root.glyph === ""; width: 28; height: 28; radius: 14; url: root.thumb; x: root.slim ? (parent.width - 28) / 2 : 9; anchors.verticalCenter: parent.verticalCenter }
        Caption { visible: !root.slim; anchors { left: parent.left; leftMargin: 48; right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } text: root.text; font.weight: root.current ? Font.DemiBold : Font.Normal }
    }
    ToolTip { visible: root.slim && root.hovered; text: root.text; delay: 500 }
}
