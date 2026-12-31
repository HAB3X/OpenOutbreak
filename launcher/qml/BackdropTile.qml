import QtQuick

// One choice of what is behind the pages, small: a painting of the game, its film, or a word.
Stop {
    id: root
    property string what                   // random, film, or a painting's name
    property string picture
    property string disc
    property string film
    readonly property bool isChosen: App.backdrop.chosen === what
    mark: "background " + what
    action: "Select"
    width: 7.5 * App.em
    height: 5 * App.em
    Accessible.role: Accessible.RadioButton
    Accessible.checkable: true
    Accessible.checked: isChosen
    onUsed: App.backdrop.chosen = what

    Rectangle {
        anchors.fill: parent
        color: App.chosenGround
        clip: true
        Art { anchors.fill: parent; isSmall: true; disc: root.disc; picture: root.picture }
        Loader { anchors.fill: parent; active: root.film !== ""; sourceComponent: Film { disc: root.film; moving: false } }
        Label { anchors.centerIn: parent; visible: root.picture === ""; text: root.name; font.weight: Font.DemiBold; Accessible.ignored: true }
    }
    // The one in use has a line below, the one with the focus a frame
    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 0.3 * App.em; color: App.text; visible: root.isChosen }
    Rectangle { anchors { fill: parent; margins: -0.25 * App.em } color: "transparent"; border { width: Math.max(2, 0.15 * App.em); color: App.text } visible: root.activeFocus }
}
