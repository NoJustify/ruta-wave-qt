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
    readonly property WheelScroll wheel: WheelScroll { view: root }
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
