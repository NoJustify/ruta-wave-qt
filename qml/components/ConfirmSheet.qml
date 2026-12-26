import QtQuick
import RutaWave.Core

Sheet {
    id: root
    property string message
    property string action
    signal accepted()
    Caption { text: root.message; width: parent.width; wrapMode: Text.Wrap; color: Theme.textSecondary }
    Row {
        anchors.right: parent.right
        spacing: 10
        PillButton { text: App.t("Cancel"); onClicked: root.close() }
        PillButton { text: root.action; active: true; onClicked: { root.close(); root.accepted() } }
    }
}
