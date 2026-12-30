import QtQuick

// What lies behind the pages: the theme's colour, lighter at the top, or the user's picture.
Item {
    id: root
    property real fade: 320 // height of the lighter part
    clip: true
    Rectangle { anchors.fill: parent; color: Theme.base }
    Rectangle {
        visible: !picture.visible
        width: parent.width; height: root.fade
        gradient: Gradient { GradientStop { position: 0; color: Theme.headerTop } GradientStop { position: 1; color: Theme.base } }
    }
    Image {
        id: picture
        anchors.fill: parent
        visible: status === Image.Ready
        source: App.themeImage
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        // Dark enough for white text on any picture.
        Rectangle { anchors.fill: parent; color: Qt.alpha(Theme.base, 0.72) }
    }
}
