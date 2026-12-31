import QtQuick
import QtQuick.Window

// The window: the picture behind, one screen in front, and what holds for all of them.
Window {
    id: window
    required property var launcher
    required property var reading
    required property var device
    required property var backdrop
    required property var updater
    required property bool ownFileList               // choose files in our own list, not in the system's window
    readonly property bool isPage: loader.item?.isPage ?? false
    readonly property bool isChecking: launcher.screen === "checking"
    readonly property bool showsCity: ["first", "error", "added"].includes(launcher.screen) || !(film.ready || art.ready)
    readonly property bool letsSee: !App.highContrast

    width: 1440
    height: 900
    minimumWidth: 800
    minimumHeight: 600
    title: "OpenOutbreak"
    color: App.ground
    required property bool isForGameOnly             // started by a shortcut: seen only when something is to be said
    required property bool isNeverShown             // a test's: it is drawn all the same
    readonly property bool isInUse: visible || (isNeverShown && !launcher.running)
    visible: !isNeverShown && !launcher.running && (!isForGameOnly || launcher.happened !== "" || launcher.screen === "error")

    Component.onCompleted: {
        App.launcher = launcher
        App.reading = reading
        App.device = device
        App.backdrop = backdrop
        App.updater = updater
        loader.active = true
    }
    Binding { target: App; property: "windowWidth"; value: window.width }
    Binding { target: App; property: "windowHeight"; value: window.height }
    onClosing: close => { close.accepted = launcher.mayClose(); if (close.accepted) Qt.quit() }

    // ---- The picture behind

    // One of the game's paintings, or the film when that is chosen or the disc has no such painting
    Art {
        id: art
        readonly property var discs: window.launcher.discs
        readonly property string wanted: window.backdrop.chosen && window.backdrop.picture(discs[0].there, discs[1].there)
        x: film.x
        width: film.width
        height: film.height
        disc: wanted ? discs[wanted.startsWith("2") ? 1 : 0].path : ""
        picture: wanted
        visible: ready && window.letsSee
        // It comes slowly nearer and goes back
        SequentialAnimation on drift {
            running: art.visible && window.isInUse && window.reading.moves
            loops: Animation.Infinite
            NumberAnimation { from: 0; to: 1; duration: 60000; easing.type: Easing.InOutSine }
            NumberAnimation { from: 1; to: 0; duration: 60000; easing.type: Easing.InOutSine }
        }
    }
    Film {
        id: film
        x: window.isPage && !App.narrow ? 0.38 * parent.width : 0
        width: parent.width - x
        height: parent.height
        // The film of the game that is chosen, or of the only one there is
        readonly property var own: window.launcher.discs[window.launcher.file - 1]
        readonly property var other: window.launcher.discs[2 - window.launcher.file]
        disc: art.wanted && !art.failed ? "" : own.there ? own.path : other.there ? other.path : ""
        moving: window.reading.moves
        playing: window.isInUse && window.letsSee
        visible: ready && window.letsSee
    }
    City {
        id: city
        anchors.fill: parent
        opacity: window.showsCity ? 1 : 0
        visible: opacity > 0 && window.letsSee
        Behavior on opacity { NumberAnimation { duration: App.moment } }
        Item {
            anchors.fill: parent
            clip: true
            visible: window.reading.moves
            Rain {
                id: rain
                width: parent.width
                height: 900
                NumberAnimation on y { from: -900; to: 0; duration: 1400; loops: Animation.Infinite; running: rain.visible && window.isInUse }
            }
            Rain { width: parent.width; height: 900; y: rain.y + 900 }
            Rain { width: parent.width; height: 900; y: rain.y + 1800; visible: parent.height > 900 }
        }
    }
    // Letters need a calm ground: dark towards the left and the bottom
    component Shade: Rectangle {
        property real from: 0.9
        property real to: 0
        property real start: 0
        property real end: 1
        readonly property color none: Qt.alpha(App.ground, to)
        readonly property color full: Qt.alpha(App.ground, from)
        anchors.fill: parent
        color: "transparent"
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: full }
            GradientStop { position: start; color: full }
            GradientStop { position: end; color: none }
            GradientStop { position: 1; color: none }
        }
    }
    Item {
        anchors.fill: parent
        visible: window.letsSee && !window.isChecking
        Shade { visible: window.isPage && App.narrow; from: 0.92; to: 0.92 }
        Shade { visible: window.isPage && !App.narrow; from: 1; start: Math.min(1, App.pageRight / width); end: Math.min(1, start + 0.2) }
        Shade { visible: !window.isPage; from: art.ready ? (App.narrow ? 0.8 : 0.95) : App.narrow ? 0.72 : 0.86; to: App.narrow ? 0.3 : 0; start: Math.min(0.9, Math.max(0.12, (App.edge + 15 * App.em) / width - 0.14)); end: Math.min(1, start + 0.58) }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 0.36 * parent.height
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.alpha(App.ground, 0) }
                GradientStop { position: 0.7; color: Qt.alpha(App.ground, 0.86) }
                GradientStop { position: 1; color: Qt.alpha(App.ground, 0.95) }
            }
        }
    }

    // ---- The ring: it closes around the film when a disc is to be read, and opens again afterwards

    // Where it is. The ring itself has one signal for all its properties, so nothing may be worked out from them
    QtObject {
        id: place
        property real free: 0                  // above the letters. Handed on after each change, not bound: the letters depend on the ring as well
        readonly property real full: Math.min(0.2 * window.width, 0.29 * window.height)
        readonly property bool beside: 0.72 * window.width - 1.2 * full - App.edge > 16 * App.em          // the letters have room next to it
        // Above the letters it needs room for itself; without that it is not there, and the percent stands in the line
        readonly property bool fits: beside || 0.38 * free > 2 * App.em
        readonly property real radius: beside ? full : fits ? Math.min(0.2 * window.width, 0.38 * free) : 0
        readonly property real centreX: 0.72 * window.width
        readonly property real centreY: beside ? 0.42 * window.height : 0.5 * free
        readonly property real leftEdge: beside ? centreX - 1.2 * radius : 0
        readonly property bool tells: 0.27 * radius >= 18
        onLeftEdgeChanged: App.ringLeft = leftEdge
        onTellsChanged: App.ringTells = tells
        function measure() { if (window.isChecking && loader.item) free = loader.item.contentTop }
    }
    Connections {
        target: window.isChecking ? loader.item : null
        function onContentTopChanged() { Qt.callLater(place.measure) }
    }
    Ring {
        id: ring
        anchors.fill: parent
        radius: place.radius
        centreX: place.centreX
        centreY: place.centreY
        lineFrom: place.beside && place.free < place.centreY + 1.5 * App.em ? place.leftEdge : 0           // never through letters
        progress: window.launcher.checkAll > 0 ? window.launcher.checkDone / window.launcher.checkAll : 0
        ground: App.ground
        line: App.highContrast ? App.text : "#4a5cc0"
        band: window.launcher.checkState === "different" || window.launcher.checkState === "unreadable" ? App.warning : App.highContrast ? App.text : "#9db0ff"
        visible: open < 1
        open: window.isChecking ? 0 : 1
        Behavior on open {
            enabled: App.moment > 0
            NumberAnimation { duration: 1.4 * App.moment; easing.type: Easing.InOutQuad }
        }
        Text {
            x: place.centreX - width / 2
            y: place.centreY - height / 2
            visible: ring.open === 0 && App.ringTells
            text: Math.floor(ring.progress * 100) + "%"
            color: App.text
            font { family: App.numbers; pixelSize: Math.max(1, 0.27 * place.radius); weight: Font.Bold }
            Accessible.ignored: true
        }
    }
    // ---- The screen in front, and the keys that work on all of them

    FocusScope {
        anchors.fill: parent
        focus: true
        Keys.onPressed: event => {
            const ways = { [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1], [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0] }
            if (event.key === Qt.Key_F11 || (event.key === Qt.Key_Return && event.modifiers & Qt.AltModifier))
                window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
            else if (ways[event.key])
                window.device.move(...ways[event.key]) || loader.item.scroll(ways[event.key][1])
            else if (event.key === Qt.Key_Escape && !event.isAutoRepeat)
                window.launcher.back()
            else
                return
            event.accepted = true
        }
        Loader {
            id: loader
            anchors.fill: parent
            focus: true
            active: false
            readonly property var files: ({ checking: "Check", "disc images": "DiscImages" })          // where the name is not the screen's
            readonly property string name: window.launcher.screen
            onLoaded: Qt.callLater(place.measure)
            source: name ? (files[name] ?? name[0].toUpperCase() + name.slice(1)) + "Screen.qml" : ""
        }
    }

    // ---- Files: dropped, or chosen

    DropArea {
        anchors.fill: parent
        onDropped: drop => { if (drop.hasUrls) window.launcher.takeUrls(drop.urls) }
        Rectangle {
            anchors { fill: parent; margins: 0.5 * App.em }
            visible: parent.containsDrag
            color: Qt.alpha(App.ground, 0.9)
            border { width: 0.2 * App.em; color: App.text }
            Label { anchors.centerIn: parent; text: "Drop to Add"; font { pixelSize: 2.5 * App.em; weight: Font.DemiBold } }
        }
    }
    Connections {
        target: window.launcher
        // A game chosen on another page, by a new disc for one, has the mark when the first page comes back
        function onFileChanged() { if (!String(App.left["home"]).endsWith(" " + window.launcher.file)) App.left["home"] = "play " + window.launcher.file }
    }
    Connections {
        target: App
        // The system's window for files knows no controller
        readonly property bool usesOwnList: window.ownFileList || window.device.isController
        function onDiscWanted() { usesOwnList ? window.launcher.browse("disc") : window.launcher.choose("disc") }
        function onCardWanted() { usesOwnList ? window.launcher.browse("card") : window.launcher.choose("card") }
        function onModWanted() { window.launcher.browse("mod") }         // the system's window takes either files or folders, never both
    }
}
