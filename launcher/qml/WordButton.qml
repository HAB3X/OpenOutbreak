import QtQuick

// Everything else that can be done: a word with a line under it. Filled while it has the focus, as every button.
Stop {
    id: root
    property bool alignsLeft: true         // the word of a button that begins a line stands at the line's edge
    transform: Translate { x: root.alignsLeft && root.x === 0 ? -0.7 * App.em : 0 }
    implicitWidth: word.implicitWidth + 1.4 * App.em
    implicitHeight: 2.3 * App.em
    Rectangle {
        anchors.fill: parent
        radius: 0.17 * App.em
        color: App.text
        visible: root.activeFocus
    }
    Text {
        id: word
        anchors.centerIn: parent
        text: root.name
        color: root.activeFocus ? App.ground : App.text
        font { family: App.letters; pixelSize: 1.14 * App.em; weight: Font.DemiBold }
        Accessible.ignored: true
    }
    Rectangle {
        anchors { left: word.left; right: word.right; top: word.bottom; topMargin: 0.08 * App.em }
        height: Math.max(1, 0.06 * App.em)
        color: App.unchosen
        visible: !root.activeFocus
    }
}
