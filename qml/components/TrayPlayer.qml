import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window

// The player beside the tray icon on Windows, as the Plasma widget is on KDE: the song, its controls, the queue and a search for songs.
// It exists only while it is open.
Window {
    id: root
    signal dismissed()
    signal expandRequested()
    width: 372
    height: 560
    title: "RutaWave"
    color: Theme.base
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint

    // Beside the click, on the inner side of the panel, whichever edge of the screen that is on.
    function open(click, area) {
        const gap = 8;
        height = Math.min(560, area.height - 2 * gap);
        const below = click.y < area.y + area.height / 2;
        const wanted = below ? click.y + gap : click.y - height - gap;
        x = Math.max(area.x + gap, Math.min(click.x - width / 2, area.x + area.width - width - gap));
        y = Math.max(area.y + gap, Math.min(wanted, area.y + area.height - height - gap));
        show();
        raise();
        requestActivate();
    }
    property bool used: false
    onActiveChanged: if (active) used = true; else if (used) dismissed()

    property bool searching: false
    readonly property bool searchShown: searching || !Player.hasSong
    onSearchShownChanged: if (searchShown) field.forceActiveFocus()
    Component.onCompleted: if (searchShown) field.forceActiveFocus()

    component Song: Rectangle {
        id: song
        property string title
        property string artist
        property string artwork
        property string length
        property string rating
        property bool current: false
        signal picked()
        width: ListView.view.width
        height: 50
        radius: 8
        color: area.containsMouse ? Theme.hover : current ? Theme.raised : "transparent"
        Accessible.role: Accessible.ListItem
        Accessible.name: title + ", " + artist
        Accessible.onPressAction: picked()
        Artwork { id: cover; x: 6; width: 38; height: 38; anchors.verticalCenter: parent.verticalCenter; url: song.artwork; radius: 8 }
        Column {
            anchors { left: cover.right; leftMargin: 10; right: tail.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 1
            Caption { width: parent.width; text: song.title; font.pixelSize: 13; font.weight: song.current ? Font.Bold : Font.Medium; color: Theme.text }
            Caption { width: parent.width; text: song.artist; font.pixelSize: 12; color: Theme.textSecondary }
        }
        Row {
            id: tail
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 6
            Icon { visible: song.rating === "LIKE" || song.rating === "DISLIKE"; name: song.rating === "DISLIKE" ? "dislike" : "like"; size: 14; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
            Caption { text: song.length; font.pixelSize: 12; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
        }
        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: song.picked() }
    }

    Backdrop { anchors.fill: parent; fade: 200 }

    // MARK: Player
    Item {
        anchors { fill: parent; margins: 14 }
        visible: !root.searchShown
        Artwork {
            id: art
            width: 84; height: 84; radius: 10; url: Player.artwork
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.expandRequested() }
        }
        Column {
            anchors { left: art.right; leftMargin: 14; right: parent.right; top: parent.top; topMargin: 32 }
            spacing: 2
            Caption { width: parent.width; text: Player.title; font.pixelSize: 16; font.weight: Font.DemiBold; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Caption { width: parent.width; text: Player.artist; font.pixelSize: 13; color: Theme.textSecondary }
        }
        Row {
            anchors { right: parent.right; rightMargin: -6; top: parent.top; topMargin: -6 }
            IconButton { glyph: "search"; tip: App.t("Search"); onClicked: root.searching = true }
            IconButton {
                glyph: copied.running ? "check" : "link"
                tip: App.t(copied.running ? "Link copied" : "Copy link")
                enabled: Player.videoId !== ""
                onClicked: { App.copyLink({ videoId: Player.videoId }); copied.restart() }
                Timer { id: copied; interval: 2000 }
            }
            IconButton { glyph: "up"; tip: App.t("Show RutaWave"); onClicked: root.expandRequested() }
        }
        Item {
            id: progress
            anchors { left: parent.left; right: parent.right; top: art.bottom; topMargin: 14 }
            height: 18
            Clock { id: from; split: true; counting: true; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }
            Clock { id: to; split: true; font.pixelSize: 11; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
            Bar { anchors { left: from.right; right: to.left; leftMargin: 8; rightMargin: 8; verticalCenter: parent.verticalCenter } enabled: Player.duration > 0 && !Player.ad; value: Player.duration > 0 ? Player.position / Player.duration : 0; onMoved: value => Player.seek(value * Player.duration) }
        }
        Item {
            id: controls
            anchors { left: parent.left; right: parent.right; top: progress.bottom; topMargin: 6 }
            height: 42
            PlayerControls { full: true; anchors { left: parent.left; leftMargin: -6; verticalCenter: parent.verticalCenter } }
            LikeButtons { anchors { right: parent.right; rightMargin: -6; verticalCenter: parent.verticalCenter } }
        }
        Rectangle { id: line; anchors { left: parent.left; right: parent.right; top: controls.bottom; topMargin: 8 } height: 1; color: Theme.stroke }
        ListView {
            id: queue
            anchors { left: parent.left; right: parent.right; top: line.bottom; topMargin: 6; bottom: parent.bottom; leftMargin: -6; rightMargin: -10; bottomMargin: -14 }
            WheelScroll { view: queue }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            property var rows: Player.queue
            onRowsChanged: Qt.callLater(showCurrent)
            Component.onCompleted: Qt.callLater(showCurrent)
            function showCurrent() { if (Player.queueIndex >= 0) positionViewAtIndex(Player.queueIndex, ListView.Contain) }
            Connections { target: Player; function onTrackStarted() { Qt.callLater(queue.showCurrent) } }
            model: Grow { target: queue.rows.length }
            delegate: Song {
                required property int index
                readonly property var entry: queue.rows[index] ?? ({})
                title: entry.title ?? ""
                artist: entry.artist ?? ""
                artwork: entry.artwork ?? ""
                length: entry.length ?? ""
                rating: { Player.ratings; return Player.ratingOf(entry.videoId ?? "") }
                current: index === Player.queueIndex
                onPicked: current ? Player.togglePlay() : Player.jump(index)
            }
            footer: Item {
                width: queue.width
                height: Player.queueLoading ? 50 : 0
                Spinner { anchors.centerIn: parent; visible: Player.queueLoading; size: 20 }
            }
        }
    }

    // MARK: Search
    property var songs: []
    ApiRequest {
        id: search
        property string query // the one asked for last
        onDone: page => {
            const all = page.top?.title ? [page.top, ...(page.items ?? [])] : [...(page.items ?? [])];
            root.songs = all.filter(i => i.kind === "track" && (i.available ?? true)).slice(0, 20);
            found.currentIndex = -1;
        }
        onFailed: root.songs = []
    }
    function ask() {
        wait.stop();
        const text = field.text.trim();
        search.query = text;
        if (text) search.run("search", { query: text, params: "EgWKAQIIAWoSEAUQCRAQEAMQBBAKEA4QFRAR" }); // the "Songs" filter
        else { search.cancel(); songs = [] }
    }
    function play(item) { Player.playItem(item); searching = false }
    Timer { id: wait; interval: 400; onTriggered: root.ask() }
    Item {
        anchors { fill: parent; margins: 14 }
        visible: root.searchShown
        IconButton { id: back; visible: Player.hasSong; x: -6; anchors.verticalCenter: field.verticalCenter; glyph: "left"; tip: App.t("Back"); onClicked: root.searching = false }
        Field {
            id: field
            anchors { left: parent.left; leftMargin: back.visible ? 34 : 0; right: parent.right }
            implicitHeight: 38
            glyph: "search"
            placeholderText: App.t("Search songs")
            onTextChanged: { if (activeFocus) root.searching = true; text === "" ? root.ask() : wait.restart() }
            // Enter plays the chosen song, or the first one once the answer to this very text is here.
            onAccepted: {
                if (!wait.running && !search.loading && root.songs.length && text.trim() === search.query) root.play(root.songs[Math.max(0, found.currentIndex)]);
                else root.ask();
            }
            Keys.onDownPressed: found.incrementCurrentIndex()
            Keys.onUpPressed: found.decrementCurrentIndex()
        }
        ListView {
            id: found
            anchors { left: parent.left; right: parent.right; top: field.bottom; topMargin: 10; bottom: more.top; bottomMargin: 8; leftMargin: -6; rightMargin: -10 }
            WheelScroll { view: found }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            currentIndex: -1
            ScrollBar.vertical: ScrollBar {}
            model: root.songs
            delegate: Song {
                required property int index
                required property var modelData
                title: modelData.title ?? ""
                artist: modelData.artists?.length ? modelData.artists.map(a => a.name).join(", ") : modelData.subtitle ?? ""
                artwork: modelData.thumb ?? ""
                length: modelData.duration ?? ""
                current: ListView.isCurrentItem
                onPicked: root.play(modelData)
            }
        }
        StateView {
            anchors.centerIn: found
            loading: !root.songs.length && (search.loading || wait.running)
            error: loading || !search.query ? "" : search.error
            failure: "Couldn't load search results"
            empty: !root.songs.length && !loading
            emptyTitle: search.query ? "No songs found" : "What would you like to hear?"
            onRetry: root.ask()
        }
        PillButton {
            id: more
            anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
            readonly property string asked: field.text.trim()
            text: asked ? App.t("All results in RutaWave") : App.t("Show RutaWave")
            onClicked: { if (asked) Nav.open({ page: "search", query: asked }); root.expandRequested() }
        }
    }

    Rectangle { anchors.fill: parent; color: "transparent"; border.color: Theme.stroke }
    Shortcut { sequence: "Escape"; onActivated: root.searching && Player.hasSong ? root.searching = false : root.dismissed() }
    Shortcut { sequence: "Space"; enabled: !field.activeFocus; onActivated: Player.togglePlay() }
}
