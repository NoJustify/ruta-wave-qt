import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    readonly property var tabs: [
        { key: "library", more: "libraryMore", title: "Saved shows", hint: "Podcasts you save appear here" },
        { key: "later", more: "laterMore", title: "Episodes for Later", hint: "Episodes you save for later appear here" },
        { key: "channels", more: "channelsMore", title: "Channels", hint: "Channels you subscribe to appear here" }
    ]
    property string tab: "library"
    operation: tab
    moreOperation: tabs.find(t => t.key === tab).more
    args: ({ browseId: "FEmusic_library_non_music_audio_list" })
    enabledLoad: App.signedIn
    failure: "Couldn't load your podcasts"

    Caption { text: App.t("Podcasts"); font.pixelSize: 40; font.bold: true }
    Chips {
        visible: App.signedIn
        width: parent.width
        chips: root.tabs.map(t => ({ title: App.t(t.title), key: t.key, selected: t.key === root.tab }))
        onPicked: chip => { if (chip.key !== root.tab) { root.tab = chip.key; root.reload() } }
    }
    CardGrid { visible: root.tab !== "later"; width: parent.width; view: root; items: root.tab === "later" ? [] : root.items }
    TrackList { visible: root.tab === "later"; width: parent.width; view: root; items: root.tab === "later" ? root.items : [] }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: App.signedIn && !!root.info && root.items.length === 0; emptyTitle: "Nothing here yet"; emptyHint: root.tabs.find(t => t.key === root.tab).hint }
    SignInCard { visible: !App.signedIn; anchors.horizontalCenter: parent.horizontalCenter; title: "Sign in to save podcasts"; hint: "Sign in to see your saved podcasts and Episodes for Later." }
}
