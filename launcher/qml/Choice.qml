import QtQuick

// A line of a list: a label, the value it has, and what choosing it does. A line that does nothing cannot have the focus.
Stop {
    id: root
    property string value
    property bool sets: false              // it has a value with an arrow on either side
    property bool isText: false            // only a label and a value
    property bool isDim: false             // it is there and cannot be used
    property bool saysAction: true         // false when the label says already what is done; then only the help at the bottom does
    signal changed(int by)                 // -1 the left arrow, 1 the right one, 0 the line itself: the next value
    readonly property bool folds: label.implicitWidth + state.width + word.implicitWidth + 2.4 * App.em > width      // the value goes below
    stop: !isText
    activeFocusOnTab: stop
    enabled: stop
    width: parent ? parent.width : 0
    implicitHeight: label.implicitHeight + (folds && value ? state.height : 0) + 1.3 * App.em
    Accessible.name: [name, value].filter(part => part).join(": ")
    Accessible.description: action
    Accessible.role: isText ? Accessible.StaticText : Accessible.Button
    Accessible.focusable: !isText
    Keys.onLeftPressed: event => { if (sets) changed(-1); else event.accepted = false }
    Keys.onRightPressed: event => { if (sets) changed(1); else event.accepted = false }
    onUsed: if (sets) changed(0)

    Rectangle {
        anchors { fill: parent; leftMargin: -0.8 * App.em; rightMargin: -0.8 * App.em }
        radius: 0.17 * App.em
        color: App.chosenGround
        border { width: Math.max(2, 0.12 * App.em); color: App.text }
        visible: root.activeFocus
    }
    component Part: Text {
        color: App.text
        font { family: App.letters; pixelSize: 1.14 * App.em; weight: Font.DemiBold }
        Accessible.ignored: true
    }
    component Arrow: Part {
        property int by
        visible: root.sets
        horizontalAlignment: by < 0 ? Text.AlignLeft : Text.AlignRight
        MouseArea {
            anchors { fill: parent; margins: -0.5 * App.em }
            cursorShape: Qt.PointingHandCursor
            onClicked: { root.forceActiveFocus(Qt.MouseFocusReason); root.changed(parent.by) }
        }
    }
    Part {
        id: label
        anchors { left: parent.left; top: parent.top; topMargin: 0.65 * App.em }
        width: Math.min(implicitWidth, root.width - word.implicitWidth - App.em)
        elide: Text.ElideMiddle
        text: root.name
        color: root.isDim ? App.unchosen : root.isText && !root.value ? App.soft : App.text
        font.pixelSize: 1.36 * App.em
    }
    Row {
        id: state
        x: root.folds ? 0 : word.x - width - (word.text ? 1.4 * App.em : 0)
        y: root.folds ? label.y + label.height : label.y + label.baselineOffset - shown.baselineOffset
        Arrow { by: -1; text: "\u2039"; width: 1.3 * App.em }
        Part {
            id: shown
            text: root.value
            color: root.isDim ? App.unchosen : root.sets ? App.text : App.soft
            font.weight: root.sets ? Font.DemiBold : Font.Medium
        }
        Arrow { by: 1; text: "\u203a"; width: 1.3 * App.em }
    }
    Part {
        id: word
        anchors { right: parent.right; baseline: label.baseline }
        text: root.sets || root.isText || !root.saysAction ? "" : root.action
    }
}
