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

    // The user can choose a light background, or a bright accent.
    readonly property bool light: App.themeLight
    readonly property color accentText: 0.299 * accent.r + 0.587 * accent.g + 0.114 * accent.b > 0.56 ? "#0f0f0f" : "#f1f1f1"
    readonly property color bar: light ? Qt.darker(base, 1.05) : Qt.lighter(base, 1.32)
    readonly property color popup: light ? Qt.tint(base, "#80ffffff") : Qt.lighter(base, 1.25)
    readonly property color fill: light ? "#14000000" : "#1affffff"
    readonly property color raised: light ? "#1c000000" : "#1fffffff"
    readonly property color field: light ? "#26000000" : "#26ffffff"
    readonly property color hover: light ? "#2b000000" : "#2effffff"
    readonly property color faint: light ? "#10000000" : "#12ffffff"
    readonly property color inverse: light ? "#0f0f0f" : "#f1f1f1"
    readonly property color inverseHover: light ? "#333333" : "#dddddd"
    readonly property color inverseText: light ? "#f1f1f1" : "#0f0f0f"
    readonly property color text: light ? "#0f0f0f" : "#f1f1f1"
    readonly property color textSecondary: light ? "#b3000000" : "#b3ffffff"
    readonly property color textDim: light ? "#73000000" : "#73ffffff"
    readonly property color textDimmer: light ? "#59000000" : "#59ffffff"
    readonly property color textDisabled: light ? "#8a8a8a" : "#717171"
    readonly property color danger: light ? "#c2183c" : "#ff6b81"
    readonly property color link: light ? "#065fd4" : "#3ea6ff"
    readonly property color stroke: light ? "#33000000" : "#33ffffff"
    readonly property color onArt: "#f1f1f1" // on the dark veil over a cover

    readonly property int margin: 32
    readonly property int contentWidth: 1200
    readonly property int card: 180
    readonly property int gap: 16
}
