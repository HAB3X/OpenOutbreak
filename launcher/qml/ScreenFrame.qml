import QtQuick

// The frame of every screen: a heading, a column of things, at the bottom of the window or, for a page, under the heading, and the names of the
// keys below. Name, heading, notice and keys always stay; the column between them scrolls, and what has the focus is always in sight.
FocusScope {
    id: root
    default property alias things: column.data
    property bool isPage: false
    property string title: heading         // what a screen reader says when the screen comes up
    property string heading
    // Over things at the bottom of the window the heading stands with them; when they need the whole height it stays at the top, as on a page
    readonly property bool headingIsAbove: isPage || natural.implicitHeight + column.height + 0.8 * App.em > height - name.height - keys.height - (App.tight ? 3.4 : 7) * App.em
    property bool tellsNotice: false       // a page that says what the last thing done has led to keeps a line free for it
    property Item first                    // has the focus then; without it, the first thing on the screen
    property bool showsName: true
    property bool isPlace: true            // Back leads somewhere
    property var hints: []                 // of {keys, word}; see allHints
    property bool focusIsSeen: true        // it has not been scrolled away
    readonly property var allHints: {
        const chosen = focusIsSeen ? Window.activeFocusItem : null, all = hints.slice()
        if (chosen?.sets && chosen.action)
            all.unshift({ keys: [[App.device.use, () => chosen.used()]], word: chosen.action })
        if (chosen?.sets)
            all.unshift({ keys: [["\u2190", () => chosen.changed(-1)], ["\u2192", () => chosen.changed(1)]], word: "Change" })
        else if (chosen?.action || (isPage && chosen instanceof Choice && !chosen.isDim))
            all.unshift({ keys: [[App.device.use, () => chosen.used()]], word: chosen.action || "Open" })
        if (isPlace)
            all.push({ keys: [[App.device.back, () => App.launcher.back()]], word: "Back" })
        return all
    }
    property real columnWidth: isPage ? Math.min(33 * App.em, available) : available
    readonly property real available: width - 2 * App.edge
    readonly property real contentTop: isPage ? 0 : headingIsAbove ? top.y : view.y + Math.max(0, inner.y)      // what is free above

    readonly property real lettersEnd: App.edge + columnWidth + 0.8 * App.em
    onLettersEndChanged: App.pageRight = lettersEnd

    anchors.fill: parent
    focus: true
    Component.onCompleted: {
        App.pageRight = lettersEnd
        const last = App.landing || (App.launcher.cameBack ? App.left[App.launcher.screen] : undefined)
        App.landing = ""
        if (first)
            first.forceActiveFocus(Qt.OtherFocusReason)
        else
            Qt.callLater(App.device.move, 0, 1)            // the first thing there is
        if (last !== undefined)
            Qt.callLater(App.device.focus, last)
        Accessible.announce(title)
    }

    Column {
        id: top
        x: App.edge
        y: (App.tight ? 1 : 2.9) * App.em
        width: root.available
        spacing: (App.tight ? 0.3 : 1) * App.em
        Label {
            id: name
            text: "OpenOutbreak"
            font { pixelSize: 1.14 * App.em; weight: Font.DemiBold }
            visible: root.showsName && !(root.headingIsAbove && App.tight)
        }
        Title {
            visible: root.headingIsAbove && text !== ""
            width: root.isPage ? parent.width : root.columnWidth
            // Where height is short a heading that is a little too wide for one line is made to fit it
            size: natural.size * (root.isPage ? 1 : Math.max(0.7, Math.min(1, 0.98 * width / oneLine.advanceWidth)))
            text: root.heading
        }
        Label {
            id: notice
            visible: root.isPage && root.tellsNotice
            text: App.launcher.notice
            width: parent.width
            height: Math.max(1.7 * App.em, implicitHeight)     // also when there is nothing to say, so that no line moves
            font.pixelSize: 1.22 * App.em
            Accessible.ignored: text === ""
            onTextChanged: if (notice.text) Accessible.announce(notice.text)
        }
    }

    TextMetrics { id: oneLine; font: natural.font; text: root.heading }

    Flickable {
        id: view
        anchors { left: parent.left; right: parent.right; top: top.bottom; bottom: keys.top }
        anchors.topMargin: (App.tight ? 0.4 : 0.8) * App.em
        anchors.bottomMargin: (App.tight ? 0.5 : 1.2) * App.em
        contentHeight: Math.max(height, inner.height + 0.8 * App.em)
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        Column {
            id: inner
            x: App.edge
            y: root.isPage ? 0.4 * App.em : view.contentHeight - height - 0.4 * App.em
            width: root.columnWidth
            Title { id: natural; visible: !root.headingIsAbove && text !== ""; text: root.heading }
            Column {
                id: column
                width: parent.width
                onHeightChanged: Qt.callLater(root.keepInSight)
            }
        }
        function show(item) {
            const top = item.mapToItem(contentItem, 0, 0).y, margin = 0.4 * App.em
            contentY = Math.max(0, Math.min(contentHeight - height, top - margin, Math.max(contentY, top + item.height + margin - height)))
        }
        onHeightChanged: Qt.callLater(root.keepInSight)
        onContentHeightChanged: { App.device.settle(); Qt.callLater(root.keepInSight) }
        onContentYChanged: {
            App.device.settle()
            root.focusIsSeen = !Window.activeFocusItem?.stop || App.device.isInSight(Window.activeFocusItem)
        }
    }
    // For the arrows, when nothing more that way can have the focus
    function scroll(down) { view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, view.contentY + down * 5 * App.em)) }
    // The wheel moves the page also where the mouse is beside the list
    WheelHandler {
        target: null
        onWheel: event => root.scroll(-event.angleDelta.y / 120)
    }
    function keepInSight() {
        const item = Window.activeFocusItem
        if (!item?.stop || !item.visible) {
            if (root?.giveFocusBack)                       // the page may have gone since this was asked for
                Qt.callLater(root.giveFocusBack)
            return
        }
        App.left[App.launcher.screen] = item.mark
        view.show(item)
        root.focusIsSeen = true
    }
    // A list that is made anew takes the focus with it. The line of the same mark gets it again, or else the first thing there is
    function giveFocusBack() {
        const item = Window.activeFocusItem
        if (!item?.stop || !item.visible)
            App.device.focus(App.left[App.launcher.screen] ?? "") || App.device.move(0, 1)
    }
    Connections {
        target: root.Window.window
        function onActiveFocusItemChanged() { root.keepInSight() }
    }
    // Shows that there is more above or below
    Rectangle {
        anchors { right: parent.right; rightMargin: 0.25 * App.em }
        y: view.y + view.visibleArea.yPosition * view.height
        width: 0.25 * App.em
        height: view.visibleArea.heightRatio * view.height
        radius: width / 2
        color: App.unchosen
        visible: view.contentHeight > view.height + 1
    }

    Flow {
        id: keys
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: App.edge; rightMargin: App.edge }
        anchors.bottomMargin: (App.tight ? 0.8 : 2.1) * App.em
        layoutDirection: Qt.RightToLeft
        spacing: 1.4 * App.em
        Repeater {
            model: root.allHints.slice().reverse()
            Hint {
                required property var modelData
                keys: modelData.keys
                word: modelData.word
            }
        }
    }
}
