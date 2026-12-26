import QtQuick
import QtCore

// Remembers the size of the window; the position is the window manager's business.
Item {
    id: root
    required property var window
    Settings {
        id: store
        category: "window"
        property int width: 1280
        property int height: 800
    }
    Component.onCompleted: { window.width = Math.max(720, store.width); window.height = Math.max(600, store.height) }
    Connections {
        target: Qt.application
        function onAboutToQuit() { if (root.window.visibility === 2) { store.width = root.window.width; store.height = root.window.height } }
    }
}
