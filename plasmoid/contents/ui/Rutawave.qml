import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// The running program as the widget sees it: MPRIS for playback, its own interface for the queue and ratings.
Item {
    id: root
    property bool watching: false // the view is open, so the position is worth asking for
    readonly property string service: "org.mpris.MediaPlayer2.rutawave"
    readonly property string path: "/org/mpris/MediaPlayer2"
    readonly property string playerIface: "org.mpris.MediaPlayer2.Player"
    readonly property string widgetIface: "io.github.nojustify.rutawave.Widget"

    readonly property bool running: watcher.registered
    readonly property var song: {
        try { return running ? JSON.parse(widget.properties.Song ?? "{}") : {} } catch (error) { return {} }
    }
    readonly property string videoId: song.videoId ?? ""
    readonly property string title: song.title ?? ""
    readonly property string artist: song.artist ?? ""
    readonly property string artwork: song.artwork ?? ""
    readonly property double length: (song.length ?? 0) * 1000000 // microseconds, as the position
    readonly property double position: Number(media.properties.Position ?? 0)
    readonly property bool hasSong: running && title !== ""
    // A value that was asked for, not announced, comes as an object around the string: === would not see it.
    readonly property bool playing: running && String(media.properties.PlaybackStatus) === "Playing"
    readonly property string like: running ? String(widget.properties.Like ?? "INDIFFERENT") : "INDIFFERENT"
    readonly property bool canRate: running && (widget.properties.CanRate ?? false) == true
    readonly property int queueIndex: running ? Number(widget.properties.QueueIndex ?? -1) : -1
    readonly property bool queueLoading: running && (widget.properties.QueueLoading ?? false) == true
    readonly property var queue: {
        try { return running ? JSON.parse(widget.properties.Queue ?? "[]") : [] } catch (error) { return [] }
    }

    readonly property var ratings: {
        try { return running ? JSON.parse(widget.properties.Ratings ?? "{}") : {} } catch (error) { return {} }
    }

    // The theme chosen in the app; null when the widget is to look like the desktop.
    readonly property var theme: {
        try { const chosen = JSON.parse(running ? widget.properties.Theme ?? "{}" : "{}"); return chosen.base ? chosen : null } catch (error) { return null }
    }

    // The search: what was asked for last, and the songs once the program has answered exactly that.
    property string query: ""
    property bool late: false // no answer came
    readonly property var found: {
        try { const found = JSON.parse(running ? widget.properties.Found ?? "{}" : "{}"); return found.query === query && query !== "" ? found : null } catch (error) { return null }
    }
    Timer { id: patience; interval: 20000; onTriggered: root.late = !root.found }
    function search(text) {
        query = text.trim().replace(/\s+/g, " ").slice(0, 200)
        late = false
        if (query === "")
            return
        call(widgetIface, "Search", [new DBus.string(query)], "(s)")
        patience.restart()
    }
    function playFound(videoId) { call(widgetIface, "PlayFound", [new DBus.string(videoId)], "(s)") }
    function showSearch(text) { call(widgetIface, "ShowSearch", [new DBus.string(text)], "(s)") }

    DBus.DBusServiceWatcher {
        id: watcher
        busType: DBus.BusType.Session
        watchedService: root.service
        onRegisteredChanged: if (registered) { media.updateAll(); widget.updateAll() } else root.query = "" // what was found is gone with the program
    }
    DBus.Properties { id: media; busType: DBus.BusType.Session; service: root.service; path: root.path; iface: root.playerIface }
    DBus.Properties { id: widget; busType: DBus.BusType.Session; service: root.service; path: root.path; iface: root.widgetIface }

    // MPRIS does not announce the position.
    onSongChanged: if (watching && hasSong) media.update("Position")
    Timer { interval: 1000; repeat: true; triggeredOnStart: true; running: root.watching && root.hasSong; onTriggered: media.update("Position") }

    function call(iface, member, args, signature) {
        DBus.SessionBus.asyncCall({ service: service, path: path, iface: iface, member: member, arguments: args ?? [], signature: signature ?? "" })
    }
    function playPause() { call(playerIface, "PlayPause") }
    function next() { call(playerIface, "Next") }
    function previous() { call(playerIface, "Previous") }
    function seek(to) {
        call(widgetIface, "SeekTo", [new DBus.double(to / 1000000)], "(d)")
        media.update("Position") // answered after the seek, so the slider does not jump back
    }
    function rate(status) { call(widgetIface, "Rate", [new DBus.string(like === status ? "INDIFFERENT" : status)], "(s)") }
    function jump(index, videoId) { call(widgetIface, "Jump", [new DBus.int32(index), new DBus.string(videoId)], "(is)") }
    function open() {
        if (running)
            call("org.mpris.MediaPlayer2", "Raise")
        else
            Qt.openUrlExternally("rutawave://open")
    }
}
