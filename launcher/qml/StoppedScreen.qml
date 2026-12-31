import QtQuick

// The game did not start, or ended by itself.
ScreenFrame {
    id: root
    readonly property bool discIsBad: ["different", "unreadable"].includes(App.launcher.discs[App.launcher.file - 1].state)
    title: [heading, words.text].filter(part => part).join(". ")
    heading: App.launcher.happened
    first: again
    Words { id: words; visible: text !== ""; text: App.launcher.reason || (root.discIsBad ? "The disc image is damaged." : "") }
    Gap {}
    Flow {
        width: parent.width
        spacing: 1.4 * App.em
        MainButton { id: again; name: "Try Again"; onUsed: App.launcher.playAgain() }
        WordButton { visible: root.discIsBad; name: "Browse\u2026"; height: again.height; onUsed: App.discWanted() }
        WordButton { name: "View Report"; height: again.height; onUsed: { App.landing = "Save Report"; App.launcher.go("troubleshooting") } }
    }
}
