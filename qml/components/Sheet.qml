import QtQuick
import QtQuick.Controls.Basic

Popup {
    id: root
    property string title
    default property alias body: column.data
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 24
    width: 440
    Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 14; color: Theme.popup; border.color: Theme.stroke }
    contentItem: Column {
        id: column
        spacing: 14
        Caption { visible: root.title !== ""; text: root.title; font.pixelSize: 20; font.bold: true; width: parent.width; wrapMode: Text.Wrap }
    }
}
