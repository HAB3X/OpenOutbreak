import QtQuick

// A mod in the list: its picture, name and what it is, and whether it is on. Left and right turn it on and off, using it opens its own page.
Stop {
    id: root
    property var entry
    readonly property bool sets: true
    readonly property real side: (App.low ? 2.4 : 3.2) * App.em
    readonly property string line: [entry.words, entry.hidden].filter(part => part).join(" \u00b7 ")
    signal changed(int by)
    name: entry.name
    mark: entry.id
    action: "Open"
    width: parent ? parent.width : 0
    implicitHeight: Math.max(side, words.implicitHeight) + (App.low ? 0.6 : 1.1) * App.em
    Accessible.name: name + ": " + (entry.on ? "On" : "Off") + ", " + line
    Accessible.description: action
    Keys.onLeftPressed: changed(-1)
    Keys.onRightPressed: changed(1)
    onChanged: { App.launcher.turnMod(entry.id); Accessible.announce(entry.on ? "On" : "Off") }
    onUsed: App.launcher.openMod(entry.id)

    Rectangle {
        anchors { fill: parent; leftMargin: -0.8 * App.em; rightMargin: -0.8 * App.em }
        radius: 0.17 * App.em
        color: App.chosenGround
        border { width: Math.max(2, 0.12 * App.em); color: App.text }
        visible: root.activeFocus
    }
    Image {
        id: picture
        anchors.verticalCenter: parent.verticalCenter
        width: visible ? root.side : 0
        height: root.side
        visible: source.toString() !== "" && status !== Image.Error
        source: root.entry.preview
        sourceSize: Qt.size(256, 256)
        asynchronous: true
        smooth: true
        opacity: root.entry.on ? 1 : 0.45
    }
    Column {
        id: words
        anchors { left: picture.right; leftMargin: picture.visible ? 0.9 * App.em : 0; right: turn.left; rightMargin: 0.8 * App.em; verticalCenter: parent.verticalCenter }
        Label {
            width: parent.width
            text: root.entry.name
            color: root.entry.on ? App.text : App.unchosen
            elide: Text.ElideMiddle
            wrapMode: Text.NoWrap
            font { pixelSize: 1.36 * App.em; weight: Font.DemiBold }
            Accessible.ignored: true
        }
        Label { width: parent.width; text: root.line; color: root.entry.on ? App.soft : App.unchosen; font.pixelSize: 1.04 * App.em; Accessible.ignored: true }
    }
    Item {
        id: turn
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        width: state.width
        height: state.height
        Row {
            id: state
            spacing: 0.5 * App.em
            Repeater {
                model: ["\u2039", root.entry.on ? "On" : "Off", "\u203a"]
                Label {
                    required property string modelData
                    text: modelData
                    font { pixelSize: 1.14 * App.em; weight: Font.DemiBold }
                    Accessible.ignored: true
                }
            }
        }
        MouseArea {
            anchors { fill: parent; margins: -0.6 * App.em }
            cursorShape: Qt.PointingHandCursor
            onClicked: { root.forceActiveFocus(Qt.MouseFocusReason); root.changed(0) }
        }
    }
}
