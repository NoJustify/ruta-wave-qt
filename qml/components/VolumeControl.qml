import QtQuick
import RutaWave.Core

Row {
    id: root
    property int barWidth: 90
    spacing: 4
    IconButton { glyph: Player.muted || Player.volume === 0 ? "mute" : "volume"; tip: App.t(Player.muted ? "Unmute" : "Mute"); onClicked: Player.toggleMute() }
    Bar {
        anchors.verticalCenter: parent.verticalCenter
        width: root.barWidth; live: true
        value: Player.muted ? 0 : Player.volume
        onMoved: value => Player.setVolume(value)
        Accessible.role: Accessible.Slider
        Accessible.name: App.t("Volume")
    }
    WheelHandler { target: null; onWheel: event => Player.setVolume(Math.max(0, Math.min(1, Player.volume + (event.angleDelta.y > 0 ? 0.05 : -0.05)))) }
}
