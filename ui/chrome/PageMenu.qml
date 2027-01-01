import QtQuick
import QtWebEngine
import Bandyt.Core
import Bandyt.Ui

// Menú contextual de una página. Se copian los datos del pedido porque el
// motor lo destruye enseguida.
Panel {
    id: menu
    required property var browser
    property var view: null
    property string link
    property string media
    property int mediaType: 0
    property string selection
    property bool editable: false
    property point at
    readonly property bool image: mediaType === ContextMenuRequest.MediaTypeImage
    readonly property bool playable: mediaType === ContextMenuRequest.MediaTypeVideo || mediaType === ContextMenuRequest.MediaTypeAudio
    readonly property bool web: !!view && /^https?:/.test(String(view.url))
    readonly property bool plain: !link && !media && !selection && !editable
    function openFor(v, r) {
        view = v
        link = String(r.linkUrl); media = String(r.mediaUrl); mediaType = r.mediaType
        selection = r.selectedText; editable = r.isContentEditable
        parent = v
        at = r.position
        x = r.position.x; y = r.position.y
        open()
    }
    function act(action) { view.triggerWebAction(action) }

    MenuEntry { width: parent.width; visible: menu.link !== ""; iconName: "tab"; text: "Abrir en pestaña nueva"; onChosen: menu.browser.openTab(menu.link, { background: true, openerId: menu.view.tabId }) }
    MenuEntry { width: parent.width; visible: menu.link !== ""; iconName: "columns"; text: "Abrir al lado"; onChosen: menu.browser.openBeside(menu.link) }
    MenuEntry { width: parent.width; visible: menu.link !== ""; iconName: "window"; text: "Abrir en ventana nueva"; onChosen: menu.browser.isPrivate ? menu.browser.app.openPrivate([menu.link]) : menu.browser.app.openNormal([menu.link]) }
    MenuEntry { width: parent.width; visible: menu.link !== "" && !menu.browser.isPrivate; iconName: "mask"; text: "Abrir en ventana privada"; onChosen: menu.browser.app.openPrivate([menu.link]) }
    MenuEntry { width: parent.width; visible: menu.link !== ""; iconName: "copy"; text: "Copiar enlace"; onChosen: System.copy(menu.link) }
    MenuEntry { width: parent.width; visible: menu.link !== ""; iconName: "download"; text: "Guardar enlace"; onChosen: menu.act(WebEngineView.DownloadLinkToDisk) }
    MenuLine { visible: menu.link !== "" && (menu.media !== "" || menu.selection !== "") }

    MenuEntry { width: parent.width; visible: menu.image; iconName: "image"; text: "Abrir imagen en pestaña nueva"; onChosen: menu.browser.openTab(menu.media, { background: true, openerId: menu.view.tabId }) }
    MenuEntry { width: parent.width; visible: menu.image; iconName: "download"; text: "Guardar imagen"; onChosen: menu.act(WebEngineView.DownloadImageToDisk) }
    MenuEntry { width: parent.width; visible: menu.image; iconName: "copy"; text: "Copiar imagen"; onChosen: menu.act(WebEngineView.CopyImageToClipboard) }
    MenuEntry { width: parent.width; visible: menu.playable; iconName: "play"; text: "Reproducir o pausar"; onChosen: menu.act(WebEngineView.ToggleMediaPlayPause) }
    MenuEntry { width: parent.width; visible: menu.playable; iconName: "mute"; text: "Silenciar o activar"; onChosen: menu.act(WebEngineView.ToggleMediaMute) }
    MenuEntry { width: parent.width; visible: menu.playable; iconName: "download"; text: "Guardar video o audio"; onChosen: menu.act(WebEngineView.DownloadMediaToDisk) }
    MenuEntry { width: parent.width; visible: menu.media !== ""; iconName: "copy"; text: "Copiar dirección del archivo"; onChosen: System.copy(menu.media) }

    MenuEntry { width: parent.width; visible: menu.editable; iconName: "back"; text: "Deshacer"; shortcutText: "Ctrl+Z"; onChosen: menu.act(WebEngineView.Undo) }
    MenuEntry { width: parent.width; visible: menu.editable && menu.selection !== ""; reserveIcon: true; text: "Cortar"; shortcutText: "Ctrl+X"; onChosen: menu.act(WebEngineView.Cut) }
    MenuEntry { width: parent.width; visible: menu.selection !== ""; iconName: "copy"; text: "Copiar"; shortcutText: "Ctrl+C"; onChosen: menu.act(WebEngineView.Copy) }
    MenuEntry { width: parent.width; visible: menu.editable; iconName: "file"; text: "Pegar"; shortcutText: "Ctrl+V"; onChosen: menu.act(WebEngineView.Paste) }
    MenuEntry { width: parent.width; visible: menu.editable; reserveIcon: true; text: "Seleccionar todo"; shortcutText: "Ctrl+A"; onChosen: menu.act(WebEngineView.SelectAll) }
    MenuEntry { width: parent.width; visible: menu.selection !== "" && !menu.editable; iconName: "search"; text: "Buscar “" + menu.selection.trim().slice(0, 22) + (menu.selection.trim().length > 22 ? "…" : "") + "”"; onChosen: menu.browser.openTab(Urls.searchUrl(menu.selection), { openerId: menu.view.tabId }) }

    MenuEntry { width: parent.width; visible: menu.selection !== "" && !menu.editable && Settings.assistant; iconName: "zap"; text: "Preguntar a Quickzap"; onChosen: menu.browser.askInPanel("Explicame esto: " + menu.selection.trim().slice(0, 3000)) }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "back"; text: "Atrás"; enabled: menu.view ? menu.view.canGoBack : false; onChosen: menu.view.goBack() }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "forward"; text: "Adelante"; enabled: menu.view ? menu.view.canGoForward : false; onChosen: menu.view.goForward() }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "reload"; text: "Recargar"; onChosen: menu.view.reload() }
    MenuLine { visible: menu.plain }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "star"; text: "Guardar en marcadores"; onChosen: menu.browser.toggleBookmark() }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "download"; text: "Guardar página"; onChosen: menu.act(WebEngineView.SavePage) }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "print"; text: "Imprimir o guardar PDF"; onChosen: menu.browser.printPage() }
    MenuEntry { width: parent.width; visible: menu.plain; iconName: "file"; text: "Ver código fuente"; onChosen: menu.act(WebEngineView.ViewSource) }
    MenuEntry { width: parent.width; visible: menu.plain && menu.web; iconName: "translate"; text: menu.view && menu.view.translation ? "Ver original" : "Traducir página"; onChosen: menu.view.translation ? menu.view.showOriginal() : menu.browser.openTranslate() }
    Repeater {
        model: menu.visible && menu.web && !menu.browser.isPrivate && (menu.plain || menu.link !== "") ? Sync.devices : null
        MenuEntry {
            required property var modelData
            width: parent ? parent.width : 0
            iconName: "phone"; text: "Enviar a " + modelData.name
            onChosen: {
                // Al enviar se rehace la lista y esta fila desaparece: lo que sigue usa copias.
                const browser = menu.browser, name = modelData.name;
                if (Sync.send(modelData.id, menu.link || String(menu.view.url), menu.link ? "" : menu.view.title))
                    browser.toast("Llega a " + name + " cuando abras Bandyt ahí");
            }
        }
    }
    MenuLine {}
    MenuEntry { width: parent.width; visible: menu.web && !menu.editable && !menu.selection && Settings.blockTrackers && Settings.hideAds; iconName: "shield"; text: "Ocultar este elemento"; onChosen: menu.view.hideAt(menu.at.x, menu.at.y) }
    MenuEntry { width: parent.width; iconName: "code"; text: "Inspeccionar"; onChosen: menu.browser.openDevTools(true) }
}
