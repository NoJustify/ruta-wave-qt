import QtQuick

// Filled once the song is rated that way.
Row {
    spacing: 2
    IconButton { visible: Settings.showDislike; glyph: Player.like === "DISLIKE" ? "dislike" : "dislike-outline"; glyphSize: 18; tint: Player.like === "DISLIKE" ? Theme.accent : Theme.text; tip: App.t("Dislike"); enabled: Player.videoId !== ""; onClicked: Player.rate(Player.like === "DISLIKE" ? "INDIFFERENT" : "DISLIKE") }
    IconButton { glyph: Player.like === "LIKE" ? "like" : "like-outline"; glyphSize: 18; tint: Player.like === "LIKE" ? Theme.accent : Theme.text; tip: App.t("Like"); enabled: Player.videoId !== ""; onClicked: Player.rate(Player.like === "LIKE" ? "INDIFFERENT" : "LIKE") }
}
