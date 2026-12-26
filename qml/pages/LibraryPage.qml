import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    readonly property var tabs: [
        { key: "FEmusic_liked_playlists", title: "Playlists", hint: "Your playlists will show up here." },
        { key: "FEmusic_liked_videos", title: "Songs", hint: "Songs you like appear here" },
        { key: "FEmusic_liked_albums", title: "Albums", hint: "Albums you save appear here" },
        { key: "FEmusic_library_corpus_track_artists", title: "Artists", hint: "Artists you listen to appear here" },
        { key: "FEmusic_library_corpus_artists", title: "Subscriptions", hint: "Artists you subscribe to appear here" }
    ]
    property string tab: tabs[0].key
    readonly property bool isRows: tab === tabs[1].key || tab === tabs[3].key || tab === tabs[4].key
    readonly property var sort: [...(info?.sorts ?? [])]
    operation: "library"
    moreOperation: "libraryMore"
    args: ({ browseId: tab })
    enabledLoad: App.signedIn
    failure: "Couldn't load your library"
    // Playlists are created and deleted elsewhere too.
    Connections { target: App; function onPlaylistsChanged() { if (root.tab === root.tabs[0].key && root.info && !root.loading && App.signedIn) root.load() } }

    Column {
        width: parent.width
        spacing: 18
        Item {
            width: parent.width
            height: 50
            Caption { text: App.t("Library"); font.pixelSize: 40; font.bold: true }
            Row {
                visible: App.signedIn
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                spacing: 10
                PillButton {
                    visible: root.sort.length > 1
                    glyph: "sort"
                    text: root.sort.find(s => s.selected)?.title ?? App.t("Sort")
                    onClicked: menu.popup(this, 0, height + 4)
                    PopupMenu {
                        id: menu
                        Instantiator {
                            model: root.sort
                            MenuEntry { required property var modelData; text: modelData.title; onTriggered: root.load("librarySorted", { token: modelData.token }) }
                            onObjectAdded: (index, object) => menu.insertItem(index, object)
                            onObjectRemoved: (index, object) => menu.removeItem(object)
                        }
                    }
                }
                PillButton { visible: root.tab === root.tabs[0].key; glyph: "plus"; text: App.t("New playlist"); onClicked: Nav.createRequested([]) }
            }
        }
        Chips {
            visible: App.signedIn
            width: parent.width
            chips: root.tabs.map(t => ({ title: App.t(t.title), key: t.key, selected: t.key === root.tab }))
            onPicked: chip => { if (chip.key !== root.tab) { root.tab = chip.key; root.reload() } }
        }
    }
    CardGrid { visible: !root.isRows; width: parent.width; view: root; items: root.isRows ? [] : root.items }
    TrackList { visible: root.isRows; width: parent.width; view: root; items: root.isRows ? root.items : [] }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: App.signedIn && !!root.info && root.items.length === 0; emptyTitle: "Nothing here yet"; emptyHint: root.tabs.find(t => t.key === root.tab).hint }
    SignInCard { visible: !App.signedIn; anchors.horizontalCenter: parent.horizontalCenter; title: "Sign in to see your library"; hint: "Sign in to see your playlists, songs, albums and artists in one place." }
}
