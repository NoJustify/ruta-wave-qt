import QtQuick

ItemList {
    id: root
    property bool numbered: false
    property var playlist: null
    cellHeight: numbered ? 48 : 64
    delegate: TrackRow {
        item: parent?.entry ?? ({})
        number: root.numbered ? (item.number || (parent?.position ?? 0) + 1) : 0
        playlist: root.playlist
    }
}
