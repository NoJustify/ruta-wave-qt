import QtQuick
import QtQuick.Window
import QtCore as Core

// Remembers the size of the window; the position is the window manager's business.
Item {
    id: root
    required property var window
    Core.Settings {
        id: store
        category: "window"
        property int width: 1280
        property int height: 800
    }
    // The last size as a normal window: at quit it may be hidden, or maximised.
    property size normal
    function note() { if (window.visibility === Window.Windowed) normal = Qt.size(window.width, window.height) }
    Connections { target: root.window; function onWidthChanged() { root.note() } function onHeightChanged() { root.note() } }
    Component.onCompleted: { window.width = Math.max(720, store.width); window.height = Math.max(600, store.height) }
    Connections {
        target: Qt.application
        function onAboutToQuit() { if (root.normal.width > 0) { store.width = root.normal.width; store.height = root.normal.height } }
    }
}
