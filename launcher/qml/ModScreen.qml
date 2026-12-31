import QtQuick

// One mod, and all that can be done with it.
ScreenFrame {
    id: root
    readonly property var mod: App.launcher.mod
    isPage: true
    tellsNotice: true
    heading: mod.name ?? ""
    Words { text: [root.mod.words, root.mod.textures, root.mod.hidden].filter(part => part).join(" \u00b7 "); topPadding: 0; bottomPadding: 0.6 * App.em }
    component Row: Choice {
        property bool can
        property string which
        sets: can
        isText: !can
        onChanged: by => App.launcher.changeReplaced(which, by)
    }
    Row { name: "Replaces"; which: "person"; visible: !!root.mod.person; value: root.mod.person ?? ""; can: !!root.mod.canPerson }
    Row { name: "Outfit"; which: "rest"; visible: !!root.mod.outfit; value: root.mod.outfit ?? ""; can: !!root.mod.canRest }
    Row { name: "Person"; which: "rest"; visible: !!root.mod.other; value: root.mod.other ?? ""; can: !!root.mod.canRest }
    NameRow { name: "Name"; visible: App.device.canType; text: root.mod.name ?? ""; onEntered: text => App.launcher.renameMod(text) }
    // Both stay when there is no way up or down, so that the mark stays where it is
    Choice { name: "Move Up"; isDim: !!root.mod.first; action: isDim ? "" : "Move Up"; saysAction: false; onUsed: App.launcher.moveMod(-1) }
    Choice { name: "Move Down"; isDim: !!root.mod.last; action: isDim ? "" : "Move Down"; saysAction: false; onUsed: App.launcher.moveMod(1) }
    Choice { name: "Folder"; action: "Open"; onUsed: App.launcher.openModFolder() }
    Choice { name: "Remove"; action: "Remove"; saysAction: false; onUsed: App.launcher.removeMod() }
}
