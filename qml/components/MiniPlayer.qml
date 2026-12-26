import QtQuick
import QtQuick.Window
import RutaWave.Core

// Small window that stays on top where the desktop lets it.
Window {
    id: root
    signal expandRequested()
    width: 340
    height: 124
    minimumWidth: 300; maximumWidth: 480
    minimumHeight: 124; maximumHeight: 124
    title: Player.title || "RutaWave"
    color: Theme.base
    flags: Qt.Window | Qt.WindowStaysOnTopHint
    DragHandler { target: null; onActiveChanged: if (active) root.startSystemMove() }
    Artwork { id: art; x: 12; y: 12; width: 64; height: 64; radius: 10; url: Player.artwork }
    SongTitle { anchors { left: art.right; leftMargin: 12; right: expand.left; rightMargin: 6; top: art.top; topMargin: 2 } }
    IconButton { id: expand; anchors { right: parent.right; rightMargin: 8; top: parent.top; topMargin: 8 } glyph: "up"; tip: App.t("Show RutaWave"); onClicked: root.expandRequested() }
    PlayerControls { anchors { left: art.right; leftMargin: 6; bottom: art.bottom; bottomMargin: -14 } big: 36 }
    LikeButtons { anchors { right: parent.right; rightMargin: 8; bottom: art.bottom; bottomMargin: -12 } }
    Item {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 12; rightMargin: 12; bottomMargin: 6 }
        height: 18
        Clock { id: from; split: true; counting: true; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }
        Clock { id: to; split: true; font.pixelSize: 11; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
        Bar { anchors { left: from.right; right: to.left; leftMargin: 8; rightMargin: 8; verticalCenter: parent.verticalCenter } enabled: Player.duration > 0 && !Player.ad; value: Player.duration > 0 ? Player.position / Player.duration : 0; onMoved: value => Player.seek(value * Player.duration) }
    }
    Shortcut { sequence: "Space"; onActivated: Player.togglePlay() }
    Shortcut { sequences: ["Ctrl+M", "Escape"]; onActivated: root.expandRequested() }
}
