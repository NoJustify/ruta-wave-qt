import QtQuick
import QtQuick.Controls.Basic

// Up next. Rows are dragged by their handle.
Item {
    id: root
    property var rows: []
    property bool centered: false
    function sync() { rows = [...Player.queue] }
    function showCurrent() { if (Player.queueIndex >= 0) list.positionViewAtIndex(Math.max(0, Player.queueIndex - 1), ListView.Beginning) }
    Component.onCompleted: { sync(); Qt.callLater(showCurrent) }
    Connections {
        target: Player
        function onQueueChanged() { const y = list.contentY; root.sync(); list.contentY = Math.max(0, Math.min(y, Math.max(0, list.contentHeight - list.height))) }
        function onTrackStarted() { Qt.callLater(root.showCurrent) }
    }
    Column {
        id: origin
        width: parent.width
        visible: !!Player.details.playingFrom
        height: visible ? implicitHeight + 12 : 0
        Caption { text: App.t("Playing from"); font.pixelSize: 12; color: Theme.textSecondary }
        Caption { text: Player.details.playingFrom ?? ""; font.weight: Font.DemiBold; width: parent.width }
    }
    ListView {
        id: list
        WheelScroll { view: list }
        anchors { top: origin.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 600
        ScrollBar.vertical: ScrollBar {}
        model: Grow { target: root.rows.length }
        // The rows still to come.
        footer: Column {
            width: list.width
            visible: Player.queueLoading
            height: visible ? implicitHeight : 0
            SequentialAnimation on opacity {
                running: Player.queueLoading && root.visible
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: 0.45; duration: 600; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1; duration: 600; easing.type: Easing.InOutSine }
            }
            Repeater {
                model: Player.queueLoading ? 8 : 0
                Item {
                    id: blank
                    required property int index
                    width: list.width
                    height: 56
                    Rectangle { x: 8; width: 40; height: 40; radius: 6; anchors.verticalCenter: parent.verticalCenter; color: Theme.fill }
                    Rectangle { x: 60; y: 14; width: blank.width * [0.5, 0.38, 0.58, 0.44][blank.index % 4]; height: 11; radius: 5; color: Theme.fill }
                    Rectangle { x: 60; y: 33; width: blank.width * [0.26, 0.32, 0.22, 0.3][blank.index % 4]; height: 9; radius: 4; color: Theme.fill }
                }
            }
        }
        property int dragFrom: -1
        property int dragTo: -1
        delegate: Item {
            id: cell
            required property int index
            readonly property var entry: root.rows[index] ?? ({})
            width: list.width
            height: 56
            TrackRow {
                width: parent.width - 22
                compact: true
                queueIndex: cell.index
                item: ({ kind: "track", videoId: cell.entry.videoId, title: cell.entry.title, subtitle: cell.entry.artist, thumb: cell.entry.artwork, duration: cell.entry.length })
                opacity: list.dragFrom === cell.index ? 0.4 : 1
            }
            Rectangle {
                visible: list.dragFrom >= 0 && list.dragTo === cell.index && list.dragTo !== list.dragFrom
                width: parent.width; height: 2; color: Theme.accent
                y: list.dragTo > list.dragFrom ? parent.height - 2 : 0
            }
            Icon { anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } name: "queue"; size: 16; color: Theme.textDisabled }
            MouseArea {
                anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                width: 24
                cursorShape: Qt.SizeVerCursor
                preventStealing: true
                onPressed: { list.dragFrom = cell.index; list.dragTo = cell.index }
                onPositionChanged: mouse => list.dragTo = Math.max(0, Math.min(root.rows.length - 1, cell.index + Math.floor(mouse.y / cell.height)))
                onCanceled: list.dragFrom = list.dragTo = -1
                onReleased: {
                    const from = list.dragFrom, to = list.dragTo;
                    list.dragFrom = list.dragTo = -1;
                    if (to >= 0 && to !== from) Player.moveInQueue(from, to);
                }
            }
        }
    }
    StateView { anchors.centerIn: parent; empty: root.rows.length === 0 && !Player.queueLoading; emptyTitle: "Your queue is empty"; emptyHint: "Play a song, or use Play next or Add to queue." }
}
