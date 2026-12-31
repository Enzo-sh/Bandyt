import QtQuick
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: menu
    required property var browser
    property int tabId: 0
    readonly property var tabs: browser.tabs
    property bool pinned: false
    property bool muted: false
    property bool keepAlive: false
    property bool alive: false
    function openFor(id, item) {
        tabId = id
        pinned = tabs.get(id, "pinned")
        muted = tabs.get(id, "muted")
        keepAlive = tabs.get(id, "keepAlive")
        alive = tabs.get(id, "life") === 1 && id !== tabs.currentId
        parent = item
        x = 8
        y = item.height
        open()
    }
    MenuEntry { width: parent.width; iconName: "copy"; text: "Duplicar"; onChosen: menu.tabs.duplicate(menu.tabId) }
    MenuEntry { width: parent.width; iconName: "pin"; text: menu.pinned ? "Soltar pestaña" : "Fijar pestaña"; onChosen: menu.tabs.setPinned(menu.tabId, !menu.pinned) }
    MenuEntry { width: parent.width; iconName: menu.muted ? "speaker" : "mute"; text: menu.muted ? "Activar sonido" : "Silenciar"; onChosen: menu.browser.muteTab(menu.tabId, !menu.muted) }
    MenuEntry { width: parent.width; iconName: "moon"; text: "Suspender ahora"; enabled: menu.alive; onChosen: menu.browser.contents[menu.tabId].applyLife(3) }
    MenuEntry { width: parent.width; iconName: menu.keepAlive ? "check" : ""; reserveIcon: true; text: "Mantener siempre activa"; onChosen: menu.tabs.set(menu.tabId, "keepAlive", !menu.keepAlive) }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "close"; text: "Cerrar"; shortcutText: "Ctrl+W"; onChosen: menu.browser.closeTab(menu.tabId) }
    MenuEntry { width: parent.width; reserveIcon: true; text: "Cerrar las demás"; enabled: menu.tabs.count > 1; onChosen: menu.tabs.closeOthers(menu.tabId) }
    MenuEntry { width: parent.width; reserveIcon: true; text: "Cerrar las siguientes"; enabled: menu.tabs.indexOf(menu.tabId) < menu.tabs.count - 1; onChosen: menu.tabs.closeToRight(menu.tabId) }
    MenuEntry { width: parent.width; iconName: "history"; text: "Reabrir la última cerrada"; enabled: menu.tabs.canReopen; onChosen: menu.tabs.reopenClosed() }
}
