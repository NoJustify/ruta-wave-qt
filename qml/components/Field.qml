import QtQuick
import QtQuick.Controls.Basic
import RutaWave.Core

TextField {
    id: root
    property string glyph
    implicitHeight: 34
    leftPadding: glyph ? 38 : 14
    rightPadding: 34
    color: Theme.text
    placeholderTextColor: Theme.textSecondary
    selectionColor: "#80ff0033"
    selectedTextColor: Theme.text
    font.pixelSize: 14
    verticalAlignment: TextInput.AlignVCenter
    background: Rectangle { radius: 17; color: Theme.field; border.width: root.activeFocus ? 1 : 0; border.color: Theme.textSecondary }
    Icon { visible: root.glyph !== ""; name: root.glyph; size: 18; color: Theme.textSecondary; x: 12; anchors.verticalCenter: parent.verticalCenter }
    IconButton {
        visible: root.text !== ""
        width: 26; height: 26; glyphSize: 16; glyph: "close"; tip: App.t("Clear")
        focusPolicy: Qt.NoFocus
        anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter }
        onClicked: { root.clear(); root.forceActiveFocus() }
    }
}
