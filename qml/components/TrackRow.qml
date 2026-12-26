import QtQuick
import QtQuick.Controls.Basic

// One line of a list: track, episode, or any other item in a mixed list.
Rectangle {
    id: root
    property var item: ({})
    property int number: 0          // album track number, replaces the cover
    property bool radio: false      // a double click starts the track's mix, as in Quick picks
    property bool compact: false
    property int queueIndex: -1
    property var playlist: null
    readonly property bool isSong: item.kind === "track" || item.kind === "episode"
    readonly property bool isCurrent: queueIndex >= 0 ? queueIndex === Player.queueIndex : isSong && item.videoId === Player.videoId
    readonly property bool available: item.available ?? true
    // A change made here belongs to the song, not to this row: the row may show another song later.
    property string ratedId
    property string ratedAs
    readonly property string rating: ratedId !== "" && ratedId === item.videoId ? ratedAs : (item.rating ?? "")

    implicitHeight: number > 0 ? 48 : compact ? 56 : 64
    radius: 8
    color: hover.hovered || activeFocus ? Theme.fill : isCurrent ? "#12ffffff" : "transparent"
    opacity: available ? 1 : 0.4
    activeFocusOnTab: true
    Accessible.role: Accessible.ListItem
    Accessible.name: item.title ?? ""

    function activate() {
        if (queueIndex >= 0) Player.jump(queueIndex);
        else if (!isSong) Nav.activate(item);
        else if (isCurrent) Player.togglePlay();
        else if (radio) Player.startRadio(item);
        else Player.playItem(item);
    }
    function openMenu() { menuLoader.active = true; menuLoader.item.popup() }
    Keys.onReturnPressed: activate()

    HoverHandler { id: hover }
    TapHandler { onDoubleTapped: if (root.isSong) root.activate(); onTapped: { root.forceActiveFocus(Qt.MouseFocusReason); if (!root.isSong) root.activate() } }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.openMenu() }
    Loader { id: menuLoader; active: false; sourceComponent: ItemMenu { item: root.item; rating: root.queueIndex >= 0 && root.isCurrent ? Player.like : root.rating; queueIndex: root.queueIndex; playlist: root.playlist } }
    Connections {
        target: App
        function onRatingChanged(videoId, status) { if (videoId === root.item.videoId) { root.ratedId = videoId; root.ratedAs = status } }
    }

    Item {
        id: lead
        anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
        readonly property int coverHeight: root.number > 0 ? 0 : root.compact ? 40 : 48
        readonly property int rankWidth: root.item.rank ? 44 : 0
        width: root.number > 0 ? 44 : rankWidth + coverHeight
        height: parent.height
        Row {
            visible: !!root.item.rank
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Caption { text: root.item.rank ?? ""; font.pixelSize: 13 }
            Caption { text: root.item.trend > 0 ? "▲" : root.item.trend < 0 ? "▼" : "–"; font.pixelSize: 9; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
        }
        Caption { visible: root.number > 0 && !button.visible; anchors.centerIn: parent; text: root.number; color: Theme.textSecondary }
        Artwork {
            id: cover
            visible: root.number <= 0
            x: lead.rankWidth
            anchors.verticalCenter: parent.verticalCenter
            height: lead.coverHeight
            width: height
            url: root.item.thumb ?? ""
            radius: root.item.kind === "artist" ? 50 : 8
        }
        Rectangle { anchors.fill: cover; visible: cover.visible && button.visible; radius: root.item.kind === "artist" ? height / 2 : 4; color: "#99000000" }
        AbstractButton {
            id: button
            visible: root.isSong && root.available && (hover.hovered || root.isCurrent)
            width: 36; height: 36
            anchors.verticalCenter: parent.verticalCenter
            x: root.number > 0 ? (lead.width - width) / 2 : cover.x + (cover.width - width) / 2
            Accessible.name: App.t("Play")
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: root.isCurrent ? Player.togglePlay() : root.activate()
            contentItem: Item {
                Icon { anchors.centerIn: parent; size: 22; name: root.isCurrent && !Player.paused ? "pause" : "play"; color: root.isCurrent ? Theme.accent : Theme.text }
            }
        }
    }

    Item {
        id: texts
        anchors { left: lead.right; leftMargin: 12; right: albumLabel.visible ? albumLabel.left : tail.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
        height: column.height
        Column {
            id: column
            width: parent.width
            spacing: 2
            Row {
                spacing: 6
                Caption { text: root.item.title ?? ""; font.weight: Font.Medium; width: Math.min(implicitWidth, column.width - (badge.visible ? 22 : 0)) }
                ExplicitBadge { id: badge; visible: root.item.explicit ?? false; anchors.verticalCenter: parent.verticalCenter }
            }
            Refs {
                width: parent.width
                visible: parts.length > 0
                artists: root.isSong ? root.item.artists ?? [] : []
                fallback: root.item.subtitle ?? ""
            }
            Rectangle {
                visible: (root.item.played ?? 0) > 0
                width: 120; height: 3; radius: 2; color: Theme.field
                Rectangle { height: 3; radius: 2; width: parent.width * (root.item.played ?? 0) / 100; color: Theme.accent }
            }
        }
    }
    Refs {
        id: albumLabel
        visible: root.width > 700 && !!root.item.album?.browseId && root.number <= 0
        width: root.width * 0.3
        anchors { right: tail.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
        artists: root.item.album?.browseId ? [root.item.album] : []
    }
    Row {
        id: tail
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 8
        IconButton {
            visible: hover.hovered
            glyph: "more"; tip: App.t("More actions")
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.openMenu()
        }
        Icon { visible: root.rating === "LIKE"; name: "like"; size: 16; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
        Caption { text: root.item.duration ?? ""; font.pixelSize: 13; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
    }
}
