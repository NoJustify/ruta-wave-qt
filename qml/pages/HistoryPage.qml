import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    operation: "history"
    enabledLoad: App.signedIn
    failure: "Couldn't load History"
    readonly property var days: [...(info?.days ?? [])]
    Connections { target: App; function onHistoryEdited() { root.load() } }
    // What was played since shows up when the page is opened again.
    onActiveChanged: if (active && info && App.signedIn) load()

    Caption { text: App.t("History"); font.pixelSize: 40; font.bold: true }
    Repeater {
        model: root.days
        Column {
            required property var modelData
            width: parent.width
            spacing: 12
            Caption { text: modelData.title; font.pixelSize: 24; font.bold: true }
            TrackList { width: parent.width; view: root; items: [...modelData.items] }
        }
    }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: App.signedIn && !!root.info && root.days.length === 0; emptyTitle: "Nothing here yet"; emptyHint: "Songs you play appear here" }
    SignInCard { visible: !App.signedIn; anchors.horizontalCenter: parent.horizontalCenter; title: "Sign in to manage your history"; hint: "Songs you play appear here" }
}
