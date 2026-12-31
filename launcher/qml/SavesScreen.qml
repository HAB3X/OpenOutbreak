import QtQuick

ScreenFrame {
    id: root
    isPage: true
    tellsNotice: true
    heading: "Saves"
    Choice {
        name: "Profile"
        value: App.launcher.profile
        sets: App.launcher.profileCount > 1
        isText: !sets
        onChanged: by => App.launcher.changeProfile(by)
    }
    // Takes the place of the three buttons while a name is typed
    NameRow {
        id: naming
        name: "Name"
        longest: 24
        visible: false
        text: App.launcher.profile
        function begin() { visible = true; used() }
        onEntered: text => App.launcher.renameProfile(text)
        onClosed: { visible = false; if (!App.device.focus("Rename")) App.device.move(0, 1) }
    }
    Flow {
        width: parent.width
        spacing: 1.2 * App.em
        visible: !naming.visible
        WordButton { name: "New"; onUsed: if (App.launcher.newProfile()) naming.begin() }
        WordButton { name: "Rename"; onUsed: naming.begin() }
        WordButton { name: "Delete"; visible: App.launcher.profileCount > 1; onUsed: App.launcher.deleteProfile() }
    }
    Gap { size: 0.9 }
    Repeater {
        model: App.launcher.saves
        Choice {
            required property var modelData
            name: modelData.name
            isText: !modelData.there
            value: modelData.there ? modelData.words : "No Save Data"
            action: modelData.there ? "Back Up" : ""
            onUsed: App.launcher.backUp(modelData.file)
        }
    }
    Choice { name: "PCSX2 Memory Card"; action: "Import\u2026"; onUsed: App.cardWanted() }
    Choice { name: "Save Folder"; action: "Open"; onUsed: App.launcher.openSavesFolder() }
    Gap { size: 0.9; visible: backUps.count > 0 }
    Heading { visible: backUps.count > 0; text: "Backups" }
    Repeater {
        id: backUps
        model: App.launcher.backUps
        Choice {
            required property var modelData
            name: modelData.words
            value: modelData.kind
            mark: modelData.file + " " + modelData.when.toISOString()
            action: "Restore"
            onUsed: App.launcher.putBack(modelData.file, modelData.when)
        }
    }
}
