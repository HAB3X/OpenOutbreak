import QtQuick

Text {
    color: App.text
    font.family: App.letters
    font.pixelSize: App.em
    font.weight: Font.Medium
    wrapMode: Text.Wrap
    textFormat: Text.PlainText
    Accessible.role: Accessible.StaticText
    Accessible.name: text
}
