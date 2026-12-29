import QtQuick
import QtQuick.Controls.Basic

Sheet {
    id: root
    property string tab: "general"
    width: 560
    title: App.t("Settings…").replace("…", "")
    Tabs {
        model: [{ key: "general", title: App.t("General") }, { key: "player", title: App.t("Player") }, { key: "keys", title: App.t("Shortcuts") }, { key: "about", title: App.t("About the app") }]
        current: root.tab
        onPicked: key => root.tab = key
    }
    Item {
        width: parent.width
        height: 440
        Column {
            visible: root.tab === "general"
            anchors.fill: parent
            spacing: 10
            Caption { text: App.t("Language"); font.weight: Font.DemiBold }
            Tabs {
                id: language
                property bool changed: false
                model: [{ key: "", title: App.t("System") }, { key: "en", title: "English" }, { key: "uk", title: "Українська" }]
                current: Settings.language
                onPicked: key => { if (key !== Settings.language) { Settings.language = key; changed = true } }
            }
            Row {
                visible: language.changed
                spacing: 10
                Caption { text: App.t("Restart RutaWave to apply the language."); color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                PillButton { text: App.t("Restart now"); onClicked: App.restart() }
            }
            Caption { text: App.t("Open on"); font.weight: Font.DemiBold }
            Tabs {
                model: [{ key: "last", title: App.t("Last page") }, { key: "home", title: App.t("Home") }, { key: "explore", title: App.t("Explore") }, { key: "library", title: App.t("Library") }]
                current: Settings.startPage
                onPicked: key => Settings.startPage = key
            }
            SettingSwitch { text: App.t("Open at login"); checked: App.launchAtLogin; onToggled: { App.launchAtLogin = checked; checked = Qt.binding(() => App.launchAtLogin) } }
            SettingSwitch { key: "showTray"; text: App.t("Show in the system tray") }
            Row {
                visible: Settings.showTray
                spacing: 12
                Caption { text: App.t("Tray icon"); anchors.verticalCenter: parent.verticalCenter }
                Tabs {
                    id: trayIcons
                    property bool changed: false
                    model: [{ key: "", title: App.t("Auto") }, { key: "original", title: App.t("Original") }, { key: "light", title: App.t("Light") }, { key: "dark", title: App.t("Dark") }]
                    current: Settings.trayIcon
                    onPicked: key => { if (key !== Settings.trayIcon) { Settings.trayIcon = key; changed = true } }
                }
            }
            Row {
                visible: Settings.showTray && trayIcons.changed && !language.changed // one such button is enough
                spacing: 10
                Caption { text: App.t("Restart RutaWave to see the new icon."); color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                PillButton { text: App.t("Restart now"); onClicked: App.restart() }
            }
            SettingSwitch { key: "closeToTray"; enabled: Settings.showTray; text: App.t("Keep playing in the tray when the window is closed") }
            SettingSwitch { key: "trayClickToggles"; enabled: Settings.showTray; text: App.t("Click the tray icon to play or pause") }
            SettingSwitch { key: "alwaysOnTop"; enabled: App.canStayOnTop; text: App.t("Keep the window on top"); hint: App.canStayOnTop ? "" : App.t("On Wayland use the window menu of your desktop instead.") }
        }
        Column {
            visible: root.tab === "player"
            anchors.fill: parent
            spacing: 10
            SettingSwitch { key: "artworkColors"; text: App.t("Use artwork colours") }
            SettingSwitch { key: "resumeOnStart"; text: App.t("Resume the last track at launch"); hint: App.t("The track opens paused where you stopped.") }
            SettingSwitch { key: "showDislike"; text: App.t("Show the dislike button") }
            SettingSwitch { key: "timeLeft"; text: App.t("Show remaining time") }
            SettingSwitch { key: "notifications"; text: App.t("Notify when the track changes") }
            SettingSwitch { key: "karaoke"; text: App.t("Karaoke lyrics"); hint: App.t("Highlights each word as it is sung in the Lyrics tab") }
        }
        Column {
            visible: root.tab === "keys"
            anchors.fill: parent
            spacing: 7
            Repeater {
                model: [
                    ["Play / Pause", "Space"], ["Next", "Ctrl+→"], ["Previous", "Ctrl+←"],
                    ["Seek Forward 10 Seconds", "Shift+→"], ["Seek Back 10 Seconds", "Shift+←"],
                    ["Volume Up", "Ctrl+↑"], ["Volume Down", "Ctrl+↓"], ["Mute", "M"], ["Like", "Ctrl+L"],
                    ["Search", "Ctrl+F"], ["Back", "Alt+←"], ["Forward", "Alt+→"],
                    ["Player Page", "Ctrl+P"], ["Mini Player", "Ctrl+M"], ["Settings…", "Ctrl+,"], ["Quit RutaWave", "Ctrl+Q"]
                ]
                Item {
                    required property var modelData
                    width: parent.width; height: 17
                    Caption { text: App.t(modelData[0]) }
                    Caption { anchors.right: parent.right; text: modelData[1]; color: Theme.textSecondary }
                }
            }
        }
        Column {
            visible: root.tab === "about"
            anchors.centerIn: parent
            spacing: 10
            Image { source: "qrc:/assets/rutawave.svg"; sourceSize: Qt.size(192, 192); width: 96; height: 96; anchors.horizontalCenter: parent.horizontalCenter }
            Caption { text: "RutaWave " + App.version; font.pixelSize: 20; font.bold: true; anchors.horizontalCenter: parent.horizontalCenter }
            Caption { width: 440; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Theme.textSecondary; text: App.t("Qt version by Bohdan Shtoiko, a port of RutaWave by Oleksii Kruhlyk. An unofficial app, not affiliated with Google or YouTube.") }
            Caption { text: "github.com/NoJustify/ruta-wave-qt"; color: Theme.link; anchors.horizontalCenter: parent.horizontalCenter
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Qt.openUrlExternally("https://github.com/NoJustify/ruta-wave-qt") } }
            Caption { text: App.t("The original for macOS:") + " github.com/AratKruglik/ruta-wave"; color: Theme.textSecondary; font.pixelSize: 12; anchors.horizontalCenter: parent.horizontalCenter
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Qt.openUrlExternally("https://github.com/AratKruglik/ruta-wave") } }
        }
    }
    PillButton { anchors.right: parent.right; text: App.t("Close"); onClicked: root.close() }
}
