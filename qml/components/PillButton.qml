import QtQuick
import QtQuick.Controls.Basic

// Rounded button; `active` paints it light, as for the main action or a selected chip.
AbstractButton {
    id: root
    property string glyph
    property bool active: false
    property color stripe: "transparent"
    implicitHeight: 34
    implicitWidth: row.implicitWidth + 30
    opacity: enabled ? 1 : 0.4
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    background: Rectangle {
        radius: height / 2
        color: root.active ? (root.hovered ? Theme.inverseHover : Theme.inverse) : root.hovered ? Theme.hover : Theme.fill
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.link
    }
    contentItem: Item {
        scale: root.pressed ? 0.97 : 1
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Rectangle { visible: root.stripe.a > 0; width: 4; height: 16; radius: 2; color: root.stripe; anchors.verticalCenter: parent.verticalCenter }
            Icon { visible: root.glyph !== ""; name: root.glyph; size: 16; color: root.active ? Theme.inverseText : Theme.text; anchors.verticalCenter: parent.verticalCenter }
            Caption {
                text: root.text
                width: Math.min(implicitWidth, 280)
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: root.active ? Theme.inverseText : Theme.text
            }
        }
    }
}
