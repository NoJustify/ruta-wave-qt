import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    operation: "podcast"
    moreOperation: "podcastMore"
    failure: "Couldn't load this podcast"
    EntityHeader {
        visible: !!root.info
        width: parent.width
        header: root.info?.header ?? ({})
        firstItem: root.items[0] ?? null
        listId: root.info?.playlistId ?? ""
        shareItem: ({ browseId: root.route.browseId })
    }
    TrackList { width: parent.width; view: root; items: root.items }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && root.items.length === 0; emptyTitle: "This podcast has no episodes" }
    Shelves { width: parent.width; shelves: root.shelves }
}
