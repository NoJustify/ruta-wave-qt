import QtQuick
import RutaWave.Core

// Title and linked artists of the current song.
Column {
    id: root
    property int titleSize: 14
    property bool centered: false
    spacing: 2
    Caption { width: parent.width; text: Player.title || App.t("Not playing"); font.pixelSize: root.titleSize; font.weight: Font.DemiBold; horizontalAlignment: root.centered ? Text.AlignHCenter : Text.AlignLeft }
    Refs {
        width: root.centered ? Math.min(natural, parent.width) : parent.width
        anchors.horizontalCenter: root.centered ? parent.horizontalCenter : undefined
        size: root.titleSize - 1
        readonly property bool known: Player.details.videoId === Player.videoId
        artists: known ? Player.details.artists ?? [] : []
        album: known && !root.centered ? Player.details.album ?? null : null
        fallback: Player.artist
    }
}
