import QtQuick

// What is new in the version that can be had.
ScreenFrame {
    id: root
    isPage: true
    heading: "OpenOutbreak " + App.updater.version
    first: get
    Flow {
        width: parent.width
        spacing: 1.4 * App.em
        MainButton { id: get; name: "Update to " + App.updater.version; onUsed: { App.updater.update(); App.launcher.go("home") } }
        WordButton { name: "Later"; height: get.height; onUsed: { App.updater.later(); App.launcher.go("home") } }
    }
    Gap { size: 0.8 }
    Words { text: App.updater.notes }
}
