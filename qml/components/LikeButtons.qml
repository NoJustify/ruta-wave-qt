import QtQuick
import RutaWave.Core

Row {
    spacing: 2
    IconButton { visible: Settings.showDislike; glyph: "dislike"; glyphSize: 18; tint: Player.like === "DISLIKE" ? Theme.accent : Theme.text; tip: App.t("Dislike"); enabled: Player.videoId !== ""; onClicked: Player.rate(Player.like === "DISLIKE" ? "INDIFFERENT" : "DISLIKE") }
    IconButton { glyph: "like"; glyphSize: 18; tint: Player.like === "LIKE" ? Theme.accent : Theme.text; tip: App.t("Like"); enabled: Player.videoId !== ""; onClicked: Player.rate(Player.like === "LIKE" ? "INDIFFERENT" : "LIKE") }
}
