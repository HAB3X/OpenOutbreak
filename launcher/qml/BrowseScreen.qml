import QtQuick

// Folders and files, for a player who holds a controller: the system's own window for this knows only mouse and keys.
ScreenFrame {
    isPage: true
    heading: ({ card: "Select Memory Card", mod: "Select Mod" })[App.launcher.wanted] ?? "Select Disc Image"
    Words { text: App.launcher.folder; topPadding: 0; bottomPadding: 0.4 * App.em }
    Repeater {
        model: App.launcher.entries
        Choice {
            required property var modelData
            name: modelData.name
            action: modelData.isThis ? "Add" : modelData.isFolder ? "Open" : "Select"
            saysAction: !modelData.isThis
            onUsed: Qt.callLater(App.launcher.open, modelData.path)
        }
    }
}
