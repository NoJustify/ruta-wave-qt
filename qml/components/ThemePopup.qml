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
    contentItem: Column {
        spacing: 14
        Caption { text: App.t("Theme"); font.pixelSize: 16; font.bold: true }
        Grid {
            columns: 4
            spacing: 8
            Repeater {
                model: App.themes.concat(Settings.themeImage ? [{ key: "image", name: App.t("Picture") }] : [])
                AbstractButton {
                    id: tile
                    required property var modelData
                    readonly property bool selected: Settings.theme === modelData.key
                    readonly property bool picture: modelData.key === "image"
                    width: 72; height: 70
                    text: modelData.name
                    Accessible.name: text
                    onClicked: Settings.theme = modelData.key
                    Keys.onReturnPressed: clicked()
                    Keys.onEnterPressed: clicked()
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Item {
                        Rectangle {
                            width: parent.width; height: 48; radius: 10
                            gradient: Gradient {
                                GradientStop { position: 0; color: tile.modelData.top ?? "transparent" }
                                GradientStop { position: 1; color: tile.modelData.base ?? "transparent" }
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
                            Icon { visible: tile.modelData.key === ""; anchors.centerIn: parent; name: "note"; size: 20 }
                            Rectangle { visible: !tile.picture && tile.modelData.key !== ""; width: 12; height: 12; radius: 6; color: tile.modelData.accent ?? "transparent"; anchors { right: parent.right; bottom: parent.bottom; margins: 7 } }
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
        PillButton { width: parent.width; text: App.t(Settings.themeImage ? "Choose another picture…" : "Choose your own picture…"); onClicked: App.chooseThemeImage() }
        SettingSwitch { visible: App.hasWidget; key: "themeInWidget"; text: App.t("Use it in the Plasma widget"); hint: App.t("With Default and System the widget looks like your desktop.") }
        Caption {
            visible: App.hasWidget && Settings.themeInWidget
            x: 6; width: parent.width - 12 // in line with the switch
            wrapMode: Text.Wrap
            font.pixelSize: 12
            color: Theme.textSecondary
            text: App.t("If the widget has not changed after an update of the app, restart Plasma or log in to the system again.")
        }
    }
}
