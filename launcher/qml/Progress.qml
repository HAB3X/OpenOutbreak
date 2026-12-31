import QtQuick

// How far something is that takes a while: words, and a line that fills.
Item {
    id: root
    property string words
    property double part                   // 0 to 1
    implicitHeight: label.height + bar.height + 1.6 * App.em
    Label {
        id: label
        text: root.words
        font { pixelSize: 1.36 * App.em; weight: Font.DemiBold }
        Accessible.name: root.part > 0 && root.part < 1 ? "%1 %2%".arg(text).arg(Math.floor(100 * root.part)) : text
        onVisibleChanged: if (visible) Accessible.announce(text)
    }
    Rectangle {
        id: bar
        anchors { top: label.bottom; topMargin: 0.5 * App.em }
        width: root.width
        height: 0.28 * App.em
        radius: height / 2
        color: App.chosenGround
        Rectangle {
            width: Math.max(parent.height, parent.width * root.part)
            height: parent.height
            radius: parent.radius
            color: App.text
        }
    }
}
