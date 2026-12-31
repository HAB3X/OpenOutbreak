import QtQuick

// The name of a key or a button in a small frame; round for a controller's letters.
Rectangle {
    property alias text: label.text
    property color ink: App.text
    implicitWidth: Math.max(label.implicitWidth + 0.8 * App.em, implicitHeight)
    implicitHeight: 1.4 * App.em
    radius: App.device && App.device.isController && text.length === 1 ? height / 2 : 0.18 * App.em
    color: "transparent"
    border { width: 1; color: ink }
    Text {
        id: label
        anchors.centerIn: parent
        color: parent.ink
        font { family: App.letters; pixelSize: App.em; weight: Font.DemiBold }
        Accessible.ignored: true
    }
}
