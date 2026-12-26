import QtQuick

Column {
    id: root
    property var shelves: []
    property bool narrow: false
    spacing: 40
    Repeater {
        model: Grow { target: root.shelves.length }
        Shelf { required property int index; width: root.width; narrow: root.narrow; shelf: root.shelves[index] ?? ({}) }
    }
}
