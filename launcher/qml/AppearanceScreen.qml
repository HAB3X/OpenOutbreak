import QtQuick

ScreenFrame {
    id: root
    readonly property var discs: App.launcher.discs
    readonly property var pictures: App.backdrop.pictures(discs[0].there, discs[1].there)
    // The film behind the pages is the chosen game's, or the only one there is
    readonly property var filmed: discs[App.launcher.file - 1].there ? discs[App.launcher.file - 1] : discs[2 - App.launcher.file]
    isPage: true
    heading: "Appearance"
    // The left arrow is Off, the right one On, and the line itself turns it
    function chosen(by, isOn) { return by === 0 ? !isOn : by > 0 }
    Choice { sets: true; name: "Text Size"; value: App.reading.letters + "%"; onChanged: by => App.reading.changeLetters(by) }
    Choice { sets: true; name: "High Contrast"; value: App.reading.isHighContrast ? "On" : "Off"; onChanged: by => App.reading.turn("contrast", chosen(by, App.reading.isHighContrast)) }
    Choice { sets: true; name: "Reduce Motion"; value: App.reading.moves ? "Off" : "On"; onChanged: by => App.reading.turn("stillness", chosen(by, !App.reading.moves)) }
    Gap { size: 0.9; visible: root.pictures.length > 0 }
    Heading { visible: root.pictures.length > 0; text: "Background"; bottomPadding: 0.6 * App.em }
    Flow {
        width: parent.width
        spacing: 0.7 * App.em
        visible: root.pictures.length > 0
        BackdropTile { name: "Random"; what: "random" }
        BackdropTile { name: "Film"; what: "film"; film: root.filmed.path }
        Repeater {
            model: root.pictures
            BackdropTile {
                required property string modelData
                required property int index
                name: "Picture " + (index + 1)
                what: modelData
                picture: modelData
                disc: root.discs[modelData.startsWith("2") ? 1 : 0].path
            }
        }
    }
}
