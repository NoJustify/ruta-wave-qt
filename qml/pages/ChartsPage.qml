import QtQuick
import RutaWave.Core

CatalogPage {
    id: root
    operation: "charts"
    args: ({ country: "" })
    failure: "Couldn't load Charts"
    readonly property var countries: [...(info?.countries ?? [])]
    Item {
        width: parent.width
        height: 50
        Caption { text: App.t("Charts"); font.pixelSize: 40; font.bold: true }
        PillButton {
            visible: root.countries.length > 0
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            glyph: "down"
            text: root.countries.find(c => c.code === root.info.country)?.name ?? App.t("Country")
            onClicked: menu.popup(this, 0, height + 4)
            PopupMenu {
                id: menu
                height: Math.min(implicitHeight, 420)
                Instantiator {
                    model: root.countries
                    MenuEntry { required property var modelData; text: modelData.name; onTriggered: root.load("charts", { country: modelData.code }) }
                    onObjectAdded: (index, object) => menu.insertItem(index, object)
                    onObjectRemoved: (index, object) => menu.removeItem(object)
                }
            }
        }
    }
    Shelves { width: parent.width; shelves: root.shelves; opacity: root.loading ? 0.5 : 1 }
    StateView { anchors.horizontalCenter: parent.horizontalCenter; empty: !!root.info && root.shelves.length === 0; emptyTitle: "No charts for this country"; emptyHint: "Pick another country above." }
}
