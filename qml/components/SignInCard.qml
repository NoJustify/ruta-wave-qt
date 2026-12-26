import QtQuick
import RutaWave.Core

Column {
    id: root
    property string title
    property string hint
    spacing: 12
    width: 420
    Icon { name: "person"; size: 44; color: Theme.textSecondary; anchors.horizontalCenter: parent.horizontalCenter }
    Caption { text: App.t(root.title); font.pixelSize: 18; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
    Caption { text: App.t(root.hint); color: Theme.textSecondary; width: parent.width; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
    PillButton { text: App.t("Sign in"); active: true; anchors.horizontalCenter: parent.horizontalCenter; onClicked: App.signIn() }
}
