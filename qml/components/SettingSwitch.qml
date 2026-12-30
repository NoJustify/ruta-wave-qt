import QtQuick
import QtQuick.Controls.Basic

Switch {
    id: root
    property string key       // a Settings key; empty when the caller handles it
    property string hint
    width: parent.width
    checked: key ? Settings[key] : false
    // A click replaces the binding with a value; put it back, as the setting can change elsewhere too.
    onToggled: if (key) { Settings[key] = checked; checked = Qt.binding(() => Settings[key]) }
    indicator: Rectangle {
        x: root.width - width
        anchors.verticalCenter: parent.verticalCenter
        width: 40; height: 22; radius: 11
        color: root.checked ? Theme.accent : Theme.field
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
        Rectangle { width: 18; height: 18; radius: 9; y: 2; color: root.checked ? Theme.accentText : "#ffffff"; x: root.checked ? 20 : 2; Behavior on x { NumberAnimation { duration: 120 } } }
    }
    contentItem: Column {
        spacing: 2
        rightPadding: 56
        Caption { text: root.text; width: parent.width - 56; wrapMode: Text.Wrap; color: root.enabled ? Theme.text : Theme.textDisabled }
        Caption { visible: text !== ""; text: root.hint; font.pixelSize: 12; color: Theme.textSecondary; width: parent.width - 56; wrapMode: Text.Wrap }
    }
}
