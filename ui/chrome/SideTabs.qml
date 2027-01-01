import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Pestañas al costado. Se pliegan a iconos y se ensanchan arrastrando el borde.
Item {
    id: side
    required property var browser
    function chipFor(group) {
        for (let i = 0; i < list.count; ++i) { const t = list.itemAtIndex(i); if (t && t.groupId === group) return t }
        return null
    }
    readonly property bool slim: Settings.sideTabsSlim
    implicitWidth: slim ? 50 : Math.max(170, Math.min(420, Settings.sideTabsWidth))
    Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
    TabList {
        id: list
        browser: side.browser
        anchors { fill: parent; topMargin: 8; leftMargin: 6; rightMargin: 7; bottomMargin: side.slim ? 80 : 46 }
        clip: true
        delegate: TabItem {
            browser: side.browser
            vertical: true
            thin: side.slim
            lead: groupFirst ? 29 : 0
            bodySize: groupCollapsed ? 0 : 36
            width: list.width
            height: lead + bodySize
            onDragMoved: position => list.dragTo(index, position)
        }
    }
    Item {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 7 }
        height: side.slim ? 66 : 32
        MenuEntry {
            visible: !side.slim
            anchors { left: parent.left; right: fold.left; rightMargin: 4 }
            text: "Pestaña nueva"
            iconName: "plus"
            onChosen: side.browser.newTab()
        }
        IconButton { visible: side.slim; anchors.horizontalCenter: parent.horizontalCenter; iconName: "plus"; hint: "Pestaña nueva (Ctrl+T)"; onClicked: side.browser.newTab() }
        IconButton {
            id: fold
            x: side.slim ? (parent.width - width) / 2 : parent.width - width
            y: side.slim ? 34 : 0
            iconName: side.slim ? "forward" : "back"; iconSize: 16
            hint: side.slim ? "Ensanchar" : "Plegar a iconos"
            onClicked: Settings.sideTabsSlim = !side.slim
        }
    }
    MouseArea { // borde para cambiar el ancho
        visible: !side.slim
        anchors { right: parent.right; rightMargin: -3; top: parent.top; bottom: parent.bottom }
        width: 7
        cursorShape: Qt.SplitHCursor
        preventStealing: true
        onPositionChanged: e => { if (pressed) Settings.sideTabsWidth = Math.round(Math.max(170, Math.min(420, mapToItem(side, e.x, 0).x))) }
    }
}
