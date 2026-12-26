import QtQuick
import QtQuick.Controls.Basic
import RutaWave.Core

PopupMenu {
    id: root
    signal settingsRequested()
    implicitWidth: 280
    MenuEntry { enabled: false; visible: App.signedIn; text: [App.account.name, App.account.handle].filter(Boolean).join(" · ") || App.t("Account") }
    Instantiator {
        model: App.channels.length > 1 ? App.channels : []
        MenuEntry { required property var modelData; text: (modelData.pageId === App.pageId ? "✓ " : "    ") + modelData.name; onTriggered: App.selectChannel(modelData.pageId) }
        onObjectAdded: (index, object) => root.insertItem(1 + index, object)
        onObjectRemoved: (index, object) => root.removeItem(object)
    }
    MenuEntry { visible: !App.signedIn; text: App.t("Sign in"); onTriggered: App.signIn() }
    MenuEntry { text: App.t("Settings…"); onTriggered: root.settingsRequested() }
    MenuEntry { visible: App.signedIn; text: App.t("Sign out"); onTriggered: App.signOut() }
}
