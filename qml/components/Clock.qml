import QtQuick
import RutaWave.Core

// "1:23 / 4:56"; a click switches between elapsed and remaining.
Caption {
    property bool split: false
    property bool counting: false
    font.pixelSize: 13
    color: Theme.textSecondary
    function clock(seconds) {
        const s = Math.max(0, Math.floor(seconds)), h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60;
        return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(s % 60).padStart(2, "0");
    }
    readonly property string played: Settings.timeLeft ? "-" + clock(Player.duration - Player.position) : clock(Player.position)
    text: Player.ad ? App.t("Ad") : split ? (counting ? played : clock(Player.duration)) : played + " / " + clock(Player.duration)
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Settings.timeLeft = !Settings.timeLeft }
}
