import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    operation: "search"
    moreOperation: "searchMore"
    args: ({ query: route.query, params: "" })
    failure: "Couldn't load search results"
    readonly property var best: info?.top?.title ? info.top : null

    Column {
        width: parent.width
        spacing: 12
        Caption { width: parent.width; text: root.route.query ?? ""; font.pixelSize: 32; font.bold: true }
        Column {
            visible: !!root.info?.correction?.corrected
            spacing: 6
            Caption { text: App.t("Showing results for %1", root.info?.correction?.corrected ?? "") }
            Caption {
                visible: !!root.info?.correction?.original
                text: App.t("Search instead for %1", root.info?.correction?.original ?? "")
                color: Theme.link
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.load("search", { query: root.info.correction.original, params: root.info.correction.params }) }
            }
        }
        Chips {
            width: parent.width
            chips: [...(root.info?.chips ?? [])]
            onPicked: chip => chip.selected || !chip.search ? root.load() : root.load("search", { query: root.route.query, params: chip.search })
        }
    }
    Column {
        visible: !!root.best
        width: parent.width
        spacing: 14
        opacity: root.loading ? 0.5 : 1
        Caption { text: App.t("Top result"); font.pixelSize: 24; font.bold: true }
        Rectangle {
            width: Math.min(parent.width, 640)
            height: 144
            radius: 12
            color: area.containsMouse ? Theme.hover : Theme.fill
            MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: Nav.activate(root.best) }
            Artwork { id: art; x: 20; anchors.verticalCenter: parent.verticalCenter; width: 104; height: 104; url: root.best?.thumb ?? ""; radius: root.best?.kind === "artist" ? 50 : 6 }
            Column {
                anchors { left: art.right; right: parent.right; leftMargin: 20; rightMargin: 20; verticalCenter: parent.verticalCenter }
                spacing: 8
                Caption { width: parent.width; text: root.best?.title ?? ""; font.pixelSize: 22; font.bold: true }
                Caption { width: parent.width; text: root.best?.subtitle ?? ""; color: Theme.textSecondary }
                Row {
                    spacing: 10
                    PillButton { visible: root.best?.kind !== "artist"; glyph: "play"; active: true; text: App.t("Play"); onClicked: Player.playItem(root.best) }
                    PillButton { visible: root.best?.kind === "track" || root.best?.kind === "artist"; glyph: "radio"; text: App.t("Radio"); onClicked: Player.startRadio(root.best) }
                }
            }
        }
    }
    Shelves { width: parent.width; visible: root.shelves.length > 0; shelves: root.shelves; opacity: root.loading ? 0.5 : 1 }
    TrackList { width: parent.width; view: root; items: root.items; opacity: root.loading ? 0.5 : 1 }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && !root.best && !root.items.length && !root.shelves.length; emptyTitle: "Nothing here yet" }
}
