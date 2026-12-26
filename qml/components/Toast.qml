import QtQuick

Rectangle {
    id: root
    function show(text) { label.text = text; opacity = 1; timer.restart() }
    width: Math.min(label.implicitWidth + 36, parent.width - 40)
    height: 40
    radius: 20
    color: Theme.inverse
    opacity: 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 180 } }
    Caption { id: label; anchors.centerIn: parent; width: Math.min(implicitWidth, root.width - 36); color: Theme.inverseText; font.weight: Font.Medium; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
    Timer { id: timer; interval: 3000; onTriggered: root.opacity = 0 }
}
