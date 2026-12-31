import QtQuick

ScreenFrame {
    id: root
    isPage: true
    readonly property var found: App.launcher.found
    readonly property int games: found.filter(entry => entry.isGame).length
    readonly property bool isNothing: !App.launcher.searching && games === 0
    heading: App.launcher.searching ? "Scanning\u2026" : isNothing ? "No Disc Images Found" : games === 1 ? "1 Disc Image Found" : "%1 Disc Images Found".arg(games)
    onHeadingChanged: Accessible.announce(heading)
    Words { visible: root.isNothing; text: "Searched Downloads, Documents, Desktop, Movies and Games."; topPadding: 0; bottomPadding: 1.2 * App.em }
    // The first one found of each game
    readonly property var both: [1, 2].map(file => found.find(entry => entry.file === file)).filter(entry => entry)
    MainButton { visible: root.both.length === 2; name: "Add Both"; onUsed: App.launcher.takeDiscs(root.both.map(entry => entry.path)) }
    Gap { visible: root.both.length === 2; size: 1 }
    Repeater {
        model: root.found
        Choice {
            required property var modelData
            name: modelData.name
            value: modelData.what
            isText: !modelData.isGame
            isDim: isText
            action: isText ? "" : "Select"
            onUsed: App.launcher.takeFile(modelData.path)
        }
    }
    Flow {
        visible: root.isNothing
        width: parent.width
        spacing: 1.4 * App.em
        topPadding: 0.4 * App.em
        MainButton { id: browse; name: "Browse\u2026"; onUsed: App.discWanted() }
        WordButton { name: "Scan Again"; height: browse.height; onUsed: App.launcher.scan() }
    }
}
