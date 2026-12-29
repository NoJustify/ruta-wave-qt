import QtQuick
import QtQuick.Controls.Basic

Item {
    id: root
    property bool slim: false
    width: slim ? 72 : 240
    Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
    clip: true
    Column {
        id: sections
        x: 12; width: parent.width - 24
        spacing: 4
        Repeater {
            model: [
                { page: "home", title: "Home", glyph: "home" },
                { page: "explore", title: "Explore", glyph: "explore" },
                { page: "library", title: "Library", glyph: "library" },
                { page: "podcasts", title: "Podcasts", glyph: "podcasts" },
                { page: "history", title: "History", glyph: "history" }
            ]
            SidebarRow { required property var modelData; width: sections.width; slim: root.slim; glyph: modelData.glyph; text: App.t(modelData.title); current: Nav.current.page === modelData.page; onClicked: Nav.go(modelData.page) }
        }
        Item { width: 1; height: 8 }
        Rectangle { width: parent.width; height: 1; color: Theme.stroke; opacity: 0.6 }
        Item { width: 1; height: 4 }
        PillButton {
            width: parent.width; height: 36
            glyph: "plus"; text: root.slim ? "" : App.t("New playlist")
            onClicked: if (App.requireAccount("Sign in to create playlists")) Nav.createRequested([])
        }
        Item { width: 1; height: 4 }
    }
    ListView {
        id: lists
        WheelScroll { view: lists }
        anchors { top: sections.bottom; bottom: parent.bottom; left: parent.left; right: parent.right; leftMargin: 12; rightMargin: 4 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: App.playlists
        delegate: SidebarRow {
            id: row
            required property var modelData
            width: ListView.view.width - 8
            slim: root.slim
            text: modelData.browseId === "VLLM" ? App.t("Liked music") : modelData.title
            glyph: modelData.browseId === "VLLM" ? "heart" : ""
            thumb: modelData.thumb ?? ""
            current: Nav.current.browseId === modelData.browseId
            onClicked: Nav.open(App.route(modelData.browseId))
            onDoubleClicked: Player.playItem(modelData)
        }
        PillButton { visible: App.playlistsFailed && !root.slim; anchors.horizontalCenter: parent.horizontalCenter; y: 10; text: App.t("Try again"); onClicked: App.reloadPlaylists() }
    }
}
