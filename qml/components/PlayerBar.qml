import QtQuick

Rectangle {
    id: root
    signal miniRequested()
    height: 64
    radius: 20
    color: Theme.bar
    border.color: "#14ffffff"
    readonly property bool wide: width > 900
    property alias menuOpen: menuLoader.active

    // A click anywhere but on the controls opens or closes the player page. First, so they all lie above. A disabled
    // button lets the click through, which must not count.
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: mouse => {
            if (![progress, controls, likes, tail].some(group => group.contains(mapToItem(group, mouse.x, mouse.y)))) Nav.playerOpen = !Nav.playerOpen;
        }
    }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: root.openMenu() }
    function openMenu() { if (Player.videoId) { menuLoader.active = true; menuLoader.item.popup() } }
    Loader {
        id: menuLoader
        active: false
        sourceComponent: ItemMenu { rating: Player.like; item: ({ kind: "track", videoId: Player.videoId, title: Player.title, artists: Player.details.artists ?? [], album: Player.details.album ?? null }) }
    }
    Bar {
        id: progress
        z: 2
        anchors { left: parent.left; right: parent.right; leftMargin: 16; rightMargin: 16; top: parent.top; topMargin: -8 }
        enabled: Player.duration > 0 && !Player.ad
        value: Player.duration > 0 ? Player.position / Player.duration : 0
        onMoved: value => Player.seek(value * Player.duration)
        Accessible.role: Accessible.Slider
        Accessible.name: App.t("Playback position")
    }
    Row {
        id: controls
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 10
        PlayerControls {}
        Clock { visible: root.wide && Player.hasSong; anchors.verticalCenter: parent.verticalCenter }
    }
    Item {
        anchors { left: controls.right; right: tail.left; leftMargin: 16; rightMargin: 16; top: parent.top; bottom: parent.bottom }
        Item {
            width: Math.min(parent.width, 460)
            height: parent.height
            anchors.centerIn: parent
            Artwork { id: art; width: 42; height: 42; radius: 10; url: Player.artwork; anchors.verticalCenter: parent.verticalCenter }
            SongTitle { anchors { left: art.right; leftMargin: 12; right: likes.left; rightMargin: 8; verticalCenter: parent.verticalCenter } }
            Row {
                id: likes
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                LikeButtons {}
                IconButton { visible: root.wide; glyph: "more"; tip: App.t("More actions"); enabled: Player.videoId !== ""; onClicked: root.openMenu() }
            }
        }
    }
    Row {
        id: tail
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 2
        VolumeControl { visible: root.width > 620; barWidth: root.wide ? 90 : 50 }
        IconButton { visible: root.wide; glyph: "shuffle"; glyphSize: 18; tint: Player.shuffled ? Theme.accent : Theme.text; tip: App.t("Shuffle"); enabled: Player.hasSong; onClicked: Player.toggleShuffle() }
        IconButton { visible: root.wide; glyph: Player.repeatMode === "ONE" ? "repeat-one" : "repeat"; glyphSize: 18; tint: Player.repeatMode === "NONE" ? Theme.text : Theme.accent; tip: App.t("Repeat"); enabled: Player.hasSong; onClicked: Player.cycleRepeat() }
        IconButton { glyph: "sidebar"; glyphSize: 18; tip: App.t("Mini Player"); onClicked: root.miniRequested() }
        IconButton { glyph: Nav.playerOpen ? "down" : "up"; glyphSize: 22; tip: App.t(Nav.playerOpen ? "Close player page" : "Open player page"); onClicked: Nav.playerOpen = !Nav.playerOpen }
    }
}
