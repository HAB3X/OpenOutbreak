import QtQuick

// The name of a game, as large as nothing else.
Label {
    property real size: (App.tight ? 3.3 : 7.2) * App.em
    font { pixelSize: size; weight: Font.DemiBold; letterSpacing: -0.012 * size }
    lineHeight: 0.9
    wrapMode: Text.NoWrap
}
