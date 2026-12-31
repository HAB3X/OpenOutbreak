import QtQuick

// A newer version, on the first page: what can be done now, in one line.
Flow {
    id: root
    readonly property var updater: App.updater
    readonly property string now: updater.state
    readonly property bool isWorking: now === "loading" || now === "installing"
    visible: now !== ""
    width: parent.width
    spacing: 1.2 * App.em
    bottomPadding: 0.4 * App.em
    Progress {
        visible: root.isWorking
        width: Math.min(root.width, 16 * App.em)
        words: root.now === "installing" ? "Installing\u2026" : "Downloading\u2026"
        part: root.now === "installing" ? 1 : root.updater.part
    }
    Label {
        visible: root.now === "failed"
        height: 2.3 * App.em
        verticalAlignment: Text.AlignVCenter
        text: "Couldn\u2019t Update OpenOutbreak."
        color: App.warning
        font.pixelSize: 1.22 * App.em
        onVisibleChanged: if (visible) Accessible.announce(text)
    }
    WordButton { visible: root.now === "found"; name: "Update to " + root.updater.version; mark: "update"; onUsed: root.updater.update() }
    WordButton { visible: root.now === "ready"; name: "Restart to Update"; mark: "update"; onUsed: root.updater.restart() }
    WordButton { visible: root.now === "failed"; name: "Open Download Page"; mark: "update"; onUsed: root.updater.openPage() }
    WordButton { visible: root.now === "loading"; name: "Cancel"; mark: "update"; onUsed: root.updater.stop() }
    WordButton { visible: root.now === "found" && root.updater.notes !== ""; name: "What\u2019s New"; onUsed: App.launcher.go("update") }
    WordButton { visible: ["found", "ready", "failed"].includes(root.now); name: "Later"; onUsed: root.updater.later() }
}
