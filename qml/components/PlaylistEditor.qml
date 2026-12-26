import QtQuick
import QtQuick.Controls.Basic

Sheet {
    id: root
    property string name
    property string about
    property string privacy: "PRIVATE"
    property string action
    signal accepted(string name, string about, string privacy)
    property bool picked: false
    onAboutToShow: { nameField.text = name; aboutField.text = about; tabs.current = privacy || "PRIVATE"; picked = false; nameField.forceActiveFocus() }
    // An unknown privacy that the user did not touch stays as it is.
    function submit() { if (nameField.text.trim()) { accepted(nameField.text, aboutField.text, privacy === "" && !picked ? "" : tabs.current); close() } }
    Field { id: nameField; width: parent.width; placeholderText: App.t("Title"); maximumLength: 150; onAccepted: root.submit() }
    Field { id: aboutField; width: parent.width; placeholderText: App.t("Description (optional)"); onAccepted: root.submit() }
    Tabs {
        id: tabs
        model: [{ key: "PRIVATE", title: App.t("Private") }, { key: "UNLISTED", title: App.t("Unlisted") }, { key: "PUBLIC", title: App.t("Public") }]
        onPicked: key => { current = key; root.picked = true }
    }
    Row {
        anchors.right: parent.right
        spacing: 10
        PillButton { text: App.t("Cancel"); onClicked: root.close() }
        PillButton { text: root.action; active: true; enabled: nameField.text.trim() !== ""; onClicked: root.submit() }
    }
}
