import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// The popup. Kirigami does not give the desktop's colours back once they were replaced, so the content is made anew
// when a theme of the app comes or goes.
Item {
    id: root
    required property var app
    Layout.minimumWidth: Kirigami.Units.gridUnit * 18
    Layout.minimumHeight: Kirigami.Units.gridUnit * 20
    Layout.preferredWidth: Kirigami.Units.gridUnit * 20
    Layout.preferredHeight: Kirigami.Units.gridUnit * 28
    implicitWidth: Layout.preferredWidth
    implicitHeight: Layout.preferredHeight

    Component { id: content; PlayerView { app: root.app } }
    Loader { anchors.fill: parent; active: !root.app.theme; sourceComponent: content }
    Loader { anchors.fill: parent; active: !!root.app.theme; sourceComponent: content }
}
