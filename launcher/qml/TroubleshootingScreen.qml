import QtQuick

ScreenFrame {
    id: root
    readonly property var files: [1, 2].filter(file => App.launcher.discs[file - 1].there)
    readonly property bool isBoth: files.length > 1
    readonly property bool hasReport: App.launcher.summary !== ""
    isPage: true
    tellsNotice: true
    heading: "Troubleshooting"
    Repeater {
        model: root.files
        Choice {
            required property int modelData
            name: root.isBoth ? "Run File\u00a0" + modelData + " in Original Mode" : "Run in Original Mode"
            action: "Run"
            saysAction: false
            onUsed: { App.launcher.file = modelData; App.launcher.play(true) }
        }
    }
    // With two, the page of disc images has a button for each
    Choice { name: root.isBoth ? "Verify Disc Images" : "Verify Disc Image"; action: "Verify"; saysAction: false; onUsed: root.isBoth ? App.launcher.go("disc images") : App.launcher.checkAgain(root.files[0] ?? 1) }
    Choice { visible: hasReport; name: "Save Report"; action: "Save"; saysAction: false; onUsed: App.launcher.saveReport() }
    Choice { visible: hasReport; name: "Copy Report"; action: "Copy"; saysAction: false; onUsed: App.launcher.copyReport() }
    Gap { visible: hasReport; size: 0.9 }
    Heading { visible: hasReport; text: "Report Details" }
    Label { visible: hasReport; width: parent.width; text: App.launcher.summary; color: App.soft; font.weight: Font.Normal }
}
