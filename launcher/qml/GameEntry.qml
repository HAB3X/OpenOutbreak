import QtQuick

// One of the two games on the first page: its name, what is wrong with its disc image, and Play. The one that had the focus last is the game that everything else is about.
Column {
    id: root
    property int file
    readonly property alias play: play
    readonly property var disc: App.launcher.discs[file - 1]
    // One word when something is wrong with the disc image
    readonly property string fault: !disc.path ? "" : !disc.there ? "Disc Image Missing" : ({ different: "Disc Image Modified", unreadable: "Disc Image Unreadable" })[disc.state] ?? ""
    readonly property string gameName: "File\u00a0" + file
    signal turned
    width: parent.width
    // Passing over a game whose disc image is not there leaves the other one chosen
    function choose() {
        if (disc.there)
            App.launcher.file = file
    }

    FileName { text: root.gameName; color: App.launcher.file === root.file ? App.text : App.unchosen; TapHandler { onTapped: play.forceActiveFocus(Qt.MouseFocusReason) } }
    Label { visible: text !== ""; text: root.fault; color: App.warning; font.pixelSize: 1.22 * App.em; topPadding: 0.3 * App.em }
    Gap { size: 0.7 }
    Flow {
        width: parent.width
        spacing: 1.4 * App.em
        MainButton {
            id: play
            mark: "play " + root.file
            name: root.disc.there ? "Play" : root.disc.path ? "Browse\u2026" : "Add Disc\u2026"
            Accessible.name: name + ", " + root.gameName
            onActiveFocusChanged: if (activeFocus) root.choose()
            onUsed: { root.choose(); root.disc.there ? App.launcher.play(false) : App.discWanted() }
        }
        WordButton {
            mark: "original " + root.file
            visible: root.disc.there
            name: "Original Mode: " + (root.disc.original ? "On" : "Off")
            height: play.height
            Accessible.name: name + ", " + root.gameName
            Accessible.role: Accessible.CheckBox
            Accessible.checkable: true
            Accessible.checked: root.disc.original
            onActiveFocusChanged: if (activeFocus) root.choose()
            onUsed: { root.choose(); root.turned() }
        }
    }
}
