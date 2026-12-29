import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras

Item {
    id: view
    required property var app
    readonly property bool uk: Qt.locale().name.startsWith("uk")
    Layout.minimumWidth: Kirigami.Units.gridUnit * 18
    Layout.minimumHeight: Kirigami.Units.gridUnit * 20
    Layout.preferredWidth: Kirigami.Units.gridUnit * 20
    Layout.preferredHeight: Kirigami.Units.gridUnit * 28
    implicitWidth: Layout.preferredWidth
    implicitHeight: Layout.preferredHeight

    function time(micro) {
        const all = Math.max(0, Math.floor(micro / 1000000))
        return Math.floor(all / 60) + ":" + String(all % 60).padStart(2, "0")
    }

    PlasmaExtras.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 2
        visible: !view.app.hasSong
        iconName: "rutawave"
        text: view.app.running ? (view.uk ? "Нічого не грає" : "Nothing is playing") : (view.uk ? "RutaWave не запущено" : "RutaWave is not running")
        helpfulAction: Kirigami.Action {
            text: view.uk ? "Відкрити RutaWave" : "Open RutaWave"
            icon.name: "rutawave"
            onTriggered: view.app.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        visible: view.app.hasSong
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
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.app.open() }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Kirigami.Heading { Layout.fillWidth: true; level: 3; text: view.app.title; textFormat: Text.PlainText; elide: Text.ElideRight; maximumLineCount: 2; wrapMode: Text.Wrap }
                PlasmaComponents.Label { Layout.fillWidth: true; text: view.app.artist; textFormat: Text.PlainText; elide: Text.ElideRight; opacity: 0.7 }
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
                Binding on value { when: !seek.pressed; value: view.app.position; restoreMode: Binding.RestoreNone }
            }
            PlasmaComponents.Label { text: view.time(view.app.length); font: Kirigami.Theme.smallFont }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: Kirigami.Units.smallSpacing
            PlasmaComponents.ToolButton {
                icon.source: Qt.resolvedUrl(checked ? "../icons/rutawave-thumb-down.svg" : "../icons/rutawave-thumb-down-outline.svg")
                icon.color: checked ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                enabled: view.app.canRate
                checked: view.app.like === "DISLIKE"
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
                icon.source: Qt.resolvedUrl(checked ? "../icons/rutawave-thumb-up.svg" : "../icons/rutawave-thumb-up-outline.svg")
                icon.color: checked ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                enabled: view.app.canRate
                checked: view.app.like === "LIKE"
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
                Connections { target: view.app; function onQueueIndexChanged() { Qt.callLater(list.showCurrent) } }
                delegate: PlasmaComponents.ItemDelegate {
                    id: row
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    highlighted: index === view.app.queueIndex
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
                            PlasmaComponents.Label { Layout.fillWidth: true; text: row.modelData.title; textFormat: Text.PlainText; elide: Text.ElideRight; font.bold: row.highlighted }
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
