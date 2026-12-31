import QtQuick

// A file that is no disc image of a game that can be played.
ScreenFrame {
    title: heading + ". " + words.text
    heading: App.launcher.refusalTitle
    first: browse
    Words { id: words; text: App.launcher.refusalWords }
    Gap {}
    MainButton { id: browse; name: "Browse\u2026"; onUsed: App.discWanted() }
}
