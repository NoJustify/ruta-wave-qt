import QtQuick

ItemList {
    columns: Math.max(1, Math.floor((width + Theme.gap) / (Theme.card + Theme.gap)))
    columnGap: Theme.gap
    rowGap: 20
    cellHeight: Math.ceil(cellWidth) + 74
    delegate: Card { item: parent?.entry ?? ({}) }
}
