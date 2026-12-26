import QtQuick

// The large player: artwork on the left, Up next / Lyrics / Related on the right.
Rectangle {
    id: root
    gradient: Gradient { GradientStop { position: 0; color: Theme.headerTop } GradientStop { position: 1; color: Theme.base } }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; hoverEnabled: true; onWheel: wheel => wheel.accepted = true }
    readonly property bool wide: width > 860
    readonly property int panelWidth: wide ? Math.max(360, Math.min(460, width * 0.36)) : width - 48

    Item {
        visible: root.wide
        anchors { left: parent.left; right: panel.left; top: parent.top; bottom: parent.bottom; margins: 40; topMargin: 72 }
        Column {
            anchors.centerIn: parent
            spacing: 22
            width: Math.min(parent.width, parent.height - 90, 620)
            Artwork { width: parent.width; height: width; radius: 3; url: Player.artwork }
            SongTitle { width: parent.width; titleSize: 24; centered: true }
        }
    }
    Column {
        id: panel
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 24; topMargin: 80 }
        width: root.panelWidth
        spacing: 16
        Tabs {
            id: tabs
            model: [{ key: "queue", title: App.t("Up next") }, { key: "lyrics", title: App.t("Lyrics") }, { key: "related", title: App.t("Related") }]
            current: Nav.playerTab
            onPicked: key => Nav.playerTab = key
        }
        Loader {
            width: parent.width
            height: parent.height - tabs.height - parent.spacing
            active: root.visible // a hidden panel would go on asking for lyrics and related songs
            sourceComponent: Nav.playerTab === "lyrics" ? lyrics : Nav.playerTab === "related" ? related : queue
        }
    }
    Component { id: queue; QueuePanel {} }
    Component { id: lyrics; LyricsPanel {} }
    Component { id: related; RelatedPanel {} }
}
