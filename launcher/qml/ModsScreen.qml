import QtQuick

ScreenFrame {
    id: root
    isPage: true
    tellsNotice: true
    heading: "Mods"
    title: App.launcher.mods.length || App.launcher.adding ? heading : "Mods. No Mods"
    Label { visible: App.launcher.original; text: "Original Mode: mods are off"; width: parent.width; color: App.warning; font.pixelSize: 1.22 * App.em; bottomPadding: 0.7 * App.em }
    Adding { visible: App.launcher.adding; width: parent.width }
    // The rows, and one that is dragged with the mouse: it goes with the mouse, the others make room, and the list changes when it is let go
    Repeater {
        id: rows
        property Item dragged
        property int place: -1
        model: App.launcher.mods
        ModRow {
            id: row
            required property var modelData
            required property int index
            entry: modelData
            z: drag.active ? 1 : 0
            transform: Translate {
                y: drag.active ? row.moved : !rows.dragged ? 0 : row.index > rows.dragged.index && row.index <= rows.place ? -rows.dragged.height
                                                              : row.index < rows.dragged.index && row.index >= rows.place ? rows.dragged.height : 0
                Behavior on y { enabled: !!rows.dragged && !drag.active && App.reading.moves; NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            }
            // Never past the first and the last row
            readonly property real moved: !drag.active ? 0 : Math.max(rows.itemAt(0).y - y, Math.min(rows.itemAt(rows.count - 1).y - y, drag.activeTranslation.y))
            onMovedChanged: {
                if (!drag.active)
                    return
                drag.isFar = drag.isFar || Math.abs(drag.activeTranslation.y) >= 4
                let place = index
                for (let i = 0; i < rows.count; i++) {
                    const middle = rows.itemAt(i).y + rows.itemAt(i).height / 2, own = y + moved + height / 2
                    if (i < index && own < middle + height / 2)
                        place = Math.min(place, i)
                    else if (i > index && own > middle - height / 2)
                        place = i
                }
                rows.place = place
            }
            DragHandler {
                id: drag
                property bool isFar                    // a quick hand can begin one without any way; that is a click
                target: null
                xAxis.enabled: false
                enabled: rows.count > 1
                cursorShape: active ? Qt.ClosedHandCursor : undefined
                onActiveChanged: {
                    if (active) {
                        isFar = false
                        rows.place = row.index
                        rows.dragged = row
                        row.forceActiveFocus(Qt.MouseFocusReason)
                    } else {
                        const place = rows.place, id = row.entry.id, was = row.index
                        rows.dragged = null
                        if (!isFar)
                            row.used()
                        else if (place !== was)
                            Qt.callLater(App.launcher.placeMod, id, place)
                    }
                }
            }
        }
    }
    Words { visible: !App.launcher.mods.length && !App.launcher.adding; text: "No Mods"; topPadding: 0; bottomPadding: 0.9 * App.em }
    Choice { name: "Add Mod"; action: "Browse\u2026"; onUsed: App.modWanted() }
    Gap { size: 0.6 }
    Label { text: "Drop a folder, ZIP, 7Z or RAR file"; color: App.soft; font.pixelSize: 1.04 * App.em; width: parent.width }
}
