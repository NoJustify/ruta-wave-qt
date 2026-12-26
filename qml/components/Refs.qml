import QtQuick
import RutaWave.Core

// "Artist, Artist • Album" with links to the pages; plain `fallback` when there are none.
Row {
    id: root
    property var artists: []
    property var album: null
    property string fallback
    property int size: 13
    clip: true
    // The width with nothing cut off; implicitWidth depends on the width itself.
    readonly property real natural: metrics.advanceWidth + 2
    TextMetrics { id: metrics; font.pixelSize: root.size; text: root.parts.map(p => p.name).join("") }
    readonly property var parts: {
        const out = [];
        for (const artist of artists ?? []) {
            if (out.length) out.push({ name: ", " });
            out.push(artist);
        }
        if (!out.length && fallback) out.push({ name: fallback });
        if (album && album.name && (artists?.length ?? 0) > 0) { out.push({ name: " • " }); out.push(album); }
        return out;
    }
    Repeater {
        model: root.parts
        Caption {
            id: part
            required property var modelData
            readonly property bool isLink: !!modelData.browseId
            text: modelData.name
            font.pixelSize: root.size
            font.underline: isLink && area.containsMouse
            color: isLink && area.containsMouse ? Theme.text : Theme.textSecondary
            width: Math.min(implicitWidth, Math.max(0, root.width - x))
            MouseArea {
                id: area
                anchors.fill: parent
                enabled: part.isLink
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: Nav.open(App.route(part.modelData.browseId))
            }
        }
    }
}
