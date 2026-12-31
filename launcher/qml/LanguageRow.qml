import QtQuick

// The language of the game's text: two choices side by side. Left and right choose. Using the row only confirms what is
// chosen: nothing else may come of it.
Stop {
    id: root
    readonly property bool isText: App.launcher.original        // the disc's text is shown then, whatever is chosen
    readonly property bool sets: !isText
    readonly property var languages: [
        { id: "english", word: "English", sign: "English Patch" },
        { id: "japanese", word: "\u65e5\u672c\u8a9e", sign: "Original" }
    ]
    property string pointed                // the one under the mouse has the frame, and Enter chooses it
    readonly property var chosen: languages.find(language => language.id === App.launcher.language) ?? languages[0]
    name: "Game Language: " + (isText ? "Unavailable in Original Mode" : chosen.word)
    stop: !isText
    enabled: stop
    activeFocusOnTab: stop
    implicitWidth: parent ? parent.width : 0
    // For the arrows in the help at the bottom, as on a line of a page
    signal changed(int by)
    onActiveFocusChanged: if (!activeFocus) pointed = ""
    onChanged: by => { pointed = ""; App.launcher.language = by < 0 ? "english" : "japanese" }
    implicitHeight: label.height + (isText ? 0 : boxes.height + 0.6 * App.em)
    Accessible.role: isText ? Accessible.StaticText : Accessible.Button
    Accessible.description: isText ? "" : chosen.sign
    onUsed: if (pointed) App.launcher.language = pointed
    Keys.onLeftPressed: changed(-1)
    Keys.onRightPressed: changed(1)

    Label { id: label; text: "Game Language"; font.weight: Font.DemiBold; Accessible.ignored: true }
    Label {
        anchors { left: label.right; leftMargin: App.em; baseline: label.baseline }
        visible: root.isText
        text: "Unavailable in Original Mode"
        color: App.soft
        Accessible.ignored: true
    }
    Row {
        id: boxes
        anchors { top: label.bottom; topMargin: 0.6 * App.em }
        visible: !root.isText
        spacing: 0.7 * App.em
        Repeater {
            model: root.languages
            Rectangle {
                id: box
                required property var modelData
                readonly property bool isChosen: modelData.id === root.chosen.id
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.word
                Accessible.checkable: true
                Accessible.checked: isChosen
                Accessible.onPressAction: App.launcher.language = modelData.id
                width: Math.max(word.implicitWidth, sign.implicitWidth) + 3.4 * App.em
                height: word.height + sign.height + 0.9 * App.em
                radius: 0.17 * App.em
                color: isChosen ? App.chosenGround : "transparent"
                border { width: isChosen ? Math.max(2, 0.12 * App.em) : 1; color: isChosen ? App.text : App.unchosen }
                Rectangle {                    // the focus, as on the main button
                    anchors { fill: parent; margins: -0.32 * App.em }
                    radius: 0.4 * App.em
                    color: "transparent"
                    border { width: Math.max(2, 0.12 * App.em); color: App.text }
                    visible: root.activeFocus && (root.pointed ? root.pointed === box.modelData.id : box.isChosen)
                }
                Rectangle {                    // filled when chosen, so that it does not hang on colour alone
                    x: 0.9 * App.em
                    anchors.verticalCenter: word.verticalCenter
                    width: 0.8 * App.em
                    height: width
                    radius: width / 2
                    color: box.isChosen ? App.text : "transparent"
                    border { width: Math.max(1, 0.09 * App.em); color: box.isChosen ? App.text : App.unchosen }
                }
                Label { id: word; x: 2.4 * App.em; y: 0.4 * App.em; text: box.modelData.word; font { pixelSize: 1.22 * App.em; weight: Font.DemiBold } Accessible.ignored: true }
                Label { id: sign; anchors { left: word.left; top: word.bottom } text: box.modelData.sign; color: App.soft; Accessible.ignored: true }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    property point last: Qt.point(-1, -1)        // as in Stop: a mouse that lies under a new screen takes nothing
                    onPositionChanged: mouse => {
                        const now = mapToGlobal(mouse.x, mouse.y)
                        if (last.x >= 0 && (now.x !== last.x || now.y !== last.y)) {
                            root.pointed = box.modelData.id
                            root.forceActiveFocus(Qt.MouseFocusReason)
                        }
                        last = now
                    }
                    onExited: root.pointed = ""
                    onClicked: { root.forceActiveFocus(Qt.MouseFocusReason); App.launcher.language = box.modelData.id }
                }
            }
        }
    }
}
