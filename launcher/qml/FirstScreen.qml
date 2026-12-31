import QtQuick

ScreenFrame {
    heading: "Add Your Game"
    first: browse
    isPlace: App.launcher.hasGames
    Words { text: "Select a disc image of Biohazard Outbreak." }
    Gap {}
    Flow {
        width: parent.width
        spacing: 1.4 * App.em
        MainButton { id: browse; name: "Browse\u2026"; onUsed: App.discWanted() }
        WordButton { name: "Scan for Games"; height: browse.height; onUsed: App.launcher.scan() }
    }
    Gap { size: 1.5 }
    Words { text: "Japanese version \u00b7 ISO or BIN/CUE"; font.pixelSize: 1.04 * App.em; topPadding: 0 }
}
