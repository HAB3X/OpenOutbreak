import QtQuick

Label {
    property real size: (App.tight ? 2.5 : 4.4) * App.em
    width: parent.width
    font { pixelSize: size; weight: Font.DemiBold; letterSpacing: -0.012 * size }
    lineHeight: 0.8             // this font leaves much room between lines
    Accessible.role: Accessible.Heading
}
