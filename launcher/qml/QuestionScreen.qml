import QtQuick

// Asked before something happens that the player may not want.
ScreenFrame {
    id: root
    property string yes
    property string no: "Cancel"
    title: [heading, words.text].filter(part => part).join(" ")
    heading: App.launcher.questionTitle
    first: other                           // a hasty key changes nothing
    Words { id: words; visible: text !== ""; text: App.launcher.questionWords }
    Gap {}
    Flow {
        width: parent.width
        spacing: (App.tight ? 0.6 : 1.4) * App.em
        MainButton { name: root.yes; onUsed: App.launcher.answerYes() }
        MainButton { id: other; name: root.no; onUsed: App.launcher.answerNo() }
    }
}
