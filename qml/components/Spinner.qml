import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property real size: 28
    implicitWidth: size
    implicitHeight: size
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Theme.text; strokeWidth: Math.max(2, root.size / 11); fillColor: "transparent"; capStyle: ShapePath.RoundCap
            PathAngleArc { centerX: root.size / 2; centerY: root.size / 2; radiusX: root.size / 2 - 2; radiusY: radiusX; startAngle: 0; sweepAngle: 260 }
        }
        RotationAnimation on rotation { from: 0; to: 360; duration: 900; loops: Animation.Infinite; running: root.visible && (root.Window.window?.visible ?? false) }
    }
}
