pragma Singleton
import QtQuick

// Design tokens of the original app.
QtObject {
    property color base: App.themeBase
    property color headerTop: App.themeTop
    property color accent: App.themeAccent
    Behavior on base { ColorAnimation { duration: 200 } }
    Behavior on headerTop { ColorAnimation { duration: 200 } }
    Behavior on accent { ColorAnimation { duration: 200 } }

    readonly property color bar: Qt.lighter(base, 1.32)
    readonly property color popup: Qt.lighter(base, 1.25)
    readonly property color fill: "#1affffff"
    readonly property color raised: "#1fffffff"
    readonly property color field: "#26ffffff"
    readonly property color hover: "#2effffff"
    readonly property color inverse: "#f1f1f1"
    readonly property color inverseText: "#0f0f0f"
    readonly property color text: "#f1f1f1"
    readonly property color textSecondary: "#b3ffffff"
    readonly property color textDisabled: "#717171"
    readonly property color link: "#3ea6ff"
    readonly property color stroke: "#33ffffff"

    readonly property int margin: 32
    readonly property int contentWidth: 1200
    readonly property int card: 180
    readonly property int gap: 16
}
