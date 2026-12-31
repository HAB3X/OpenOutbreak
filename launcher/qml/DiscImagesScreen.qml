import QtQuick

ScreenFrame {
    isPage: true
    heading: "Disc Images"
    readonly property var stateWords: ({ whole: "Verified", different: "Disc Image Modified", unreadable: "Disc Image Unreadable", reading: "Verifying\u2026" })
    Repeater {
        model: App.launcher.discs
        FileRow {
            required property var modelData
            required property int index
            readonly property bool canBeChecked: modelData.state !== "reading"
            name: "File\u00a0" + (index + 1)
            value: !modelData.path ? "Not Added" : !modelData.there ? "Disc Image Missing" : stateWords[modelData.state] ?? "Not Verified"
            actions: [...(modelData.there && modelData.path && canBeChecked ? [["Verify", () => App.launcher.checkAgain(index + 1)]] : []), ["Browse\u2026", App.discWanted]]
        }
    }
    Choice { name: "Scan for Games"; action: "Scan"; saysAction: false; onUsed: App.launcher.scan() }
}
