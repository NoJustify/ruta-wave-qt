import QtQuick

CatalogPage {
    id: root
    operation: "artist"
    failure: "Couldn't load this artist"
    topInset: 0
    property bool subscribed: false
    onLoaded: data => subscribed = data.subscribed ?? false
    property bool subscribing: false
    Connections {
        target: App
        function onSubscribeFailed(id, wanted) { if (id === root.info?.channelId) { root.subscribing = false; if (root.subscribed === wanted) root.subscribed = !wanted } }
        function onSubscribeDone(id) { if (id === root.info?.channelId) root.subscribing = false }
    }

    Item {
        visible: !!root.info
        width: parent.width
        height: 340
        Artwork {
            id: photo
            anchors { right: parent.right; top: parent.top; topMargin: 24 }
            height: 300; width: Math.min(parent.width * 0.6, 640)
            radius: 4
            placeholder: "person"
            url: root.info?.thumb ?? ""
        }
        Rectangle {
            visible: App.themeImage === "" // over a picture the fade would be a patch
            anchors.fill: photo
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Theme.base }
                GradientStop { position: 0.7; color: Qt.alpha(Theme.base, 0) }
            }
        }
        Column {
            anchors { left: parent.left; bottom: parent.bottom; bottomMargin: 24 }
            width: parent.width * 0.7
            spacing: 14
            Caption { text: root.info?.name ?? ""; font.pixelSize: 48; font.bold: true; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Caption { visible: text !== ""; text: root.info?.subscribers ?? ""; color: Theme.textSecondary }
            Row {
                spacing: 12
                PillButton { visible: !!(root.info?.shuffle?.playlistId || root.info?.shuffle?.videoId); height: 40; glyph: "shuffle"; text: App.t("Shuffle"); active: true; onClicked: Player.playTarget(root.info.shuffle) }
                PillButton { visible: !!(root.info?.radio?.playlistId || root.info?.radio?.videoId); height: 40; glyph: "radio"; text: App.t("Radio"); onClicked: Player.playTarget(root.info.radio) }
                PillButton {
                    visible: !!root.info?.channelId
                    height: 40
                    text: App.t(root.subscribed ? "Subscribed" : "Subscribe")
                    enabled: !root.subscribing // one answer at a time
                    onClicked: { if (App.signedIn) { root.subscribed = !root.subscribed; root.subscribing = true } App.subscribe(root.info.channelId, App.signedIn ? root.subscribed : true) }
                }
            }
        }
    }
    Shelves { width: parent.width; shelves: root.shelves }
    Column {
        visible: !!root.info?.description
        width: parent.width
        spacing: 10
        Caption { text: App.t("About"); font.pixelSize: 24; font.bold: true }
        Caption { visible: text !== ""; text: root.info?.views ?? ""; color: Theme.textSecondary }
        Caption { id: about; property bool open: false; width: Math.min(parent.width, 800); text: root.info?.description ?? ""; wrapMode: Text.Wrap; color: Theme.textSecondary; maximumLineCount: open ? 200 : 4; lineHeight: 1.3 }
        PillButton { visible: about.truncated || about.open; text: App.t(about.open ? "Less" : "More"); onClicked: about.open = !about.open }
    }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && root.shelves.length === 0; emptyTitle: "Nothing from this artist yet" }
}
