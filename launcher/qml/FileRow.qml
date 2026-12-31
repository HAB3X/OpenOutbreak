import QtQuick

// A game's disc image: its state, and what can be done with it.
Item {
    id: root
    property string name
    property string value
    property alias actions: buttons.model        // of [word, function]
    width: parent ? parent.width : 0
    implicitHeight: row.height + (folds ? label.implicitHeight : 0) + 0.7 * App.em
    readonly property bool folds: label.implicitWidth + state.implicitWidth + row.implicitWidth + 2 * App.em > width
    Label {
        id: label
        y: 0.35 * App.em + (root.folds ? 0 : (row.height - height) / 2)
        text: root.name
        font { pixelSize: 1.36 * App.em; weight: Font.DemiBold }
        Accessible.name: root.name + ": " + root.value
    }
    Label {
        id: state
        x: root.folds ? label.implicitWidth + 0.9 * App.em : row.x - implicitWidth - 0.7 * App.em
        anchors.baseline: label.baseline
        text: root.value
        color: App.soft
        font.pixelSize: 1.14 * App.em
        Accessible.ignored: true
    }
    Row {
        id: row
        anchors { right: parent.right; rightMargin: -0.6 * App.em; bottom: parent.bottom; bottomMargin: 0.35 * App.em }
        spacing: 0.2 * App.em
        Repeater {
            id: buttons
            WordButton {
                required property var modelData
                name: modelData[0]
                action: name
                alignsLeft: false
                Accessible.name: name + ", " + root.name
                onUsed: modelData[1]()
            }
        }
    }
}
