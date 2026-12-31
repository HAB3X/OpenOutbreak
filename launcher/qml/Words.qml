import QtQuick

Label {
    width: Math.min(parent.width, 32 * App.em)
    topPadding: 0.7 * App.em
    color: App.soft
    font.pixelSize: 1.22 * App.em
    lineHeight: 1.2
}
