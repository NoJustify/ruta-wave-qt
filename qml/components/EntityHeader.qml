import QtQuick

// Cover, title and actions of an album, playlist or podcast.
Row {
    id: root
    property var header: ({})
    property var firstItem: null
    property string listId            // for the library button
    property bool canSave: true
    property bool saved: header.saved ?? false
    property var shareItem: ({})
    default property alias actions: extra.data
    spacing: 32
    onHeaderChanged: saved = Qt.binding(() => root.header.saved ?? false)

    function start(shuffle) {
        const target = shuffle && header.shuffle?.playlistId ? header.shuffle : header.play;
        const preview = firstItem && !shuffle ? firstItem : ({});
        if (target && (target.playlistId || target.videoId)) Player.playTarget(target, preview, shuffle && !header.shuffle?.params);
        else if (firstItem) Player.playItem(firstItem);
    }
    // Saves also come from menus; the answer says what was asked for.
    property bool saving: false
    Connections {
        target: App
        function onSaveFailed(id, wanted) { if (id === root.listId) { root.saving = false; if (root.saved === wanted) root.saved = !wanted } }
        function onSaveDone(id, saved) { if (id === root.listId) { root.saving = false; root.saved = saved } }
    }

    Artwork { id: cover; width: root.width < 640 ? 160 : 240; height: width; radius: 5; url: root.header.thumb ?? "" }
    Column {
        width: root.width - cover.width - root.spacing
        anchors.verticalCenter: cover.verticalCenter
        spacing: 10
        Caption { width: parent.width; text: root.header.title ?? ""; font.pixelSize: root.width < 800 ? 28 : 36; font.bold: true; wrapMode: Text.Wrap; maximumLineCount: 2 }
        Refs { width: parent.width; size: 15; visible: parts.length > 0; artists: root.header.artists ?? [] }
        Caption { width: parent.width; visible: text !== ""; text: [root.header.subtitle, root.header.secondSubtitle].filter(Boolean).join(" • "); color: Theme.textSecondary; wrapMode: Text.Wrap; maximumLineCount: 2 }
        Caption {
            id: about
            property bool open: false
            width: parent.width
            visible: text !== ""
            text: root.header.description ?? ""
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            maximumLineCount: open ? 40 : 2
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: about.open = !about.open }
        }
        Row {
            id: extra
            topPadding: 6
            spacing: 12
            IconButton {
                width: 56; height: 56; glyphSize: 30; glyph: "play"; tint: Theme.inverseText; tip: App.t("Play")
                enabled: !!root.firstItem || !!root.header.play?.playlistId
                background: Rectangle { radius: 28; color: parent.hovered ? Theme.inverseHover : Theme.inverse }
                onClicked: root.start(false)
            }
            IconButton {
                visible: !!root.header.shuffle?.playlistId || !!root.header.play?.playlistId
                anchors.verticalCenter: parent.verticalCenter
                width: 40; height: 40; background_: Theme.fill; glyph: "shuffle"; tip: App.t("Shuffle"); onClicked: root.start(true)
            }
            IconButton {
                visible: !!root.header.radio?.playlistId
                anchors.verticalCenter: parent.verticalCenter
                width: 40; height: 40; background_: Theme.fill; glyph: "radio"; tip: App.t("Start radio"); onClicked: Player.playTarget(root.header.radio)
            }
            IconButton {
                visible: root.canSave && root.listId !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: 40; height: 40; background_: Theme.fill
                glyph: root.saved ? "bookmark" : "bookmark-off"
                tip: App.t(root.saved ? "Remove from library" : "Save to library")
                enabled: !root.saving // one answer at a time
                onClicked: { if (App.signedIn) { root.saved = !root.saved; root.saving = true } App.setSaved(root.listId, App.signedIn ? root.saved : true) }
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 40; height: 40; background_: Theme.fill; glyph: "link"; tip: App.t("Copy link"); onClicked: App.copyLink(root.shareItem)
            }
        }
    }
}
