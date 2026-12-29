import QtQuick

// A titled section: a carousel of cards, a carousel of row columns, a grid, a list or link chips.
Column {
    id: root
    property var shelf: ({})
    property bool narrow: false // the Related tab: rows become a list
    readonly property var items: shelf.items ?? []
    readonly property bool isLinks: items.length > 0 && items.every(i => i.kind === "link")
    readonly property bool isCarousel: !isLinks && (shelf.layout === "cards" || (shelf.layout === "rows" && !narrow))
    readonly property int fit: Math.max(1, Math.floor((width + Theme.gap) / ((shelf.layout === "rows" ? 440 : Theme.card) + Theme.gap)))
    readonly property real cell: (width - (fit - 1) * Theme.gap) / fit
    spacing: 14

    Item {
        visible: !!(root.shelf.title || root.shelf.strapline)
        width: parent.width
        height: Math.max(36, titles.height)
        Column {
            id: titles
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - buttons.width - 12
            Caption { visible: !!root.shelf.strapline; text: (root.shelf.strapline ?? "").toUpperCase(); font.pixelSize: 12; color: Theme.textSecondary; width: parent.width }
            Caption { visible: !!root.shelf.title; text: root.shelf.title ?? ""; font.pixelSize: 24; font.bold: true; width: parent.width }
        }
        Row {
            id: buttons
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 10
            PillButton { visible: !!root.shelf.target?.browseId; text: App.t("Show all"); onClicked: Nav.open(App.route(root.shelf.target.browseId, root.shelf.target.params), root.shelf.title) }
            IconButton {
                visible: loader.scrolls; glyph: "left"; background_: Theme.fill; tip: App.t("Scroll left")
                enabled: visible && !loader.item.atXBeginning
                onClicked: loader.item.page(-1)
            }
            IconButton {
                visible: loader.scrolls; glyph: "right"; background_: Theme.fill; tip: App.t("Scroll right")
                enabled: visible && !loader.item.atXEnd
                onClicked: loader.item.page(1)
            }
        }
    }

    Loader {
        id: loader
        readonly property bool scrolls: root.isCarousel && !!item && item.contentWidth > item.width + 1
        width: parent.width
        sourceComponent: root.isLinks ? links : root.isCarousel ? carousel : root.shelf.layout === "grid" ? grid : list
    }

    Component {
        id: carousel
        ListView {
            id: view
            readonly property bool rows: root.shelf.layout === "rows"
            function page(direction) {
                slide.stop();
                slide.from = contentX;
                slide.to = Math.max(0, Math.min(contentWidth - width, contentX + direction * (width + spacing)));
                slide.start();
            }
            NumberAnimation { id: slide; target: view; property: "contentX"; duration: 250; easing.type: Easing.OutCubic }
            height: rows ? Math.min(4, root.items.length) * 56 : root.cell + 74
            orientation: ListView.Horizontal
            spacing: Theme.gap
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: false // the wheel belongs to the page; arrows and shift+wheel move the shelf
            WheelHandler {
                orientation: Qt.Horizontal
                target: null
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const delta = event.pixelDelta.x || event.angleDelta.x;
                    if (delta) view.contentX = Math.max(0, Math.min(view.contentWidth - view.width, view.contentX - delta));
                }
            }
            model: rows ? Math.ceil(root.items.length / 4) : root.items.length
            delegate: Loader {
                id: cellLoader
                required property int index
                width: root.cell
                sourceComponent: view.rows ? rowColumn : cardCell
                Component { id: cardCell; Card { width: root.cell; item: root.items[cellLoader.index] ?? ({}) } }
                Component {
                    id: rowColumn
                    Column {
                        width: root.cell
                        Repeater {
                            model: root.items.slice(cellLoader.index * 4, cellLoader.index * 4 + 4)
                            TrackRow { required property var modelData; width: root.cell; compact: true; radio: true; item: modelData }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: grid
        Grid {
            columns: root.fit
            columnSpacing: Theme.gap
            rowSpacing: 24
            Repeater { model: root.items; Card { required property var modelData; width: root.cell; item: modelData } }
        }
    }
    Component {
        id: list
        Column {
            Repeater { model: root.items; TrackRow { required property var modelData; width: root.width; compact: root.narrow; radio: root.shelf.layout === "rows"; item: modelData } }
        }
    }
    Component {
        id: links
        Flow {
            spacing: 10
            Repeater {
                model: root.items
                PillButton { required property var modelData; text: modelData.title; stripe: modelData.stripe ?? "transparent"; height: 40; onClicked: Nav.open(App.route(modelData.target.browseId, modelData.target.params), modelData.title) }
            }
        }
    }
}
