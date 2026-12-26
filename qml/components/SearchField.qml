import QtQuick
import QtQuick.Controls.Basic
import RutaWave.Core

// Search with suggestions: finished queries first, then direct results.
Field {
    id: root
    property var rows: []
    property int picked: -1
    implicitHeight: 42
    glyph: "search"
    placeholderText: App.t("Search songs, albums, artists")

    function submit(query) {
        const clean = query.trim();
        if (!clean) return;
        text = clean;
        done();
        Nav.open({ page: "search", query: clean });
    }
    function done() { wait.stop(); suggest.cancel(); popup.close(); focus = false }
    function choose(row) { if (row.query !== undefined) submit(row.query); else { done(); Nav.activate(row.item) } }
    onTextEdited: { picked = -1; wait.restart() }
    onActiveFocusChanged: if (activeFocus) { selectAll(); wait.restart() } else popup.close()
    onAccepted: picked >= 0 && picked < rows.length ? choose(rows[picked]) : submit(text)
    Keys.onDownPressed: if (rows.length) { popup.open(); picked = (picked + 1) % rows.length }
    Keys.onUpPressed: if (rows.length) picked = picked <= 0 ? rows.length - 1 : picked - 1
    Keys.onEscapePressed: done()

    Timer { id: wait; interval: 180; onTriggered: suggest.run("suggest", { query: root.text }) }
    ApiRequest {
        id: suggest
        onDone: data => {
            if (!root.activeFocus) return;
            root.rows = [...(data.queries ?? []).map(q => ({ query: typeof q === "string" ? q : q.text, recent: q.recent ?? false })), ...(data.items ?? []).map(i => ({ item: i }))];
            root.picked = -1;
            root.rows.length ? popup.open() : popup.close();
        }
    }
    Popup {
        id: popup
        y: root.height + 6
        width: root.width
        padding: 8
        focus: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Rectangle { radius: 14; color: Theme.popup; border.color: Theme.stroke }
        contentItem: Column {
            Repeater {
                model: root.rows
                Rectangle {
                    id: row
                    required property var modelData
                    required property int index
                    width: parent.width
                    height: modelData.item ? 52 : 36
                    radius: 8
                    color: index === root.picked || area.containsMouse ? Theme.hover : "transparent"
                    Icon { visible: !row.modelData.item; name: row.modelData.recent ? "history" : "search"; size: 16; x: 10; color: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                    Artwork { visible: !!row.modelData.item; x: 6; width: 40; height: 40; anchors.verticalCenter: parent.verticalCenter; url: row.modelData.item?.thumb ?? ""; radius: row.modelData.item?.kind === "artist" ? 50 : 8 }
                    Column {
                        anchors { left: parent.left; leftMargin: row.modelData.item ? 58 : 38; right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        Caption { width: parent.width; text: row.modelData.item ? row.modelData.item.title : row.modelData.query }
                        Caption { width: parent.width; visible: !!row.modelData.item; text: row.modelData.item?.subtitle ?? ""; font.pixelSize: 12; color: Theme.textSecondary }
                    }
                    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.choose(row.modelData) }
                }
            }
        }
    }
}
