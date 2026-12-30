import QtQuick
import QtQuick.Controls.Basic

ApplicationWindow {
    id: window
    property bool startHidden: false
    width: 1280
    height: 800
    minimumWidth: 720
    minimumHeight: 600
    title: Player.title ? Player.title + " — RutaWave" : "RutaWave"
    color: Theme.base
    flags: Qt.Window | (Settings.alwaysOnTop && App.canStayOnTop ? Qt.WindowStaysOnTopHint : 0)
    readonly property bool typing: activeFocusItem instanceof TextInput
    // Space belongs to the button that the keyboard focus is on.
    readonly property bool onButton: activeFocusItem instanceof AbstractButton && activeFocusItem.visualFocus
    readonly property bool sidebarSlim: Settings.sidebarCollapsed || width < 1100
    // With the player page over the sidebar, or too little room for a wide one, the button slides it out on top.
    readonly property bool sidebarOverlaid: Nav.playerOpen || width < 1100
    property bool drawerOpen: false
    onSidebarOverlaidChanged: drawerOpen = false

    WindowState { window: window }

    // Qt can leave its animation timer on after the last animation has stopped, and the idle window then repaints
    // at the full frame rate. Running one more animation to its end turns the timer off.
    property int frames: 0
    property real nudged: 0
    onFrameSwapped: ++frames
    NumberAnimation { id: nudge; target: window; property: "nudged"; from: 0; to: 1; duration: 50 }
    Timer {
        interval: 3000; repeat: true; running: window.visible
        onTriggered: { if (window.frames > 60) nudge.restart(); window.frames = 0 }
    }

    Component.onCompleted: if (!startHidden || !Settings.showTray) visible = true
    // A start in the tray on a desktop without one would leave nothing to click. At login the tray may come up late.
    Timer { interval: 5000; running: window.startHidden && Settings.showTray; onTriggered: if (!App.hasTray() && !window.visible && !mini.active) window.visible = true }
    onClosing: close => {
        // Without a tray (GNOME, for one) a hidden window would be lost.
        if (Settings.closeToTray && Settings.showTray && App.hasTray()) { close.accepted = false; window.hide() }
        else Qt.quit();
    }

    Connections {
        target: App
        function onReady() {
            Nav.ready = true;
            if (Nav.index < 0) Nav.go(Settings.startPage === "last" ? Settings.lastPage : Settings.startPage);
        }
        function onNavigate(route) { Nav.open(route) }
        function onToast(text) { toast.show(text) }
        function onSignInPrompt(reason) { if (!window.visible || trayPlayer.active) App.showWindow(); prompt.title = reason; prompt.open() }
        function onSignInStarted() { waiting.open() }
        function onSignInCollecting() { waiting.collecting = true }
        function onSignInEnded() { waiting.done = true; waiting.close() }
        function onPlaylistDeleted(id) { Nav.drop(id) }
    }
    Connections {
        target: Nav
        function onCurrentChanged() { window.drawerOpen = false }
        function onScrollToTop() { window.drawerOpen = false }
        function onAddRequested(ids) { adder.videoIds = ids; adder.open() }
        function onCreateRequested(ids) { creator.videoIds = ids; creator.open() }
    }

    Backdrop { anchors.fill: parent; visible: !Nav.playerOpen || !playerPage.settled }
    TopBar {
        id: topBar
        width: parent.width
        z: 3
        onSidebarToggled: {
            if (window.sidebarOverlaid) window.drawerOpen = !window.drawerOpen;
            else Settings.sidebarCollapsed = !Settings.sidebarCollapsed;
        }
        onSettingsRequested: settings.open()
    }
    Sidebar { id: sidebar; slim: window.sidebarSlim; anchors { top: topBar.bottom; bottom: bar.top; bottomMargin: 8 } }
    Item {
        anchors { left: sidebar.right; right: parent.right; top: topBar.bottom; bottom: bar.top; bottomMargin: 12 }
        Repeater {
            model: Nav.history
            Loader {
                id: slot
                required property int index
                required property string route
                required property string title
                readonly property var target: JSON.parse(route)
                readonly property bool shown: index === Nav.index
                anchors.fill: parent
                visible: shown
                focus: shown
                // Pages far back in the history are rebuilt when needed.
                active: Nav.ready && Math.abs(index - Nav.index) < 4
                Component.onCompleted: {
                    const pages = { home: "Browse", explore: "Browse", browse: "Browse", charts: "Charts", album: "Album", playlist: "Playlist", podcast: "Podcast", artist: "Artist", search: "Search", library: "Library", podcasts: "Podcasts", history: "History" };
                    const type = (pages[target.page] ?? "Browse") + "Page";
                    setSource(Qt.resolvedUrl(type + ".qml"), type === "BrowsePage" ? { route: target, title: title } : { route: target });
                }
                Binding { target: slot.item; property: "active"; value: slot.shown; when: slot.status === Loader.Ready }
            }
        }
    }
    PlayerPage {
        id: playerPage
        readonly property bool settled: opacity === 1
        width: parent.width
        anchors { top: parent.top; bottom: bar.top; bottomMargin: 12 }
        visible: opacity > 0
        opacity: Nav.playerOpen ? 1 : 0
        enabled: Nav.playerOpen
        Behavior on opacity { NumberAnimation { duration: 160 } }
    }
    Item {
        id: drawerLayer
        z: 4
        anchors.fill: parent
        // Slides like the sidebar beside the pages does.
        property real shown: window.drawerOpen ? 1 : 0
        Behavior on shown { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        visible: shown > 0
        enabled: window.drawerOpen
        Loader {
            anchors.fill: parent
            active: drawerLayer.visible
            sourceComponent: Item {
                // A click beside the panel puts it away.
                Rectangle {
                    anchors.fill: parent
                    color: "#66000000"
                    opacity: drawerLayer.shown
                    MouseArea { anchors.fill: parent; hoverEnabled: true; onClicked: window.drawerOpen = false; onWheel: wheel => wheel.accepted = true }
                }
                Rectangle {
                    x: (drawerLayer.shown - 1) * width
                    y: 8; width: drawer.width; height: bar.y - 16
                    topRightRadius: 20; bottomRightRadius: 20
                    color: Theme.base
                    MouseArea { anchors.fill: parent }
                    // Where the top bar has it, so the same spot closes the panel.
                    IconButton { x: 18; anchors.verticalCenter: parent.top; anchors.verticalCenterOffset: topBar.height / 2 - parent.y; glyph: "sidebar"; tip: App.t("Toggle sidebar"); onClicked: window.drawerOpen = false }
                    Sidebar { id: drawer; anchors { top: parent.top; topMargin: topBar.height - parent.y; bottom: parent.bottom; bottomMargin: 8 } }
                }
            }
        }
    }
    PlayerBar { id: bar; z: 5; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 } onMiniRequested: window.showMini() }
    Toast { id: toast; z: 10; anchors { horizontalCenter: parent.horizontalCenter; bottom: bar.top; bottomMargin: 20 } }

    function showMini() { mini.active = true; mini.item.show(); window.hide() }
    function closeMini() { mini.active = false; window.show(); window.raise(); window.requestActivate() }
    Loader { id: mini; active: false; sourceComponent: MiniPlayer { onExpandRequested: Qt.callLater(window.closeMini); onClosing: Qt.callLater(window.closeMini) } }
    Connections { target: App; function onShowWindow() { mini.active = false; window.closeTrayPlayer() } }

    // The player beside the tray icon. A click on the icon takes the focus from it, which closes it: the same click
    // must not open it again.
    property double trayPlayerClosed: 0
    function toggleTrayPlayer(click, area) {
        if (trayPlayer.active) closeTrayPlayer();
        else if (Date.now() - trayPlayerClosed > 300) { trayPlayer.active = true; trayPlayer.item.open(click, area) }
    }
    function closeTrayPlayer() { if (trayPlayer.active) { trayPlayer.active = false; trayPlayerClosed = Date.now() } }
    Loader { id: trayPlayer; active: false; sourceComponent: TrayPlayer { onDismissed: Qt.callLater(window.closeTrayPlayer); onExpandRequested: Qt.callLater(App.showWindow) } }

    SettingsSheet { id: settings }
    AddToPlaylistSheet { id: adder }
    PlaylistEditor { id: creator; property var videoIds: []; title: App.t("New playlist"); action: App.t("Create"); onAccepted: (name, about, privacy) => App.createPlaylist(name, about, privacy, videoIds) }
    ConfirmSheet { id: prompt; message: App.t("Sign in to create and save playlists, and to see your library."); action: App.t("Sign in"); onAccepted: App.signIn() }
    Sheet {
        id: waiting
        property bool done: false
        property bool collecting: false // Google is done, the session is being taken over
        title: collecting ? App.t("Loading your account…") : App.t("Signing in…")
        closePolicy: Popup.CloseOnEscape // a stray click must not cancel
        onAboutToShow: { done = false; collecting = false }
        onClosed: if (!done) App.cancelSignIn()
        Spinner { anchors.horizontalCenter: parent.horizontalCenter }
        Caption { visible: !waiting.collecting; text: App.t("Sign in to Google in the small window. It then closes by itself; if it stays open once YouTube Music appears, close it."); width: parent.width; wrapMode: Text.Wrap; color: Theme.textSecondary }
        PillButton { text: App.t("Cancel"); anchors.right: parent.right; onClicked: waiting.close() }
    }

    Shortcut { sequence: "Space"; enabled: !window.typing && !window.onButton; onActivated: Player.togglePlay() }
    Shortcut { sequence: "Ctrl+Right"; enabled: !window.typing; onActivated: Player.next() }
    Shortcut { sequence: "Ctrl+Left"; enabled: !window.typing; onActivated: Player.previous() }
    Shortcut { sequence: "Shift+Right"; enabled: !window.typing; onActivated: Player.seekBy(10) }
    Shortcut { sequence: "Shift+Left"; enabled: !window.typing; onActivated: Player.seekBy(-10) }
    Shortcut { sequence: "Ctrl+Up"; onActivated: Player.setVolume(Math.min(1, Player.volume + 0.05)) }
    Shortcut { sequence: "Ctrl+Down"; onActivated: Player.setVolume(Math.max(0, Player.volume - 0.05)) }
    Shortcut { sequence: "M"; enabled: !window.typing; onActivated: Player.toggleMute() }
    Shortcut { sequence: "Ctrl+L"; onActivated: Player.rate(Player.like === "LIKE" ? "INDIFFERENT" : "LIKE") }
    Shortcut { sequences: ["Ctrl+F", "Ctrl+K"]; onActivated: topBar.search.forceActiveFocus() }
    Shortcut { sequences: ["Alt+Left", "Back"]; onActivated: Nav.back() }
    Shortcut { sequences: ["Alt+Right", "Forward"]; onActivated: Nav.forward() }
    Shortcut { sequence: "Escape"; enabled: (Nav.playerOpen || window.drawerOpen) && !window.typing; onActivated: window.drawerOpen ? window.drawerOpen = false : Nav.playerOpen = false }
    Shortcut { sequence: "Ctrl+P"; onActivated: Nav.playerOpen = !Nav.playerOpen }
    Shortcut { sequence: "Ctrl+M"; onActivated: window.showMini() }
    Shortcut { sequence: "Ctrl+,"; onActivated: settings.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    MouseArea { anchors.fill: parent; z: 20; acceptedButtons: Qt.BackButton | Qt.ForwardButton; onClicked: mouse => mouse.button === Qt.BackButton ? Nav.back() : Nav.forward() }
}
