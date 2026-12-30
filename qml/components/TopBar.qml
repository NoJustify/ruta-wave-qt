import QtQuick

Item {
    id: root
    property alias search: field
    signal sidebarToggled()
    signal settingsRequested()
    height: 64
    Row {
        id: leading
        anchors { left: parent.left; leftMargin: 18; verticalCenter: parent.verticalCenter }
        spacing: 4
        IconButton { glyph: "sidebar"; tip: App.t("Toggle sidebar"); onClicked: root.sidebarToggled() }
        IconButton { glyph: "left"; glyphSize: 24; tip: App.t("Back"); enabled: Nav.canGoBack; onClicked: Nav.back() }
        IconButton { glyph: "right"; glyphSize: 24; tip: App.t("Forward"); enabled: Nav.canGoForward; onClicked: Nav.forward() }
    }
    SearchField { id: field; anchors.centerIn: parent; width: Math.min(520, root.width - 2 * Math.max(leading.width, trailing.width) - 80) }
    property alias themes: themes
    Row {
        id: trailing
        anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
        spacing: 8
        IconButton {
            id: themeButton
            glyph: "sparkle"
            glyphSize: 22
            tip: App.t("Theme")
            onClicked: themes.opened ? themes.close() : themes.open()
            // The small star is in the colour of the theme.
            Icon { anchors.centerIn: parent; name: "sparkle-small"; size: themeButton.glyphSize; color: Theme.accent; scale: themeButton.pressed ? 0.92 : 1 }
            ThemePopup { id: themes; x: themeButton.width - width; y: themeButton.height + 8 }
        }
        PillButton { visible: !App.signedIn; active: true; text: App.t("Sign in"); onClicked: App.signIn() }
        IconButton {
            glyph: App.signedIn ? "" : "more"
            tip: App.t(App.signedIn ? "Account" : "More actions")
            onClicked: menu.popup(this, width - menu.width, height + 6)
            Artwork { visible: App.signedIn; anchors.centerIn: parent; width: 32; height: 32; radius: 50; placeholder: "person"; url: App.account.avatar ?? "" }
            AccountMenu { id: menu; onSettingsRequested: root.settingsRequested() }
        }
    }
}
