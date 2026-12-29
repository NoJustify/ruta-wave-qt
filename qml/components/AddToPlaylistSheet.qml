import QtQuick
import QtQuick.Controls.Basic

Sheet {
    id: root
    property var videoIds: []
    title: App.t("Add to Playlist")
    onAboutToShow: { filter.clear(); if (App.playlistsFailed) App.reloadPlaylists() }
    readonly property var shown: App.playlists.filter(p => p.browseId !== "VLLM" && p.title.toLowerCase().includes(filter.text.trim().toLowerCase()))
    Field { id: filter; width: parent.width; glyph: "search"; placeholderText: App.t("Search playlists") }
    ListView {
        id: choices
        WheelScroll { view: choices }
        width: parent.width
        height: 300
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: root.shown
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            height: 52
            background: Rectangle { radius: 8; color: row.hovered || row.visualFocus ? Theme.hover : "transparent" }
            contentItem: Item {
                Artwork { id: art; width: 36; height: 36; radius: 8; url: row.modelData.thumb ?? ""; anchors.verticalCenter: parent.verticalCenter }
                Caption { anchors { left: art.right; right: parent.right; leftMargin: 12; verticalCenter: parent.verticalCenter } text: row.modelData.title }
            }
            onClicked: { App.addToPlaylist(modelData.browseId, root.videoIds, modelData.title); root.close() }
        }
        StateView { anchors.centerIn: parent; empty: root.shown.length === 0; emptyTitle: App.playlistsFailed ? "Couldn't load playlists" : "Your playlists will show up here." }
    }
    PillButton { glyph: "plus"; text: App.t("New playlist…"); onClicked: { root.close(); Nav.createRequested(root.videoIds) } }
}
