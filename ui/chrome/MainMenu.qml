import QtQuick
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: menu
    panelWidth: 296
    required property var browser
    readonly property bool hasPage: !!browser.web
    MenuEntry { width: parent.width; iconName: "tab"; text: "Pestaña nueva"; shortcutText: "Ctrl+T"; onChosen: menu.browser.newTab() }
    MenuEntry { width: parent.width; iconName: "window"; text: "Ventana nueva"; shortcutText: "Ctrl+N"; onChosen: menu.browser.app.openNormal() }
    MenuEntry { width: parent.width; iconName: "mask"; text: "Ventana privada"; shortcutText: "Ctrl+Mayús+N"; onChosen: menu.browser.app.openPrivate() }
    MenuEntry { width: parent.width; iconName: "history"; text: "Reabrir pestaña cerrada"; shortcutText: "Ctrl+Mayús+T"; enabled: menu.browser.tabs.canReopen; onChosen: menu.browser.tabs.reopenClosed() }
    MenuLine {}
    Item {
        width: parent.width; height: 34; enabled: menu.hasPage; opacity: enabled ? 1 : 0.4
        Icon { x: 9; name: "zoom"; size: 17; anchors.verticalCenter: parent.verticalCenter }
        Label { x: 36; height: parent.height; text: "Zoom" }
        Row {
            anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
            IconButton { width: 28; height: 28; iconSize: 15; iconName: "minimize"; hint: "Alejar"; onClicked: menu.browser.zoom(-1) }
            Label { width: 46; height: 28; horizontalAlignment: Text.AlignHCenter; text: Math.round((menu.browser.web ? menu.browser.web.zoomFactor : 1) * 100) + " %"; TapHandler { onTapped: menu.browser.zoom(0) } }
            IconButton { width: 28; height: 28; iconSize: 15; iconName: "plus"; hint: "Acercar"; onClicked: menu.browser.zoom(1) }
            IconButton { width: 28; height: 28; iconSize: 15; iconName: "fullscreen"; hint: "Pantalla completa (F11)"; onClicked: { menu.close(); menu.browser.toggleFullscreen() } }
        }
    }
    MenuEntry { width: parent.width; visible: Settings.assistant && Assistant.available; iconName: "zap"; text: "Quickzap"; shortcutText: "Alt+Q"; onChosen: menu.browser.toggleAssistant() }
    MenuEntry { width: parent.width; iconName: "search"; text: "Buscar en la página"; shortcutText: "Ctrl+F"; enabled: menu.hasPage; onChosen: menu.browser.openFind() }
    MenuEntry { width: parent.width; iconName: "columns"; text: menu.browser.tabs.splitId ? "Salir de la vista dividida" : "Vista dividida"; shortcutText: "Ctrl+Mayús+S"; onChosen: menu.browser.toggleSplit() }
    MenuEntry { width: parent.width; iconName: "read"; text: menu.browser.web && menu.browser.web.reading ? "Salir del modo lectura" : "Modo lectura"; shortcutText: "F9"; enabled: menu.hasPage; onChosen: menu.browser.toggleReader() }
    MenuEntry { width: parent.width; iconName: "translate"; text: "Traducir página"; shortcutText: "Ctrl+Mayús+L"; enabled: menu.hasPage; onChosen: menu.browser.openTranslate() }
    MenuEntry { width: parent.width; iconName: "print"; text: "Imprimir"; shortcutText: "Ctrl+P"; enabled: menu.hasPage; onChosen: menu.browser.savePdf() }
    MenuEntry { width: parent.width; iconName: "code"; text: "Herramientas de desarrollo"; shortcutText: "F12"; enabled: menu.hasPage; onChosen: menu.browser.openDevTools() }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "bookmark"; text: "Marcadores"; shortcutText: "Ctrl+Mayús+O"; onChosen: menu.browser.openInternal("bandyt:marcadores") }
    MenuEntry { width: parent.width; iconName: "history"; text: "Historial"; shortcutText: "Ctrl+H"; onChosen: menu.browser.openInternal("bandyt:historial") }
    MenuEntry { width: parent.width; iconName: "download"; text: "Descargas"; shortcutText: "Ctrl+J"; onChosen: menu.browser.openInternal("bandyt:descargas") }
    MenuEntry { width: parent.width; iconName: "phone"; text: "Dispositivos"; onChosen: menu.browser.openInternal("bandyt:dispositivos") }
    MenuEntry { width: parent.width; iconName: "key"; text: "Contraseñas"; onChosen: menu.browser.openInternal("bandyt:claves") }
    MenuEntry { width: parent.width; iconName: "puzzle"; text: "Extensiones"; onChosen: menu.browser.openInternal("bandyt:extensiones") }
    MenuEntry { width: parent.width; iconName: "shield"; text: "Bloqueador de anuncios"; onChosen: menu.browser.openInternal("bandyt:ajustes/anuncios") }
    MenuEntry { width: parent.width; iconName: "gauge"; text: "Rendimiento"; shortcutText: "Mayús+Esc"; onChosen: menu.browser.openInternal("bandyt:rendimiento") }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "settings"; text: "Ajustes"; shortcutText: "Ctrl+,"; onChosen: menu.browser.openInternal("bandyt:ajustes") }
    MenuEntry { width: parent.width; iconName: "close"; text: "Salir"; shortcutText: "Ctrl+Mayús+Q"; onChosen: menu.browser.app.quit() }
}
