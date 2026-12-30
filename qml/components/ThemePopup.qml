import QtQuick
import QtQuick.Controls.Basic

// Not modal, so that the window shows each choice at once.
Popup {
    id: root
    padding: 18
    width: 348
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    focus: true
    background: Rectangle { radius: 14; color: Theme.popup; border.color: Theme.stroke }
    height: Math.min(implicitHeight, (parent?.Window.height ?? 0) - 80)

    readonly property bool custom: Settings.theme === "custom"
    readonly property bool pictured: Settings.themeShowsImage && Settings.themeImage !== ""
    property string part: "themeBase" // what of Custom is being changed: themeBase, themeAccent or themeShade
    readonly property bool accented: part === "themeAccent"
    readonly property bool shaded: part === "themeShade"
    onPicturedChanged: if (!pictured && shaded) part = "themeBase"
    function loadPart() { if (custom && part !== "themeShade") picker.load(Settings[part] || App[part]) }
    function choose(key) {
        if (key === "custom" && !Settings.themeBase) { // start from what is on the screen
            const base = String(App.themeBase), accent = String(App.themeAccent)
            Settings.themeBase = base
            Settings.themeAccent = accent
        }
        Settings.theme = key
    }
    onCustomChanged: loadPart()
    onPartChanged: loadPart()
    onOpened: loadPart()

    contentItem: Flickable {
        id: flick
        implicitHeight: column.height
        contentHeight: column.height
        clip: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        WheelScroll { view: flick }
        Column {
            id: column
            width: flick.width
            spacing: 14
            Caption { text: App.t("Theme"); font.pixelSize: 16; font.bold: true }
            Grid {
                columns: 4
                spacing: 8
                Repeater {
                    model: App.themes.concat([{ key: "custom", name: App.t("Custom") }])
                    AbstractButton {
                        id: tile
                        required property var modelData
                        readonly property bool selected: Settings.theme === modelData.key
                        readonly property bool picture: modelData.key === "custom" && root.pictured
                        readonly property bool custom: modelData.key === "custom"
                        readonly property color base: custom ? Settings.themeBase || App.themeBase : modelData.base ?? "transparent"
                        readonly property color accent: custom ? Settings.themeAccent || App.themeAccent : modelData.accent ?? "transparent"
                        width: 72; height: 70
                        text: modelData.name
                        Accessible.name: text
                        onClicked: root.choose(modelData.key)
                        Keys.onReturnPressed: clicked()
                        Keys.onEnterPressed: clicked()
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        contentItem: Item {
                            Rectangle {
                                width: parent.width; height: 48; radius: 10
                                gradient: Gradient {
                                    GradientStop { position: 0; color: tile.custom ? Qt.lighter(tile.base, 1.35) : tile.modelData.top ?? "transparent" }
                                    GradientStop { position: 1; color: tile.base }
                                }
                                Image {
                                    visible: tile.picture
                                    anchors.fill: parent
                                    source: tile.picture ? App.pictureUrl(Settings.themeImage) : ""
                                    sourceSize: Qt.size(144, 96)
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }
                                // The default takes its colours from the song.
                                Icon { visible: tile.modelData.key === ""; anchors.centerIn: parent; name: "note"; size: 20; color: Theme.onArt }
                                Rectangle { visible: tile.modelData.key !== ""; width: 12; height: 12; radius: 6; color: tile.accent; anchors { right: parent.right; bottom: parent.bottom; margins: 7 } }
                                Rectangle {
                                    anchors.fill: parent
                                    radius: tile.picture ? 0 : 10
                                    color: "transparent"
                                    border.width: tile.selected || tile.visualFocus ? 2 : 1
                                    border.color: tile.selected ? Theme.text : tile.visualFocus ? Theme.link : tile.hovered ? Theme.textSecondary : Theme.stroke
                                }
                            }
                            Caption { y: 53; width: parent.width; text: tile.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; color: tile.selected ? Theme.text : Theme.textSecondary }
                        }
                    }
                }
            }
            Column {
                visible: root.custom
                width: parent.width
                spacing: 10
                Tabs {
                    model: [{ key: "themeBase", title: App.t("Background") }, { key: "themeAccent", title: App.t("Accent") }].concat(root.pictured ? [{ key: "themeShade", title: App.t("Dimming") }] : [])
                    current: root.part
                    onPicked: key => root.part = key
                }
                ColorPicker {
                    id: picker
                    width: parent.width
                    visible: !root.shaded
                    marked: root.accented || !root.pictured
                    onPicked: value => {
                        Settings[root.part] = String(value)
                        if (!root.accented) Settings.themeShowsImage = false // a colour in place of the picture
                    }
                }
                ShadeSlider { visible: root.shaded; width: parent.width }
                // The background is a colour from the palette or a picture.
                Row {
                    visible: root.part === "themeBase"
                    width: parent.width
                    spacing: 8
                    AbstractButton {
                        id: thumb
                        visible: Settings.themeImage !== ""
                        width: 51; height: 34
                        Accessible.name: App.t("Picture")
                        onClicked: Settings.themeShowsImage = true
                        Keys.onReturnPressed: clicked()
                        Keys.onEnterPressed: clicked()
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        contentItem: Image {
                            source: Settings.themeImage ? App.pictureUrl(Settings.themeImage) : ""
                            sourceSize: Qt.size(144, 96)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            Rectangle {
                                anchors.fill: parent
                                color: "transparent"
                                border.width: root.pictured || thumb.visualFocus ? 2 : 1
                                border.color: root.pictured ? Theme.text : thumb.visualFocus ? Theme.link : thumb.hovered ? Theme.textSecondary : Theme.stroke
                            }
                        }
                    }
                    PillButton { width: parent.width - (thumb.visible ? thumb.width + parent.spacing : 0); text: App.t(Settings.themeImage ? "Choose another picture…" : "Choose your own picture…"); onClicked: App.chooseThemeImage() }
                }
                Item {
                    width: parent.width; height: 28
                    Caption { anchors.verticalCenter: parent.verticalCenter; text: App.t("Text"); font.pixelSize: 13; font.weight: Font.Medium }
                    Tabs {
                        anchors.right: parent.right
                        model: [{ key: "", title: App.t("Auto") }, { key: "light", title: App.t("Light") }, { key: "dark", title: App.t("Dark") }]
                        current: Settings.themeText
                        onPicked: key => Settings.themeText = key
                    }
                }
            }
            SettingSwitch { visible: App.hasWidget; key: "themeInWidget"; text: App.t("Use it in the Plasma widget"); hint: App.t("With Default and System the widget looks like your desktop.") }
            Caption {
                visible: App.hasWidget && Settings.themeInWidget
                x: 6; width: parent.width - 12 // in line with the switch
                wrapMode: Text.Wrap
                font.pixelSize: 12
                color: Theme.textSecondary
                text: App.t("If the widget has not changed after an update of the app, restart Plasma. The panel disappears for a few seconds.")
            }
            PillButton { visible: App.hasWidget && Settings.themeInWidget; width: parent.width; text: App.t("Restart Plasma"); onClicked: App.restartPlasma() }
        }
    }
}
