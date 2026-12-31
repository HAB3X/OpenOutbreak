import QtQuick

// A line whose value is typed. Using it opens the field; Enter keeps what is there, Escape leaves it as it was.
Stop {
    id: root
    property string text
    signal entered(string text)
    signal closed
    property int longest: 60
    readonly property bool isOpen: field.visible
    action: isOpen ? "" : "Rename"
    width: parent ? parent.width : 0
    implicitHeight: label.implicitHeight + 1.3 * App.em
    Accessible.name: name + ": " + text
    Accessible.description: action
    onUsed: { field.text = text; field.visible = true; field.forceActiveFocus(Qt.OtherFocusReason); field.selectAll(); App.device.showKeyboard() }
    function save() { entered(field.text); close() }
    function close() { field.visible = false; root.forceActiveFocus(Qt.OtherFocusReason); closed() }

    Rectangle {
        anchors { fill: parent; leftMargin: -0.8 * App.em; rightMargin: -0.8 * App.em }
        radius: 0.17 * App.em
        color: App.chosenGround
        border { width: Math.max(2, 0.12 * App.em); color: App.text }
        visible: root.activeFocus || root.isOpen
    }
    Label { id: label; y: 0.65 * App.em; text: root.name; font { pixelSize: 1.36 * App.em; weight: Font.DemiBold } Accessible.ignored: true }
    Label {
        visible: !root.isOpen
        anchors { right: parent.right; baseline: label.baseline }
        text: root.action
        font { pixelSize: 1.14 * App.em; weight: Font.DemiBold }
        Accessible.ignored: true
    }
    TextInput {
        id: field
        property bool stop: true                 // it holds the focus: the page must not take it back
        property string mark: root.mark
        property string action: "Save"
        function used() { root.save() }
        visible: false
        anchors { right: parent.right; left: label.right; leftMargin: 1.4 * App.em; baseline: label.baseline }
        horizontalAlignment: TextInput.AlignRight
        color: App.text
        selectionColor: App.text
        selectedTextColor: App.ground
        font { family: App.letters; pixelSize: 1.22 * App.em; weight: Font.Medium }
        maximumLength: root.longest
        clip: true
        Accessible.name: root.name
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                if (event.key === Qt.Key_Escape)
                    root.close()
                else
                    root.save()
                event.accepted = true
            }
        }
        onActiveFocusChanged: if (!activeFocus && visible) { visible = false; root.closed() }
    }
}
