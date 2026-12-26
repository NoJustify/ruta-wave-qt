import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    operation: "album"
    failure: "Couldn't load this album"
    EntityHeader {
        visible: !!root.info
        width: parent.width
        header: root.info?.header ?? ({})
        firstItem: root.items[0] ?? null
        listId: root.info?.playlistId ?? ""
        shareItem: ({ browseId: root.route.browseId })
    }
    TrackList { width: parent.width; view: root; items: root.items; numbered: true }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && root.items.length === 0; emptyTitle: "This album has no songs available" }
    Shelves { width: parent.width; shelves: root.shelves }
}
