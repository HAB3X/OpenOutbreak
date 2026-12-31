import QtQuick

ScreenFrame {
    id: root
    readonly property string check: App.launcher.checkState
    readonly property bool failed: check === "different" || check === "unreadable"
    readonly property int other: 3 - App.launcher.file
    readonly property bool hasOther: App.launcher.discs[other - 1].path !== ""
    readonly property int percent: App.launcher.checkAll > 0 ? Math.floor(100 * App.launcher.checkDone / App.launcher.checkAll) : 0
    // Letters stay clear of the ring, which is beside them or above
    columnWidth: App.ringLeft > 0 ? Math.min(available, App.ringLeft - App.edge) : available
    showsName: App.ringLeft > 0
    heading: check === "different" ? "Disc Image Modified" : check === "unreadable" ? "Can\u2019t Read Disc Image" : "File\u00a0" + App.launcher.file
    first: main
    onFailedChanged: { App.device.settle(); if (failed) Accessible.announce(heading + ". " + words.text) }

    Words {
        id: words
        readonly property string whole: "Verifying\u2026 %1%".arg(root.percent)
        text: root.check === "different" ? "Only original, unmodified disc images are supported." : root.check === "unreadable" ? "Check the drive, then try again."
            : root.check === "whole" ? "Verified" : App.ringTells ? "Verifying\u2026" : whole
        Accessible.name: root.check === "reading" ? whole : text
    }
    Gap { size: 0.9 }
    LanguageRow { visible: root.check !== "unreadable" }
    Gap { size: 1.6 }
    Flow {
        width: parent.width
        spacing: 1.4 * App.em
        MainButton {
            id: main
            name: root.check === "unreadable" ? "Try Again" : root.failed ? "Play Anyway" : "Play"
            onUsed: root.check === "unreadable" ? App.launcher.checkAgain(App.launcher.file) : App.launcher.play(false)
        }
        WordButton { visible: root.failed; name: "Browse\u2026"; height: main.height; onUsed: App.discWanted() }
        MainButton { visible: !root.failed && !root.hasOther; name: "Add File\u00a0%1\u2026".arg(root.other); mark: "add other"; onUsed: App.discWanted() }
        WordButton { visible: !root.failed && root.hasOther; name: "Done"; height: main.height; onUsed: App.launcher.go("home") }
    }
}
