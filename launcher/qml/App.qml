pragma Singleton
import QtQuick

// What every screen uses: the launcher's parts, set by Main, and the look.
QtObject {
    property var launcher
    property var reading
    property var device
    property var backdrop                  // what is behind the pages
    property var updater
    signal discWanted                      // the player wants to choose a disc image
    signal cardWanted                      // or a memory card
    signal modWanted                       // or a mod

    property real windowWidth: 1440
    property real windowHeight: 900
    // One size rules all others. 18 dots is the least for any letter; a bigger window has bigger ones.
    readonly property real em: 18 * Math.max(1, Math.min(windowWidth / 1440, windowHeight / 900)) * (reading ? reading.letters / 100 : 1)
    readonly property bool narrow: windowWidth < 50 * em
    readonly property bool low: windowHeight < 34 * em
    readonly property bool tight: narrow || low
    readonly property real edge: narrow ? 1.6 * em : 5.4 * em

    readonly property bool highContrast: reading ? reading.isHighContrast : false
    readonly property int moment: reading && reading.moves ? 600 : 0          // how long a change of picture takes

    readonly property var left: ({})       // for each screen the mark of what last had the focus, for when Back leads there again
    property string landing                // the mark of what has the focus on the next screen
    property real pageRight: 0             // where the letters of a page end: the ground under them stays dark to here
    property real ringLeft: 0              // where the ring begins that shows a disc being read; 0 when it is above the letters or not there
    property bool ringTells: false         // it is large enough to have the percent in it

    readonly property color ground: highContrast ? "#000000" : "#04080f"
    readonly property color text: highContrast ? "#ffffff" : "#eef4fa"
    readonly property color soft: highContrast ? text : "#b4c3d2"
    readonly property color unchosen: highContrast ? "#9a9a9a" : "#8a9cb0"      // what cannot be used now looks so in high contrast as well
    readonly property color warning: highContrast ? text : "#ffc27a"
    readonly property color chosenGround: highContrast ? ground : "#26303c"

    readonly property string letters: "Archivo Narrow"
    readonly property string numbers: "Barlow Condensed"
}
