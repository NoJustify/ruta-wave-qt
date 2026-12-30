import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras

// The search over the whole popup: songs play from here, everything else opens in the window of the program.
ColumnLayout {
    id: view
    required property var app
    required property bool uk
    required property string accent // of the app's theme, empty with the colours of the desktop
    signal typed()
    signal closed()

    property var songs: [] // those of the last answer stay in the list until the next one
    function take() { if (app.found || app.query === "" || app.late) songs = app.found?.songs ?? [] }
    Connections { target: view.app; function onFoundChanged() { view.take() } function onQueryChanged() { view.take() } function onLateChanged() { view.take() } }
    readonly property bool waiting: wait.running || (app.query !== "" && !app.found && !app.late)
    spacing: Kirigami.Units.smallSpacing

    function start() { if (visible) { field.forceActiveFocus(); field.selectAll(); if (app.query === "") ask() } }
    Component.onCompleted: { take(); Qt.callLater(start) }
    onVisibleChanged: Qt.callLater(start)
    Connections { target: view.app; function onWatchingChanged() { if (view.app.watching) Qt.callLater(view.start) } }

    function ask() {
        wait.stop()
        if (field.text.trim() !== "" || app.query !== "")
            app.search(field.text)
    }
    function play(song) {
        app.playFound(song.videoId)
        closed()
    }
    Timer { id: wait; interval: 400; onTriggered: view.ask() }

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.ToolButton {
            visible: view.app.hasSong
            icon.name: "go-previous"
            display: PlasmaComponents.AbstractButton.IconOnly
            text: view.uk ? "Назад" : "Back"
            onClicked: view.closed()
            PlasmaComponents.ToolTip { text: parent.text }
        }
        PlasmaExtras.SearchField {
            id: field
            Layout.fillWidth: true
            placeholderText: view.uk ? "Знайти пісню" : "Search songs"
            onTextEdited: { view.typed(); wait.restart() }
            onTextChanged: if (text === "") view.ask() // the clear button is not an edit
            // Enter plays the chosen song, or the first one once the answer to this very text is here.
            onAccepted: !view.waiting && view.songs.length ? view.play(view.songs[Math.max(0, list.currentIndex)]) : view.ask()
            // Plasma draws the field in the colours of the desktop, on which the text of a theme may not be seen.
            Component { id: themed; Rectangle { radius: Kirigami.Units.cornerRadius; color: Qt.alpha(Kirigami.Theme.textColor, 0.1); border.color: field.activeFocus ? view.accent : Qt.alpha(Kirigami.Theme.textColor, 0.25) } }
            Kirigami.Theme.inherit: view.accent !== ""
            color: Kirigami.Theme.textColor
            selectionColor: Kirigami.Theme.highlightColor
            Layout.preferredHeight: view.accent !== "" ? Math.round(Kirigami.Units.gridUnit * 1.8) : implicitHeight
            Component.onCompleted: if (view.accent !== "") { background = themed.createObject(field); leftPadding = Kirigami.Units.iconSizes.sizeForLabels + Kirigami.Units.smallSpacing * 4 }
            Keys.onDownPressed: list.incrementCurrentIndex()
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onEscapePressed: event => { if (view.app.hasSong) view.closed(); else event.accepted = false }
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        PlasmaComponents.BusyIndicator { anchors.centerIn: parent; visible: running; running: view.visible && view.waiting && !view.songs.length }
        PlasmaExtras.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 2
            visible: !view.waiting && !view.songs.length
            readonly property bool failed: view.app.query !== "" && (view.app.late || !!view.app.found?.error)
            iconName: failed ? "dialog-warning" : "search"
            text: view.app.query === "" ? (view.uk ? "Яку пісню увімкнути?" : "What would you like to hear?")
                : failed ? (view.uk ? "Не вдалося виконати пошук" : "The search did not work")
                : (view.uk ? "Пісень не знайдено" : "No songs found")
            helpfulAction: Kirigami.Action {
                enabled: view.app.query !== "" && (view.app.late || !!view.app.found?.error)
                text: view.uk ? "Спробувати ще раз" : "Try again"
                icon.name: "view-refresh"
                onTriggered: view.ask()
            }
        }
        PlasmaComponents.ScrollView {
            anchors.fill: parent
            visible: view.songs.length > 0
            PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff
            ListView {
                id: list
                clip: true
                model: view.songs
                currentIndex: -1
                onModelChanged: currentIndex = -1
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                delegate: PlasmaComponents.ItemDelegate {
                    id: row
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    readonly property bool current: ListView.isCurrentItem
                    highlighted: current && view.accent === ""
                    Rectangle { visible: row.current && view.accent !== ""; z: -0.5; anchors.fill: parent; radius: Kirigami.Units.cornerRadius; color: view.accent || "transparent"; opacity: 0.35 }
                    Accessible.name: modelData.title + ", " + modelData.artist
                    onClicked: view.play(modelData)
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.largeSpacing
                        Image {
                            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                            source: row.modelData.artwork
                            sourceSize: Qt.size(64, 64)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            PlasmaComponents.Label { Layout.fillWidth: true; text: row.modelData.title; textFormat: Text.PlainText; elide: Text.ElideRight }
                            PlasmaComponents.Label { Layout.fillWidth: true; text: row.modelData.artist; textFormat: Text.PlainText; elide: Text.ElideRight; font: Kirigami.Theme.smallFont; opacity: 0.7 }
                        }
                        PlasmaComponents.Label { text: row.modelData.length; font: Kirigami.Theme.smallFont; opacity: 0.7 }
                    }
                }
            }
        }
    }

    PlasmaComponents.ToolButton {
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: view.width
        readonly property bool asked: field.text.trim() !== ""
        icon.name: "rutawave-symbolic"
        text: asked ? (view.uk ? "Усі результати в RutaWave" : "All results in RutaWave") : (view.uk ? "Відкрити RutaWave" : "Open RutaWave")
        onClicked: asked ? view.app.showSearch(field.text.trim()) : view.app.open()
    }
}
