import QtQuick

// A long list or grid inside a ScrollPage. Built in blocks, and only blocks near the viewport exist.
Column {
    id: root
    property var items: []
    property Flickable view
    property int columns: 1
    property int cellHeight: 64
    property int columnGap: 0
    property int rowGap: 0
    property Component delegate // reads `entry` and `position` from its Loader parent
    readonly property int block: 24
    readonly property int perBlock: block * columns
    readonly property real cellWidth: (width - (columns - 1) * columnGap) / columns

    Repeater {
        model: Grow { target: Math.ceil(root.items.length / root.perBlock) }
        Item {
            id: chunk
            required property int index
            readonly property int first: index * root.perBlock
            readonly property int count: Math.max(0, Math.min(root.perBlock, root.items.length - first))
            readonly property real edge: { root.y; root.view.contentHeight; return root.mapToItem(root.view.contentItem, 0, 0).y + y }
            width: root.width
            height: Math.ceil(count / root.columns) * (root.cellHeight + root.rowGap)
            Loader {
                active: chunk.edge < root.view.contentY + root.view.height + 1000 && chunk.edge + chunk.height > root.view.contentY - 1000
                sourceComponent: Item {
                    Repeater {
                        model: Grow { target: chunk.count }
                        Loader {
                            required property int index
                            readonly property int position: chunk.first + index
                            readonly property var entry: root.items[position] ?? ({})
                            x: (index % root.columns) * (root.cellWidth + root.columnGap)
                            y: Math.floor(index / root.columns) * (root.cellHeight + root.rowGap)
                            width: root.cellWidth
                            height: root.cellHeight
                            sourceComponent: root.delegate
                        }
                    }
                }
            }
        }
    }
}
