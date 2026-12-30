import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

// In the panel: the cover and title of the current song, or just the icon when there is none.
MouseArea {
    id: view
    required property var app
    property bool horizontal: true // a horizontal panel has room for the title
    property bool vertical: false
    property bool open: false // the popup is shown
    signal toggled(bool on)

    readonly property bool wide: horizontal && app.hasSong
    readonly property real wanted: wide ? Math.min(height + metrics.advanceWidth + Kirigami.Units.smallSpacing * 3, Kirigami.Units.gridUnit * 14) : height
    implicitWidth: wanted
    Layout.minimumWidth: horizontal ? wanted : -1
    Layout.maximumWidth: horizontal ? wanted : -1
    Layout.minimumHeight: vertical ? width : -1
    Layout.maximumHeight: vertical ? width : -1

    // Not the label's own width, which depends on the width of this item.
    TextMetrics { id: metrics; font: title.font; text: view.app.title }

    acceptedButtons: Qt.LeftButton | Qt.MiddleButton
    // The press itself closes an open popup, so what the click does is settled before it.
    property bool wasOpen: false
    onPressed: wasOpen = open
    onClicked: mouse => mouse.button === Qt.MiddleButton ? app.playPause() : toggled(!wasOpen)

    Kirigami.Icon {
        id: icon
        width: view.wide ? view.height : Math.min(view.width, view.height)
        height: width
        x: view.wide ? 0 : (view.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        visible: !cover.visible
        source: "rutawave-symbolic"
        fallback: "rutawave"
    }
    Image {
        id: cover
        anchors.fill: icon
        anchors.margins: Math.round(Kirigami.Units.smallSpacing / 2)
        visible: view.app.hasSong && loaded
        property bool loaded: false // the last cover stays until the next one is here
        onStatusChanged: if (status !== Image.Loading) loaded = status === Image.Ready
        retainWhileLoading: true
        source: view.app.artwork
        sourceSize: Qt.size(128, 128)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
    }
    PlasmaComponents.Label {
        id: title
        visible: view.wide
        anchors { left: icon.right; leftMargin: Kirigami.Units.smallSpacing; right: parent.right; verticalCenter: parent.verticalCenter }
        text: view.app.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
}
