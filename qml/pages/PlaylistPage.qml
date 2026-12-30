import QtQuick

CatalogPage {
    id: root
    operation: "playlist"
    moreOperation: "playlistMore"
    failure: "Couldn't load this playlist"
    readonly property bool owned: info?.owned ?? false
    readonly property bool isLiked: route.browseId === "VLLM"
    property string filter
    readonly property var shown: {
        const needle = filter.trim().toLowerCase();
        if (!needle) return items;
        return items.filter(i => [i.title, i.subtitle, i.album?.name, ...(i.artists ?? []).map(a => a.name)].some(t => (t ?? "").toLowerCase().includes(needle)));
    }
    // A filter searches the whole list, so the rest is fetched while one is set.
    onFilterChanged: if (filter) loadMore()
    onItemsChanged: {
        if (filter) Qt.callLater(loadMore);
        if (pendingMove) { const move = pendingMove; pendingMove = null; moveRow(move.item, move.by) }
    }
    property var pendingMove: null // waits for the next rows to arrive

    // The list changes at once and the edits go out in order; a refused one reloads the page.
    property int localEdits: 0
    property bool stale: false // an edit was refused: what is shown may not be what is stored
    function settle() {
        localEdits = Math.max(0, localEdits - 1);
        if (stale && localEdits === 0) { stale = false; reload() } // after the edits still on their way
    }
    function moveRow(item, by) {
        const from = items.findIndex(i => i.setVideoId === item.setVideoId), to = from + by;
        if (from < 0 || to < 0 || to >= items.length) return;
        if (by > 0 && to === items.length - 1 && more) { pendingMove = { item: item, by: by }; loadMore(); return } // the row after it is not known yet
        const before = by < 0 ? items[to] : items[to + 1];
        const rows = [...items], [row] = rows.splice(from, 1);
        rows.splice(to, 0, row);
        items = rows;
        ++localEdits;
        App.moveInPlaylist(route.browseId, item.setVideoId, before?.setVideoId ?? "");
    }
    function removeRow(item) {
        items = items.filter(i => i.setVideoId !== item.setVideoId);
        ++localEdits;
        App.removeFromPlaylist(route.browseId, item.videoId, item.setVideoId);
    }
    Connections {
        target: App
        function onPlaylistEdited(id) {
            if (id !== root.route.browseId) return;
            if (root.localEdits > 0) root.settle();
            else root.reload();
        }
        function onPlaylistEditFailed(id) { if (id === root.route.browseId) { root.stale = true; root.settle() } }
    }
    Connections {
        target: Player
        function onSongRated(videoId, status) {
            if (!root.isLiked) return;
            if (status !== "LIKE") root.items = root.items.filter(i => i.videoId !== videoId);
            else if (!root.items.some(i => i.videoId === videoId)) root.reload(); // liked elsewhere, or a removal that failed
        }
    }

    EntityHeader {
        id: header
        visible: !!root.info
        width: parent.width
        header: root.info?.header ?? ({})
        firstItem: root.items.find(i => i.available ?? true) ?? null
        listId: root.isLiked ? "" : root.route.browseId
        canSave: !root.owned
        shareItem: ({ browseId: root.route.browseId })
        IconButton {
            visible: root.owned && !root.isLiked
            anchors.verticalCenter: parent.verticalCenter
            width: 40; height: 40; background_: Theme.fill; glyph: "more"; tip: App.t("More actions")
            onClicked: menu.popup(this, 0, height + 4)
            PopupMenu {
                id: menu
                MenuEntry { text: App.t("Edit playlist…"); onTriggered: editor.open() }
                MenuEntry { text: App.t("Delete playlist…"); danger: true; onTriggered: confirm.open() }
            }
        }
    }
    Field {
        visible: root.items.length > 10
        width: Math.min(320, parent.width)
        glyph: "filter"
        placeholderText: App.t("Filter")
        onTextChanged: root.filter = text
    }
    TrackList { width: parent.width; view: root; items: root.shown; playlist: root.owned && !root.filter ? root : null }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && root.items.length === 0; emptyTitle: "This playlist has no songs yet"; emptyHint: "Songs added to it will show up here." }
    Shelves { width: parent.width; shelves: root.shelves }

    PlaylistEditor {
        id: editor
        title: App.t("Edit playlist")
        name: root.info?.header?.title ?? ""
        about: root.info?.header?.description ?? ""
        privacy: root.info?.privacy ?? ""
        action: App.t("Save")
        onAccepted: (name, about, privacy) => App.editPlaylist(root.route.browseId, name, about, privacy)
    }
    ConfirmSheet {
        id: confirm
        title: App.t("Delete this playlist?")
        message: App.t("“%1” will be deleted for good.", root.info?.header?.title ?? "")
        action: App.t("Delete")
        onAccepted: App.deletePlaylist(root.route.browseId)
    }
}
