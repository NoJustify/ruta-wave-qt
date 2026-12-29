import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

PlasmoidItem {
    id: root
    Rutawave { id: player; watching: root.expanded || Plasmoid.formFactor === PlasmaCore.Types.Planar }

    Plasmoid.icon: "rutawave-symbolic"
    toolTipMainText: player.title || "RutaWave"
    toolTipSubText: player.artist
    switchWidth: 200
    switchHeight: 200
    compactRepresentation: CompactView {
        app: player
        horizontal: Plasmoid.formFactor === PlasmaCore.Types.Horizontal
        vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
        open: root.expanded
        onToggled: on => root.expanded = on
    }
    fullRepresentation: FullView { app: player }
}
