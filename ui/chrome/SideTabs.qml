import QtQuick
import Bandyt.Core
import Bandyt.Ui

Item {
    id: side
    required property var browser
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
    ListView {
        id: list
        anchors { fill: parent; topMargin: 8; leftMargin: 6; rightMargin: 7; bottomMargin: 46 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: side.browser.tabs
        currentIndex: side.browser.tabs.currentIndex
        highlightFollowsCurrentItem: false
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
        moveDisplaced: Transition { NumberAnimation { property: "y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        removeDisplaced: Transition { NumberAnimation { property: "y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        delegate: TabItem {
            browser: side.browser
            vertical: true
            width: list.width
            height: 36
            onDragMoved: position => {
                const target = Math.max(0, Math.min(side.browser.tabs.count - 1, Math.floor(position / 36)))
                if (target !== index) side.browser.tabs.move(index, target)
            }
        }
    }
    MenuEntry {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 7 }
        text: "Pestaña nueva"
        iconName: "plus"
        shortcutText: "Ctrl+T"
        onChosen: side.browser.newTab()
    }
}
