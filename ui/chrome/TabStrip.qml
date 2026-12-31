import QtQuick
import Bandyt.Core
import Bandyt.Ui

Item {
    id: strip
    required property var browser
    readonly property var tabs: browser.tabs
    readonly property bool buttons: !browser.framed
    readonly property bool leftButtons: buttons && Settings.windowButtons === "left"
    readonly property real rightRoom: Settings.macButtons ? 92 : 130
    readonly property real slimWidth: 44
    readonly property real tabWidth: {
        const free = tabs.count - tabs.pinnedCount
        const room = list.maxWidth - tabs.pinnedCount * slimWidth
        return free ? Math.max(44, Math.min(226, room / free)) : 226
    }

    Backdrop {
        anchors.fill: parent
        tint: strip.browser.frameColor
        dark: Theme.dark
        translucent: strip.browser.translucent
        radius: strip.browser.framed || strip.browser.filled ? 0 : 11
    }
    DragZone { browser: strip.browser; anchors.fill: parent }

    WindowButtons {
        id: left
        browser: strip.browser
        visible: strip.leftButtons
        x: 14
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 1
    }
    ListView {
        id: list
        readonly property real maxWidth: strip.width - x - (strip.buttons && !strip.leftButtons ? strip.rightRoom : 0) - 44 - (badge.visible ? badge.width + 12 : 0) - 24
        x: strip.leftButtons ? 86 : 10
        height: parent.height
        readonly property real wanted: strip.tabs.pinnedCount * strip.slimWidth + (strip.tabs.count - strip.tabs.pinnedCount) * strip.tabWidth
        width: Math.min(wanted, maxWidth)
        orientation: ListView.Horizontal
        interactive: false
        clip: wanted > maxWidth + 1
        model: strip.tabs
        currentIndex: strip.tabs.currentIndex
        highlightFollowsCurrentItem: false
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        moveDisplaced: Transition { NumberAnimation { property: "x"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        move: Transition { NumberAnimation { property: "x"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        removeDisplaced: Transition { NumberAnimation { property: "x"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        delegate: TabItem {
            browser: strip.browser
            width: pinned ? strip.slimWidth : strip.tabWidth
            height: strip.height
            z: current ? 2 : 1
            onDragMoved: position => {
                const pins = strip.tabs.pinnedCount
                const target = position < pins * strip.slimWidth ? Math.floor(position / strip.slimWidth)
                             : pins + Math.floor((position - pins * strip.slimWidth) / strip.tabWidth)
                if (target !== index) strip.tabs.move(index, Math.max(0, Math.min(strip.tabs.count - 1, target)))
            }
        }
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: e => {
                const max = Math.max(0, list.contentWidth - list.width)
                list.contentX = Math.max(0, Math.min(max, list.contentX - (e.angleDelta.y || e.angleDelta.x)))
            }
        }
    }
    IconButton {
        x: list.x + list.width + 8
        width: 30; height: 30
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 2
        iconName: "plus"
        hint: "Pestaña nueva (Ctrl+T)"
        onClicked: strip.browser.newTab()
    }
    PrivateBadge {
        id: badge
        visible: strip.browser.isPrivate
        anchors { right: parent.right; rightMargin: strip.buttons && !strip.leftButtons ? strip.rightRoom : 12; verticalCenter: parent.verticalCenter }
    }
    WindowButtons {
        browser: strip.browser
        visible: strip.buttons && !strip.leftButtons
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
    }
}
