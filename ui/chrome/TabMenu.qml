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
    property int group: 0
    property int partner: 0
    property var others: []
    function openFor(id, item) {
        tabId = id
        pinned = tabs.get(id, "pinned")
        muted = tabs.get(id, "muted")
        keepAlive = tabs.get(id, "keepAlive")
        alive = tabs.get(id, "life") === 1 && id !== tabs.currentId
        group = tabs.get(id, "groupId")
        partner = tabs.get(id, "partner")
        others = tabs.groups().filter(g => g.id !== group)
        parent = item
        x = 8
        y = item.height
        open()
    }
    MenuEntry { width: parent.width; iconName: "copy"; text: "Duplicar"; onChosen: menu.tabs.duplicate(menu.tabId) }
    MenuEntry { width: parent.width; iconName: "pin"; text: menu.pinned ? "Soltar pestaña" : "Fijar pestaña"; onChosen: menu.tabs.setPinned(menu.tabId, !menu.pinned) }
    MenuEntry { width: parent.width; iconName: "columns"; visible: menu.partner !== 0 || menu.tabId !== menu.tabs.currentId
        text: menu.partner ? "Salir de la vista dividida" : "Ver al lado de la actual"
        onChosen: menu.partner ? menu.tabs.unsplit(menu.tabId) : menu.browser.splitWith(menu.tabId) }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "layers"; text: "Agrupar en uno nuevo"; onChosen: menu.browser.newGroup(menu.tabId) }
    Repeater {
        model: menu.others
        MenuEntry {
            required property var modelData
            width: parent ? parent.width : 0; reserveIcon: true
            text: "Mover a " + (modelData.name ? "“" + modelData.name + "”" : "otro grupo")
            onChosen: menu.tabs.addToGroup(menu.tabId, modelData.id)
            Rectangle { x: 12; width: 11; height: 11; radius: 5.5; color: parent.modelData.color; anchors.verticalCenter: parent.verticalCenter }
        }
    }
    MenuEntry { width: parent.width; visible: menu.group !== 0; reserveIcon: true; text: "Sacar del grupo"; onChosen: menu.tabs.ungroup(menu.tabId) }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: menu.muted ? "speaker" : "mute"; text: menu.muted ? "Activar sonido" : "Silenciar"; onChosen: menu.browser.muteTab(menu.tabId, !menu.muted) }
    MenuEntry { width: parent.width; iconName: "moon"; text: "Suspender ahora"; enabled: menu.alive; onChosen: menu.browser.contents[menu.tabId].applyLife(3) }
    MenuEntry { width: parent.width; iconName: menu.keepAlive ? "check" : ""; reserveIcon: true; text: "Mantener siempre activa"; onChosen: menu.tabs.set(menu.tabId, "keepAlive", !menu.keepAlive) }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "close"; text: "Cerrar"; shortcutText: "Ctrl+W"; onChosen: menu.browser.closeTab(menu.tabId) }
    MenuEntry { width: parent.width; reserveIcon: true; text: "Cerrar las demás"; enabled: menu.tabs.count > 1; onChosen: menu.tabs.closeOthers(menu.tabId) }
    MenuEntry { width: parent.width; reserveIcon: true; text: "Cerrar las siguientes"; enabled: menu.tabs.indexOf(menu.tabId) < menu.tabs.count - 1; onChosen: menu.tabs.closeToRight(menu.tabId) }
    MenuEntry { width: parent.width; iconName: "history"; text: "Reabrir la última cerrada"; enabled: menu.tabs.canReopen; onChosen: menu.tabs.reopenClosed() }
}
