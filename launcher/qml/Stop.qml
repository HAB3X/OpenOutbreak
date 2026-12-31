import QtQuick

// Anything that can have the focus and does something. The mouse, the keys and a controller all end in used().
Item {
    id: root
    signal used
    property bool stop: true               // Device.move looks for this
    property string name
    property string mark: name             // by which it is found again when its name has changed
    property string action                 // what the key does here, for the help at the bottom
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.focusable: true
    Accessible.onPressAction: used()

    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) used() }
    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) used() }
    Keys.onSpacePressed: event => { if (!event.isAutoRepeat) used() }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        // Only a mouse that moves takes the focus; one that lies under a new screen does not
        property point last: Qt.point(-1, -1)
        onPositionChanged: mouse => {
            const now = mapToGlobal(mouse.x, mouse.y)
            if (last.x >= 0 && (now.x !== last.x || now.y !== last.y))
                root.forceActiveFocus(Qt.MouseFocusReason)
            last = now
        }
        onClicked: { root.forceActiveFocus(Qt.MouseFocusReason); root.used() }
    }
}
