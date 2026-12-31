import QtQuick

ScreenFrame {
    id: root
    title: "OpenOutbreak"
    first: (App.launcher.file === 2 ? two : one).play
    isPlace: false
    hints: [{ keys: [["\u2191", () => App.device.move(0, -1)], ["\u2193", () => App.device.move(0, 1)]], word: "Move" },
            { keys: [[App.device.original, turn]], word: "Original Mode" }]
    // Of the game that has the focus, or had it last
    function turn() {
        if (!App.launcher.discs[App.launcher.file - 1].there)
            return
        App.launcher.original = !App.launcher.original
        Accessible.announce("Original Mode: " + (App.launcher.original ? "On" : "Off"))
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_O && !event.isAutoRepeat) {
            turn()
            event.accepted = true
        }
    }

    Label { text: "Biohazard Outbreak"; font { pixelSize: 1.22 * App.em; weight: Font.DemiBold } }
    GameEntry { id: one; file: 1; onTurned: root.turn() }
    Gap { size: 1 }
    GameEntry { id: two; file: 2; onTurned: root.turn() }
    Gap { size: App.tight ? 0.9 : 1.8 }
    Adding { visible: App.launcher.adding; width: Math.min(parent.width, 20 * App.em) }
    Words { id: notice; visible: text !== ""; text: App.launcher.notice; topPadding: 0; bottomPadding: 0.8 * App.em; color: App.warning; onTextChanged: if (notice.text) Accessible.announce(notice.text) }
    UpdateLine {}
    Flow {
        width: parent.width
        spacing: 1.2 * App.em
        WordButton { name: "Saves"; onUsed: App.launcher.go("saves") }
        // The next one; while there is only one, the page where more are made
        WordButton { name: "Profile: " + App.launcher.profile; mark: "profile"; onUsed: App.launcher.profileCount > 1 ? App.launcher.changeProfile(1) : App.launcher.go("saves") }
        WordButton { name: "Mods"; visible: App.launcher.hasMods; onUsed: App.launcher.go("mods") }
        WordButton { name: "Settings"; onUsed: App.launcher.go("settings") }
    }
}
