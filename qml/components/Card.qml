import QtQuick
import QtQuick.Controls.Basic
import RutaWave.Core

Item {
    id: root
    property var item: ({})
    readonly property bool isArtist: item.kind === "artist"
    readonly property bool playable: !isArtist && item.kind !== "link"
    width: Theme.card
    implicitHeight: width + 74
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: item.title ?? ""
    Keys.onReturnPressed: Nav.activate(item)

    HoverHandler { id: hover }
    function openMenu() { menuLoader.active = true; menuLoader.item.popup() }
    Loader { id: menuLoader; active: false; sourceComponent: ItemMenu { item: root.item } }

    Artwork {
        id: art
        width: parent.width
        height: width
        url: root.item.thumb ?? ""
        radius: root.isArtist ? 50 : 5
        placeholder: root.isArtist ? "person" : "note"
        Rectangle {
            anchors.fill: parent
            radius: root.isArtist ? width / 2 : 8
            color: "#40000000"
            border.width: root.activeFocus ? 2 : 0
            border.color: Theme.text
            opacity: hover.hovered || root.activeFocus ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 120 } }
        }
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor
            onClicked: mouse => mouse.button === Qt.RightButton ? root.openMenu() : Nav.activate(root.item)
        }
        IconButton {
            visible: hover.hovered && root.playable
            anchors { left: parent.left; bottom: parent.bottom; margins: 8 }
            width: 40; height: 40
            glyph: "play"; tint: Theme.inverseText; background_: Theme.inverse; tip: App.t("Play")
            background: Rectangle { radius: 20; color: Theme.inverse }
            onClicked: Player.playItem(root.item)
        }
        IconButton {
            visible: hover.hovered && !root.isArtist
            anchors { right: parent.right; top: parent.top; margins: 6 }
            glyph: "more"; background_: "#80000000"; tip: App.t("More actions")
            onClicked: root.openMenu()
        }
    }
    Column {
        anchors { top: art.bottom; topMargin: 8; left: parent.left; right: parent.right }
        spacing: 2
        Row {
            anchors.horizontalCenter: root.isArtist ? parent.horizontalCenter : undefined
            spacing: 6
            Caption { text: root.item.title ?? ""; font.weight: Font.Medium; width: Math.min(implicitWidth, root.width - (badge.visible ? 20 : 0)) }
            ExplicitBadge { id: badge; visible: root.item.explicit ?? false; anchors.verticalCenter: parent.verticalCenter }
        }
        Caption {
            width: parent.width
            text: root.item.subtitle ?? ""
            horizontalAlignment: root.isArtist ? Text.AlignHCenter : Text.AlignLeft
            font.pixelSize: 13
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            maximumLineCount: 2
        }
    }
}
