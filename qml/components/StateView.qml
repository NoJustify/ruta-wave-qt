import QtQuick
import RutaWave.Core

// Loading, failure or emptiness of a page, in the middle of it.
Column {
    id: root
    property bool loading: false
    property string error
    property string failure   // untranslated "Couldn't load …"
    property string emptyTitle
    property string emptyHint
    property bool empty: false
    signal retry()
    visible: loading || error !== "" || empty
    spacing: 12
    width: Math.min(420, parent?.width ?? 420)

    Spinner { visible: root.loading; anchors.horizontalCenter: parent.horizontalCenter }
    Icon { visible: !root.loading && root.error === "offline"; name: "offline"; size: 40; color: Theme.textSecondary; anchors.horizontalCenter: parent.horizontalCenter }
    Caption {
        visible: !root.loading
        width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
        font.pixelSize: 18; font.weight: Font.DemiBold
        text: root.error === "" ? App.t(root.emptyTitle) : root.error === "offline" ? App.t("You're offline") : root.error === "notAvailable" ? App.t("Unavailable") : App.t(root.failure)
    }
    Caption {
        visible: !root.loading && text !== ""
        width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
        color: Theme.textSecondary
        text: root.error !== "" ? (root.error === "notAvailable" ? "" : App.t("Check your connection and try again")) : App.t(root.emptyHint)
    }
    PillButton { visible: !root.loading && root.error !== "" && root.error !== "notAvailable"; anchors.horizontalCenter: parent.horizontalCenter; text: App.t("Retry"); active: true; onClicked: root.retry() }
}
