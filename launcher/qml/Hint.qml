import QtQuick

// A key or two and what they do, at the bottom of the screen. It is a button for the mouse and for a screen reader; the keys themselves
// need no way to it, so it never has the focus.
Row {
    id: root
    property var keys                      // of [name, function]
    property string word
    readonly property bool isOne: keys.length === 1
    spacing: 0.45 * App.em
    Accessible.role: isOne ? Accessible.Button : Accessible.StaticText
    Accessible.name: word
    Accessible.ignored: !isOne
    Accessible.onPressAction: keys[0][1]()
    component Press: MouseArea {
        property int which: 0
        cursorShape: Qt.PointingHandCursor
        onClicked: root.keys[which][1]()
    }
    Repeater {
        model: root.keys
        KeyName {
            required property var modelData
            required property int index
            text: modelData[0]
            Press { anchors { fill: parent; margins: -0.4 * App.em; rightMargin: root.isOne ? -0.4 * App.em : 0 } which: parent.index }
        }
    }
    Label {
        text: root.word
        color: App.soft
        anchors.verticalCenter: parent.verticalCenter
        Accessible.ignored: true
        Press { anchors { fill: parent; margins: -0.4 * App.em } enabled: root.isOne }
    }
}
