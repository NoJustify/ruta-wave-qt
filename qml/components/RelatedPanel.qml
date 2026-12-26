import QtQuick
import RutaWave.Core

ScrollPage {
    id: root
    readonly property string relatedId: Player.details.relatedId ?? ""
    property var shelves: []
    topInset: 8
    function load() { shelves = []; request.cancel(); if (relatedId) request.run("browse", { browseId: relatedId }) }
    onRelatedIdChanged: load()
    Component.onCompleted: load()
    ApiRequest { id: request; onDone: data => root.shelves = [...(data.shelves ?? [])] }
    Shelves { width: root.width - 12; x: -Theme.margin; shelves: root.shelves; narrow: true }
    StateView { parent: root; anchors.centerIn: parent; loading: request.loading; error: request.error; failure: "Couldn't load Related"; empty: !request.loading && !request.error && !root.shelves.length; emptyTitle: "Nothing related for this track"; onRetry: root.load() }
}
