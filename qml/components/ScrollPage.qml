import QtQuick
import QtQuick.Controls.Basic

// A scrolling page: content sits in a centred column; `nearEnd` asks for the next portion.
Flickable {
    id: root
    default property alias content: column.data
    property alias spacing: column.spacing
    property real topInset: 24
    readonly property real columnWidth: column.width
    property Component footer
    signal nearEnd()
    contentWidth: width
    contentHeight: column.height + topInset + foot.height + 48
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    onContentYChanged: if (contentY + height > contentHeight - 900) nearEnd()
    onContentHeightChanged: if (contentHeight > 0 && contentHeight < height + 400) nearEnd()
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    WheelHandler {
        // Flickable's own wheel handling glides; a list should follow the wheel.
        target: null
        orientation: Qt.Vertical
        acceptedDevices: PointerDevice.Mouse
        onWheel: event => {
            scroll.stop();
            const goal = (scroll.goal >= 0 && scroll.recent ? scroll.goal : root.contentY) - event.angleDelta.y * 1.1;
            scroll.goal = Math.max(0, Math.min(Math.max(0, root.contentHeight - root.height), goal));
            scroll.to = scroll.goal;
            scroll.recent = true;
            scroll.start();
        }
    }
    NumberAnimation {
        id: scroll
        property real goal: -1
        property bool recent: false
        target: root; property: "contentY"; duration: 140; easing.type: Easing.OutCubic
        onFinished: recent = false
    }
    Column {
        id: column
        y: root.topInset
        width: Math.min(Theme.contentWidth, root.width) - 2 * Theme.margin
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 40
    }
    Loader {
        id: foot
        anchors { top: column.bottom; left: column.left; right: column.right }
        height: item?.visible ? item.height : 0
        sourceComponent: root.footer
    }
}
