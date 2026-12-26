import QtQuick
import RutaWave.Core

// Home, Explore, New releases, a mood or a "Show all" page: chips and shelves.
CatalogPage {
    id: root
    readonly property string kind: route.page ?? "browse"
    property string title
    operation: "browse"
    moreOperation: "browseMore"
    args: ({ browseId: kind === "home" ? "FEmusic_home" : kind === "explore" ? "FEmusic_explore" : route.browseId, params: route.params ?? "" })
    failure: kind === "home" ? "Couldn't load Home" : kind === "explore" ? "Couldn't load Explore" : "Couldn't load this page"

    readonly property string heading: kind === "home" ? "" : kind === "explore" ? App.t("Explore") : info?.title || title
    Caption { visible: text !== ""; text: root.heading; font.pixelSize: 40; font.bold: true; width: parent.width }
    Chips {
        visible: chips.length > 0
        width: parent.width
        chips: [...(root.info?.chips ?? [])]
        onPicked: chip => chip.selected ? root.load() : root.load("browse", chip.target)
    }
    Grid {
        id: tiles
        visible: root.kind === "explore"
        width: parent.width
        columns: 3
        columnSpacing: 16
        Repeater {
            model: [
                { title: "New releases", glyph: "note", id: "FEmusic_new_releases" },
                { title: "Charts", glyph: "chart", id: "FEmusic_charts" },
                { title: "Moods & genres", glyph: "mood", id: "FEmusic_moods_and_genres" }
            ]
            Rectangle {
                required property var modelData
                width: (tiles.width - 32) / 3
                height: 108
                radius: 12
                color: area.containsMouse ? Theme.hover : Theme.fill
                Icon { name: modelData.glyph; size: 26; x: 18; y: 18 }
                Caption { x: 18; anchors { bottom: parent.bottom; bottomMargin: 16 } text: App.t(modelData.title); font.pixelSize: 17; font.weight: Font.DemiBold; width: parent.width - 36 }
                MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: Nav.open(App.route(modelData.id), App.t(modelData.title)) }
            }
        }
    }
    Shelves { width: parent.width; shelves: root.kind === "explore" ? root.shelves.filter(s => s.title) : root.shelves } // the untitled one repeats the tiles
    Caption { visible: text !== ""; width: parent.width; wrapMode: Text.Wrap; color: Theme.textSecondary; text: root.info?.about ?? "" }
    StateView {
        anchors.horizontalCenter: parent.horizontalCenter
        empty: !!root.info && root.shelves.length === 0 && !root.loading
        emptyTitle: root.kind === "home" ? "Your home page is empty" : "Nothing here yet"
        emptyHint: root.kind === "home" ? "Play a few songs and recommendations will show up here." : ""
    }
}
