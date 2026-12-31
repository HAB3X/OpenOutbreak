import QtQuick

// The chief thing to do on a screen. Filled only while it has the focus, and then it names the key that does it.
Stop {
    id: root
    readonly property real around: (App.tight ? 1.6 : 2.6) * App.em       // so that a question's two buttons share a line in a small window
    readonly property bool hasRoom: word.implicitWidth + key.implicitWidth + around + 0.8 * App.em < App.windowWidth - 2 * App.edge
    implicitWidth: word.implicitWidth + (hasRoom ? key.implicitWidth + 0.8 * App.em : 0) + around
    implicitHeight: 2.8 * App.em
    Rectangle {
        anchors.fill: parent
        radius: 0.17 * App.em
        color: root.activeFocus ? App.text : Qt.alpha(App.ground, 0.6)
        border { width: Math.max(1, 0.08 * App.em); color: root.activeFocus ? App.text : App.unchosen }
    }
    Rectangle {
        anchors { fill: parent; margins: -0.32 * App.em }
        radius: 0.4 * App.em
        color: "transparent"
        border { width: Math.max(2, 0.12 * App.em); color: App.text }
        visible: root.activeFocus
    }
    Row {
        anchors.centerIn: parent
        spacing: 0.8 * App.em
        Text {
            id: word
            text: root.name
            color: root.activeFocus ? App.ground : App.text
            font { family: App.letters; pixelSize: 1.32 * App.em; weight: Font.Bold }
            Accessible.ignored: true
        }
        KeyName {
            id: key
            anchors.verticalCenter: parent.verticalCenter
            visible: root.activeFocus && root.hasRoom
            text: App.device.use
            ink: App.ground
        }
    }
}
