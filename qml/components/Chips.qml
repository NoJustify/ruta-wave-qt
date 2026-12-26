import QtQuick

// A row of filter chips. `picked(chip)` fires for a click.
Flow {
    id: root
    property var chips: []
    signal picked(var chip)
    spacing: 8
    Repeater {
        model: root.chips
        PillButton { required property var modelData; text: modelData.title; active: modelData.selected ?? false; onClicked: root.picked(modelData) }
    }
}
