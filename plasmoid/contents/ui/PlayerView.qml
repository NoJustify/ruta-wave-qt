import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras

Item {
    id: view
    required property var app
    readonly property bool uk: Qt.locale().name.startsWith("uk")

    // A theme of the app has its own colours, whatever the desktop is.
    readonly property var theme: app.theme
    Kirigami.Theme.inherit: !theme
    Kirigami.Theme.colorSet: theme ? Kirigami.Theme.Complementary : Kirigami.Theme.View
    Binding { target: view.Kirigami.Theme; property: "textColor"; value: view.theme?.light ? "#0f0f0f" : "#f1f1f1"; when: !!view.theme; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: view.Kirigami.Theme; property: "highlightColor"; value: view.theme?.accent ?? "transparent"; when: !!view.theme; restoreMode: Binding.RestoreBindingOrValue }
    Binding { target: view.Kirigami.Theme; property: "backgroundColor"; value: view.theme?.base ?? "transparent"; when: !!view.theme; restoreMode: Binding.RestoreBindingOrValue }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Kirigami.Units.smallSpacing // over the frame of the popup
        visible: !!view.theme
        radius: Kirigami.Units.cornerRadius
        gradient: Gradient {
            GradientStop { position: 0; color: view.theme?.top ?? "transparent" }
            GradientStop { position: 0.6; color: view.theme?.base ?? "transparent" }
        }
        Image {
            anchors.fill: parent
            source: view.theme?.image ?? ""
            sourceSize.height: 800 // the popup is small, the picture is not
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            Rectangle { anchors.fill: parent; visible: parent.status === Image.Ready; color: view.theme?.veil ?? "transparent" }
        }
    }

    function time(micro) {
        const all = Math.max(0, Math.floor(micro / 1000000))
        return Math.floor(all / 60) + ":" + String(all % 60).padStart(2, "0")
    }

    // With nothing playing the search is all there is to show.
    property bool searching: false
    readonly property bool searchShown: app.running && (searching || !app.hasSong)
    Connections { target: view.app; function onWatchingChanged() { if (!view.app.watching) view.searching = false } }
    SearchView {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        visible: view.searchShown
        app: view.app
        uk: view.uk
        accent: view.theme?.accent ?? ""
        onTyped: view.searching = true // a song that starts meanwhile does not take the field away
        onClosed: view.searching = false
    }

    PlasmaExtras.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 2
        visible: !view.app.running
        iconName: "rutawave"
        text: view.uk ? "RutaWave не запущено" : "RutaWave is not running"
        helpfulAction: Kirigami.Action {
            text: view.uk ? "Відкрити RutaWave" : "Open RutaWave"
            icon.name: "rutawave"
            onTriggered: view.app.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        visible: view.app.hasSong && !view.searchShown
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Image {
                Layout.preferredWidth: Kirigami.Units.gridUnit * 5
                Layout.preferredHeight: Layout.preferredWidth
                source: view.app.artwork
                sourceSize: Qt.size(256, 256)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                retainWhileLoading: true
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.app.open() }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Kirigami.Heading { Layout.fillWidth: true; level: 3; text: view.app.title; textFormat: Text.PlainText; elide: Text.ElideRight; maximumLineCount: 2; wrapMode: Text.Wrap }
                PlasmaComponents.Label { Layout.fillWidth: true; text: view.app.artist; textFormat: Text.PlainText; elide: Text.ElideRight; opacity: 0.7 }
            }
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                spacing: 0
                PlasmaComponents.ToolButton {
                    icon.name: "search"
                    display: PlasmaComponents.AbstractButton.IconOnly
                    text: view.uk ? "Пошук" : "Search"
                    onClicked: view.searching = true
                    PlasmaComponents.ToolTip { text: parent.text }
                }
                PlasmaComponents.ToolButton {
                    icon.name: copied.running ? "checkmark" : "document-share"
                    display: PlasmaComponents.AbstractButton.IconOnly
                    enabled: view.app.videoId !== ""
                    text: copied.running ? (view.uk ? "Посилання скопійовано" : "Link copied") : (view.uk ? "Скопіювати посилання на пісню" : "Copy the link to the song")
                    // From here, not from the program: on Wayland only the window in use may fill the clipboard.
                    onClicked: {
                        link.text = "https://music.youtube.com/watch?v=" + view.app.videoId
                        link.selectAll()
                        link.copy()
                        copied.restart()
                    }
                    PlasmaComponents.ToolTip { text: parent.text }
                    Timer { id: copied; interval: 2000 }
                    TextEdit { id: link; visible: false }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            PlasmaComponents.Label { text: view.time(seek.pressed ? seek.value : view.app.position); font: Kirigami.Theme.smallFont }
            PlasmaComponents.Slider {
                id: seek
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, view.app.length)
                enabled: view.app.length > 0
                onPressedChanged: if (!pressed) view.app.seek(value)
                onMoved: if (!pressed) view.app.seek(value) // the wheel and the arrow keys
                Rectangle {
                    visible: !!view.theme
                    z: -0.5 // over the groove, under the handle
                    anchors.verticalCenter: parent.verticalCenter
                    width: seek.leftPadding + seek.visualPosition * seek.availableWidth
                    height: 6; radius: 3
                    color: view.theme?.accent ?? "transparent"
                }
                Binding on value { when: !seek.pressed; value: view.app.position; restoreMode: Binding.RestoreNone }
            }
            PlasmaComponents.Label { text: view.time(view.app.length); font: Kirigami.Theme.smallFont }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: Kirigami.Units.smallSpacing
            PlasmaComponents.ToolButton {
                icon.source: Qt.resolvedUrl(on ? "../icons/rutawave-thumb-down.svg" : "../icons/rutawave-thumb-down-outline.svg")
                icon.color: on ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                enabled: view.app.canRate
                readonly property bool on: view.app.like === "DISLIKE"
                checked: on && !view.theme // Plasma would paint it in its own colour
                Accessible.checked: on
                display: PlasmaComponents.AbstractButton.IconOnly
                text: view.uk ? "Не подобається" : "Dislike"
                onClicked: view.app.rate("DISLIKE")
                PlasmaComponents.ToolTip { text: parent.text }
            }
            PlasmaComponents.ToolButton {
                icon.name: "media-skip-backward"
                display: PlasmaComponents.AbstractButton.IconOnly
                text: view.uk ? "Попередня" : "Previous"
                onClicked: view.app.previous()
            }
            PlasmaComponents.ToolButton {
                icon.name: view.app.playing ? "media-playback-pause" : "media-playback-start"
                icon.width: Kirigami.Units.iconSizes.medium
                icon.height: Kirigami.Units.iconSizes.medium
                display: PlasmaComponents.AbstractButton.IconOnly
                text: view.app.playing ? (view.uk ? "Пауза" : "Pause") : (view.uk ? "Грати" : "Play")
                onClicked: view.app.playPause()
            }
            PlasmaComponents.ToolButton {
                icon.name: "media-skip-forward"
                display: PlasmaComponents.AbstractButton.IconOnly
                text: view.uk ? "Наступна" : "Next"
                onClicked: view.app.next()
            }
            PlasmaComponents.ToolButton {
                icon.source: Qt.resolvedUrl(on ? "../icons/rutawave-thumb-up.svg" : "../icons/rutawave-thumb-up-outline.svg")
                icon.color: on ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                enabled: view.app.canRate
                readonly property bool on: view.app.like === "LIKE"
                checked: on && !view.theme // Plasma would paint it in its own colour
                Accessible.checked: on
                display: PlasmaComponents.AbstractButton.IconOnly
                text: view.uk ? "Подобається" : "Like"
                onClicked: view.app.rate("LIKE")
                PlasmaComponents.ToolTip { text: parent.text }
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        PlasmaComponents.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff
            ListView {
                id: list
                clip: true
                model: view.app.queue
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                function showCurrent() { if (view.app.queueIndex >= 0) positionViewAtIndex(view.app.queueIndex, ListView.Contain) }
                onModelChanged: Qt.callLater(showCurrent)
                // The rows still to come.
                footer: Column {
                    visible: view.app.queueLoading
                    height: visible ? implicitHeight : 0
                    SequentialAnimation on opacity {
                        running: view.app.queueLoading && view.visible && Kirigami.Units.longDuration > 0
                        loops: Animation.Infinite
                        alwaysRunToEnd: true
                        NumberAnimation { to: 0.45; duration: 600; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1; duration: 600; easing.type: Easing.InOutSine }
                    }
                    Repeater {
                        model: view.app.queueLoading ? 8 : 0
                        Item {
                            id: blank
                            required property int index
                            readonly property color tint: Qt.alpha(Kirigami.Theme.textColor, 0.12)
                            width: list.width
                            height: list.rowHeight
                            Rectangle { id: square; x: Kirigami.Units.smallSpacing * 2; anchors.verticalCenter: parent.verticalCenter; width: Kirigami.Units.iconSizes.medium; height: width; color: blank.tint }
                            Column {
                                anchors { left: square.right; leftMargin: Kirigami.Units.largeSpacing; verticalCenter: parent.verticalCenter }
                                spacing: Kirigami.Units.smallSpacing
                                Rectangle { width: blank.width * [0.5, 0.38, 0.58, 0.44][blank.index % 4]; height: Math.round(Kirigami.Units.gridUnit * 0.55); radius: height / 2; color: blank.tint }
                                Rectangle { width: blank.width * [0.26, 0.32, 0.22, 0.3][blank.index % 4]; height: Math.round(Kirigami.Units.gridUnit * 0.4); radius: height / 2; color: blank.tint }
                            }
                        }
                    }
                }
                readonly property real rowHeight: Math.max(Kirigami.Units.gridUnit * 2.5, itemAtIndex(0)?.height ?? 0)
                Connections { target: view.app; function onQueueIndexChanged() { Qt.callLater(list.showCurrent) } }
                delegate: PlasmaComponents.ItemDelegate {
                    id: row
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    readonly property bool current: index === view.app.queueIndex
                    highlighted: current && !view.theme
                    Rectangle { visible: row.current && !!view.theme; z: -0.5; anchors.fill: parent; radius: Kirigami.Units.cornerRadius; color: view.theme?.accent ?? "transparent"; opacity: (view.theme?.light ? color.hslLightness > 0.25 : color.hslLightness < 0.75) ? 0.45 : 0.22 }
                    onClicked: view.app.jump(index, modelData.videoId)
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
                            PlasmaComponents.Label { Layout.fillWidth: true; text: row.modelData.title; textFormat: Text.PlainText; elide: Text.ElideRight; font.bold: row.current }
                            PlasmaComponents.Label { Layout.fillWidth: true; text: row.modelData.artist; textFormat: Text.PlainText; elide: Text.ElideRight; font: Kirigami.Theme.smallFont; opacity: 0.7 }
                        }
                        Kirigami.Icon {
                            readonly property string rating: view.app.ratings[row.modelData.videoId] ?? ""
                            visible: rating !== ""
                            Layout.preferredWidth: Kirigami.Units.iconSizes.small
                            Layout.preferredHeight: Kirigami.Units.iconSizes.small
                            source: rating === "" ? "" : Qt.resolvedUrl(rating === "LIKE" ? "../icons/rutawave-thumb-up.svg" : "../icons/rutawave-thumb-down.svg")
                            isMask: true
                            color: Kirigami.Theme.textColor
                            opacity: 0.7
                        }
                        PlasmaComponents.Label { text: row.modelData.length; font: Kirigami.Theme.smallFont; opacity: 0.7 }
                    }
                }
            }
        }
    }
}
