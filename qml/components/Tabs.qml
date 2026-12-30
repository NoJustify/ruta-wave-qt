import QtQuick
import QtQuick.Controls.Basic

// Segmented control. `model` holds { key, title }.
Rectangle {
    id: root
    property var model: []
    property string current
    signal picked(string key)
    implicitWidth: row.width
    implicitHeight: 28
    radius: 6
    color: Theme.fill
    Row {
        id: row
        Repeater {
            model: root.model
            AbstractButton {
                id: tab
                required property var modelData
                readonly property bool selected: modelData.key === root.current
                height: root.height
                width: label.implicitWidth + 32
                text: modelData.title
                onClicked: root.picked(modelData.key)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { radius: 6; color: tab.selected ? Theme.accent : tab.hovered ? Theme.fill : "transparent"; border.width: tab.visualFocus ? 2 : 0; border.color: Theme.text }
                contentItem: Item { Caption { id: label; anchors.centerIn: parent; text: tab.text; font.pixelSize: 13; font.weight: Font.Medium; color: tab.selected ? Theme.accentText : Theme.text } }
            }
        }
    }
}
