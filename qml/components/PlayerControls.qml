import QtQuick
import RutaWave.Core

// Previous, play, next; `full` adds shuffle and repeat around them.
Row {
    id: root
    property bool full: false
    property int big: 40
    spacing: 4
    IconButton { visible: root.full; anchors.verticalCenter: parent.verticalCenter; glyph: "shuffle"; tint: Player.shuffled ? Theme.accent : Theme.text; tip: App.t("Shuffle"); enabled: Player.hasSong; onClicked: Player.toggleShuffle() }
    IconButton { anchors.verticalCenter: parent.verticalCenter; glyph: "previous"; tip: App.t("Previous"); enabled: Player.hasSong && !Player.ad; onClicked: Player.previous() }
    IconButton {
        width: root.big; height: root.big; glyphSize: root.big * 0.65
        glyph: Player.loading ? "" : Player.paused ? "play" : "pause"
        tip: App.t(Player.paused ? "Play" : "Pause")
        enabled: Player.hasSong
        onClicked: Player.togglePlay()
        Spinner { anchors.centerIn: parent; visible: Player.loading; size: root.big * 0.5 }
    }
    IconButton { anchors.verticalCenter: parent.verticalCenter; glyph: "next"; tip: App.t("Next"); enabled: Player.hasSong && !Player.ad; onClicked: Player.next() }
    IconButton { visible: root.full; anchors.verticalCenter: parent.verticalCenter; glyph: Player.repeatMode === "ONE" ? "repeat-one" : "repeat"; tint: Player.repeatMode === "NONE" ? Theme.text : Theme.accent; tip: App.t("Repeat"); enabled: Player.hasSong; onClicked: Player.cycleRepeat() }
}
