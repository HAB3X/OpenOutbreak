import QtQuick

ScreenFrame {
    id: root
    // The games that have been added; File 1 when there is none yet
    readonly property var files: [1, 2].filter(file => App.launcher.discs[file - 1].path)
    readonly property bool isBoth: files.length > 1
    isPage: true
    tellsNotice: true
    heading: "Settings"
    component OfGame: Column {
        id: game
        property int file
        readonly property var disc: App.launcher.discs[file - 1]
        width: parent.width
        Heading { visible: root.isBoth; text: "File\u00a0" + game.file }
        Choice {
            name: "Game Language"
            mark: "language " + game.file
            isText: game.disc.original
            sets: !isText
            value: game.disc.original ? "Unavailable in Original Mode" : game.disc.language === "japanese" ? "\u65e5\u672c\u8a9e" : "English"
            onChanged: by => {
                const japanese = game.disc.language === "japanese"
                App.launcher.file = game.file
                App.launcher.language = by < 0 || (by === 0 && japanese) ? "english" : "japanese"
            }
        }
    }
    component Shortcut: Choice {
        property int file
        name: "Desktop Shortcut"
        mark: "shortcut " + file
        action: "Create"
        onUsed: App.launcher.makeShortcut(file)
    }
    OfGame { visible: !root.isBoth; file: root.files[0] ?? 1 }
    Choice { name: "Appearance"; onUsed: App.launcher.go("appearance") }
    Choice { name: "Disc Images"; onUsed: App.launcher.go("disc images") }
    Shortcut { visible: !root.isBoth; file: root.files[0] ?? 1 }
    // The left arrow is Off, the right one On, and the line itself turns it
    Choice { sets: true; name: "Check for Updates"; value: App.updater.on ? "On" : "Off"; onChanged: by => App.updater.on = by === 0 ? !App.updater.on : by > 0 }
    Choice { name: "Troubleshooting"; onUsed: App.launcher.go("troubleshooting") }
    Choice { name: "Quit"; action: "Quit"; saysAction: false; onUsed: Qt.quit() }
    Gap { visible: root.isBoth; size: 0.9 }
    OfGame { visible: root.isBoth; file: 1 }
    Shortcut { visible: root.isBoth; file: 1 }
    Gap { visible: root.isBoth; size: 0.9 }
    OfGame { visible: root.isBoth; file: 2 }
    Shortcut { visible: root.isBoth; file: 2 }
    Choice { name: "Version " + Qt.application.version; isText: true }
}
