import QtQuick
import Bandyt.Core
import Bandyt.Ui

Item {
    id: strip
    required property var browser
    function chipFor(group) {
        for (let i = 0; i < list.count; ++i) { const t = list.itemAtIndex(i); if (t && t.groupId === group) return t }
        return null
    }
    readonly property var tabs: browser.tabs
    readonly property bool buttons: !browser.framed
    readonly property bool leftButtons: buttons && Settings.windowButtons === "left"
    readonly property real rightRoom: Settings.macButtons ? 92 : 130
    readonly property real slimWidth: 44
    readonly property int hiddenCount: tabs.groupList.reduce((n, g) => n + (g.collapsed ? g.size : 0), 0)
    readonly property real chips: tabs.groupList.reduce((n, g) => n + chipWidth(g.name, g.collapsed, g.size), 0)
    function chipWidth(name, collapsed, size) { return Math.min(150, Math.ceil(metrics.advanceWidth((name || "•") + (collapsed ? " · " + size : ""))) + 24) }
    FontMetrics { id: metrics; font.family: "Onest"; font.pixelSize: Theme.fontS; font.weight: Font.DemiBold }
    readonly property real tabWidth: {
        const free = tabs.count - tabs.pinnedCount - hiddenCount
        const room = list.maxWidth - tabs.pinnedCount * slimWidth - chips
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
    TabList {
        id: list
        browser: strip.browser
        readonly property real maxWidth: strip.width - x - (strip.buttons && !strip.leftButtons ? strip.rightRoom : 0) - 44 - (badge.visible ? badge.width + 12 : 0) - 24
        x: strip.leftButtons ? 86 : 10
        height: parent.height
        readonly property real wanted: strip.tabs.pinnedCount * strip.slimWidth + (strip.tabs.count - strip.tabs.pinnedCount - strip.hiddenCount) * strip.tabWidth + strip.chips
        width: Math.min(wanted, maxWidth)
        orientation: ListView.Horizontal
        clip: wanted > maxWidth + 1
        delegate: TabItem {
            browser: strip.browser
            lead: groupFirst ? strip.chipWidth(groupName, groupCollapsed, groupSize) : 0
            bodySize: groupCollapsed ? 0 : pinned ? strip.slimWidth : strip.tabWidth
            width: lead + bodySize
            height: strip.height
            z: current ? 2 : 1
            onDragMoved: position => list.dragTo(index, position)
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
