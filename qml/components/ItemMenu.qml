import QtQuick

// The one menu behind every ⋯ button and right click. Set `item` and call popup().
PopupMenu {
    id: root
    property var item: ({})
    property int queueIndex: -1       // set for a row of the queue
    property var playlist: null       // the own playlist page the row belongs to
    property string rating: item.rating ?? ""
    readonly property bool isTrack: item.kind === "track"
    readonly property bool isSong: isTrack || item.kind === "episode"
    readonly property bool isList: item.kind === "album" || item.kind === "playlist"

    MenuEntry { text: App.t("Play"); visible: root.queueIndex < 0 && root.item.kind !== "artist"; onTriggered: Player.playItem(root.item) }
    MenuEntry { text: App.t("Play next"); visible: root.queueIndex < 0 && (root.isSong || root.isList); onTriggered: Player.enqueueItem(root.item, true) }
    MenuEntry { text: App.t("Add to queue"); visible: root.queueIndex < 0 && (root.isSong || root.isList); onTriggered: Player.enqueueItem(root.item, false) }
    MenuEntry { text: App.t("Start radio"); visible: root.isTrack || root.isList || root.item.kind === "artist"; onTriggered: Player.startRadio(root.item) }
    MenuEntry { text: App.t("Like"); visible: root.isTrack && root.rating !== "LIKE"; onTriggered: App.rate(root.item.videoId, "LIKE") }
    MenuEntry { text: App.t("Remove like"); visible: root.isTrack && root.rating === "LIKE"; onTriggered: App.rate(root.item.videoId, "INDIFFERENT") }
    MenuEntry {
        text: App.t("Add to playlist…"); visible: root.isTrack
        onTriggered: if (App.requireAccount("Sign in to add songs to playlists")) Nav.addToPlaylist([root.item.videoId])
    }
    MenuEntry { text: App.t("Go to album"); visible: root.isTrack && !!root.item.album?.browseId; onTriggered: Nav.open(App.route(root.item.album.browseId)) }
    MenuEntry { text: App.t("Go to artist"); visible: !!root.item.artists?.[0]?.browseId; onTriggered: Nav.open(App.route(root.item.artists[0].browseId)) }
    MenuEntry {
        readonly property string listId: root.item.play?.playlistId ?? ""
        text: App.t("Save to library"); visible: root.isList && (listId !== "" || (root.item.browseId ?? "").startsWith("VL"))
        onTriggered: App.setSaved(root.item.kind === "playlist" ? root.item.browseId : listId, true)
    }
    MenuEntry { text: App.t("Copy link"); onTriggered: App.copyLink(root.item) }
    MenuEntry { text: App.t("Move Up"); visible: root.queueIndex > 0; onTriggered: Player.moveInQueue(root.queueIndex, root.queueIndex - 1) }
    MenuEntry { text: App.t("Move Down"); visible: root.queueIndex >= 0 && root.queueIndex < Player.queue.length - 1; onTriggered: Player.moveInQueue(root.queueIndex, root.queueIndex + 1) }
    MenuEntry { text: App.t("Remove from queue"); danger: true; visible: root.queueIndex >= 0 && root.queueIndex !== Player.queueIndex; onTriggered: Player.removeFromQueue(root.queueIndex) }
    MenuEntry { text: App.t("Move Up"); visible: !!root.playlist && !!root.item.setVideoId; onTriggered: root.playlist.moveRow(root.item, -1) }
    MenuEntry { text: App.t("Move Down"); visible: !!root.playlist && !!root.item.setVideoId; onTriggered: root.playlist.moveRow(root.item, 1) }
    MenuEntry { text: App.t("Remove from playlist"); danger: true; visible: !!root.playlist && !!root.item.setVideoId; onTriggered: root.playlist.removeRow(root.item) }
    MenuEntry { text: App.t("Remove from history"); danger: true; visible: !!root.item.feedbackToken; onTriggered: App.removeFromHistory(root.item.feedbackToken) }
}
