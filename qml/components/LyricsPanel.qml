import QtQuick
import QtQuick.Controls.Basic

// Timed lyrics that follow the song, or plain text when there is no timing.
Item {
    id: root
    readonly property string lyricsId: Player.details.lyricsId ?? ""
    property string loadedFor
    property var lines: []
    property string plain
    property string source
    // The page reports the position a few times a second; the clock fills the gaps for karaoke.
    property real clock: 0
    property real stamp: 0
    readonly property int current: {
        let low = 0, high = lines.length - 1, found = -1;
        while (low <= high) {
            const mid = (low + high) >> 1;
            if (lines[mid].start <= clock + 0.15) { found = mid; low = mid + 1 } else high = mid - 1;
        }
        return found;
    }
    function load() {
        if (loadedFor === lyricsId && (lines.length || plain)) return;
        loadedFor = lyricsId;
        lines = []; plain = ""; source = "";
        text.cancel(); timed.cancel();
        if (lyricsId) timed.run("timedLyrics", { browseId: lyricsId });
    }
    onLyricsIdChanged: load()
    Component.onCompleted: { clock = Player.position; stamp = Date.now(); load() }
    Connections { target: Player; function onPositionChanged() { root.clock = Player.position; root.stamp = Date.now() } }
    FrameAnimation {
        running: root.visible && (root.Window.window?.visible ?? false) && !Player.paused && !Player.loading && root.lines.length > 0 && Settings.karaoke
        onTriggered: { const ahead = (Date.now() - root.stamp) / 1000; if (ahead < 1.5) root.clock = Player.position + ahead }
    }
    ApiRequest {
        id: timed
        onDone: data => { root.lines = [...(data.lines ?? [])]; root.source = data.source ?? ""; if (!root.lines.length) text.run("lyrics", { browseId: root.lyricsId }) }
        onFailed: text.run("lyrics", { browseId: root.lyricsId })
    }
    ApiRequest { id: text; onDone: data => { root.plain = data.text ?? ""; root.source = data.source ?? "" } }

    ListView {
        id: list
        visible: root.lines.length > 0
        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.lines
        currentIndex: root.current
        highlightRangeMode: held.running ? ListView.NoHighlightRange : ListView.ApplyRange
        preferredHighlightBegin: height * 0.35
        preferredHighlightEnd: height * 0.5
        highlightMoveDuration: 400
        header: Item { height: 20 }
        footer: Caption { width: list.width; topPadding: 20; bottomPadding: 40; text: root.source; font.pixelSize: 12; color: Theme.textSecondary }
        // A scroll by hand stops the follow for a while.
        Timer { id: held; interval: 4000 }
        onMovementStarted: held.restart()
        WheelScroll { view: list; onScrolled: held.restart() }
        delegate: Item {
            id: line
            required property var modelData
            required property int index
            readonly property bool isCurrent: index === root.current
            readonly property var words: Settings.karaoke && isCurrent ? [...(modelData.words ?? [])] : []
            width: list.width
            height: (words.length ? flow.height : label.height) + 18
            Caption {
                id: label
                visible: line.words.length === 0
                width: parent.width - 12
                text: line.modelData.text || "♪"
                wrapMode: Text.Wrap
                font.pixelSize: 22
                font.bold: true
                color: line.isCurrent ? Theme.text : line.index < root.current ? Theme.textDim : Theme.textDimmer
                Behavior on color { ColorAnimation { duration: 200 } }
            }
            Flow {
                id: flow
                spacing: 6
                width: parent.width - 12
                visible: line.words.length > 0
                Repeater {
                    model: line.words
                    Item {
                        id: word
                        required property var modelData
                        readonly property real progress: Math.max(0, Math.min(1, (root.clock - modelData.start) / Math.max(0.05, modelData.end - modelData.start)))
                        width: dim.implicitWidth
                        height: dim.implicitHeight
                        Caption { id: dim; text: word.modelData.text; font.pixelSize: 22; font.bold: true; color: Theme.textDim; elide: Text.ElideNone }
                        Item { clip: true; height: parent.height; width: parent.width * word.progress; Caption { text: dim.text; font: dim.font; elide: Text.ElideNone } }
                    }
                }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { held.stop(); Player.seek(line.modelData.start) } }
        }
    }
    Flickable {
        id: words
        WheelScroll { view: words }
        anchors.fill: parent
        visible: root.plain !== ""
        contentHeight: body.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Caption { id: body; width: parent.width - 12; topPadding: 12; bottomPadding: 40; text: root.plain + (root.source ? "\n\n" + root.source : ""); wrapMode: Text.Wrap; font.pixelSize: 17; lineHeight: 1.5; elide: Text.ElideNone }
    }
    StateView {
        anchors.centerIn: parent
        loading: timed.loading || text.loading || Player.detailsLoading
        error: !loading && !root.lines.length && !root.plain && text.error !== "notAvailable" ? text.error : ""
        empty: !loading && !error && !root.lines.length && !root.plain
        failure: "Couldn't load lyrics"
        emptyTitle: "Lyrics aren't available"
        onRetry: { root.loadedFor = ""; root.load() }
    }
}
