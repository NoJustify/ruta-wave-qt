import QtQuick

// The wheel for a list, moving the way a browser's does: it eases in and out, and a new notch bends the motion
// under way instead of starting over. A wheel spun fast goes farther with each notch.
WheelHandler {
    id: root
    required property Flickable view
    signal scrolled()
    parent: view // over the whole list, its margins too
    target: null
    orientation: Qt.Vertical
    // Qt on Wayland can call a mouse a touchpad, so both come here and are told apart by the phase: only a finger has one.
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad

    property real goal: 0
    property real place: 0 // where the motion put the list last
    property real speed: 0
    property real boost: 1
    property double last: 0
    property bool down: true

    function clamped(y) {
        const top = view.originY - view.topMargin;
        return Math.max(top, Math.min(y, Math.max(top, view.originY + view.contentHeight + view.bottomMargin - view.height)));
    }

    // A critically damped spring towards the goal: no jump in speed and no overshoot.
    readonly property FrameAnimation motion: FrameAnimation {
        onTriggered: {
            // Something else moved the list: a drag, the scroll bar, a jump to the current row.
            if (Math.abs(root.view.contentY - root.place) > 1) { stop(); return; }
            const stiffness = 16;
            let left = Math.min(frameTime, 0.05);
            while (left > 0) {
                const step = Math.min(left, 0.008);
                left -= step;
                root.speed += (stiffness * stiffness * (root.goal - root.place) - 2 * stiffness * root.speed) * step;
                root.place += root.speed * step;
            }
            const done = Math.abs(root.goal - root.place) < 0.5 && Math.abs(root.speed) < 8;
            root.place = root.clamped(done ? root.goal : root.place);
            root.view.contentY = root.place;
            if (done) stop();
        }
    }

    onWheel: event => {
        // The list follows a finger as it is. The handler has to do that itself: an event it turns down does not
        // reach the list. A fine wheel sends parts of a notch and still belongs below.
        if (event.phase !== Qt.NoScrollPhase) {
            motion.stop();
            view.contentY = clamped(view.contentY - (event.pixelDelta.y || event.angleDelta.y / 8));
            scrolled();
            return;
        }
        if (event.angleDelta.y === 0)
            return;
        const notches = event.angleDelta.y / 120;
        const now = Date.now();
        const spun = now - last < 120 && down === notches < 0;
        boost = spun ? Math.min(3, boost + Math.abs(notches) / 12) : 1;
        last = now;
        // Turning back starts from where the list is, not from where it was still heading.
        const onward = motion.running && down === notches < 0;
        if (!motion.running) {
            place = view.contentY;
            speed = 0;
        }
        down = notches < 0;
        // A free-spinning wheel sends hundreds of notches: never aim so far that the list goes on long after it stops.
        const ahead = view.height * 2;
        const aim = (onward ? goal : place) - notches * 150 * boost;
        goal = clamped(Math.max(place - ahead, Math.min(place + ahead, aim)));
        motion.start();
        scrolled();
    }
}
