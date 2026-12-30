import QtQuick
import QtQuick.Controls.Basic

MenuItem {
    id: root
    property bool danger: false
    implicitHeight: visible ? 34 : 0
    contentItem: Caption {
        leftPadding: 8
        rightPadding: 8
        text: root.text
        verticalAlignment: Text.AlignVCenter
        color: !root.enabled ? Theme.textDisabled : root.danger ? Theme.danger : Theme.text
    }
    background: Rectangle { radius: 6; color: root.highlighted ? Theme.hover : "transparent" }
}
