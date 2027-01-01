import QtQuick
import QtQuick.Window
import Bandyt.Core
import Bandyt.Ui

// Lo que se ve de una pestaña. Las páginas de Bandyt son QML nativo y no abren
// ningún proceso; el motor web se crea recién cuando hace falta.
Item {
    id: content
    required property var browser
    required property int tabId
    required property url url
    required property string title
    required property bool current
    required property int index
    required property int partner
    required property bool loading
    readonly property bool internal: String(url).startsWith("bandyt:")
    readonly property string page: internal ? String(url).slice(7).split("/")[0] : ""
    readonly property string section: internal ? String(url).slice(7).split("/")[1] || "" : ""
    readonly property var web: surface.item
    property bool started: false
    property bool typed: false

    // En una vista dividida se ven dos pestañas vecinas; la activa es la que recibe las acciones.
    readonly property bool halved: partner !== 0 && !browser.pageFullscreen
    readonly property bool shown: current || (halved && partner === browser.tabs.currentId)
    readonly property bool rightHalf: { browser.tabs.currentIndex; return halved && index > browser.tabs.indexOf(partner) }
    readonly property real split: Math.round(parent.width * browser.splitRatio)
    x: rightHalf ? split + 4 : 0
    width: !halved ? parent.width : rightHalf ? parent.width - split - 4 : split - 4
    height: parent.height
    clip: halved

    visible: shown && browser.visibility !== Window.Minimized
    enabled: shown

    function start() { if (!internal) started = true }
    function go(address, wasTyped) {
        if (web) return web.open(address, wasTyped)
        typed = wasTyped
        browser.tabs.set(tabId, "title", "")
        browser.tabs.set(tabId, "icon", "")
        browser.tabs.set(tabId, "url", address)
        started = true
    }
    function requestClose() { if (web) web.requestClose(); else browser.tabs.close(tabId) }
    function applyLife(life) { if (web) web.applyLife(life) }

    onShownChanged: if (shown) start()
    onInternalChanged: if (internal) { started = false; browser.tabs.set(tabId, "life", 0); browser.tabs.set(tabId, "pid", 0) }
    // Más tarde: si la pestaña se está insertando, cambiar el modelo ahora le pondría el título a otra.
    onPageChanged: Qt.callLater(name)
    function name() {
        const names = { inicio: "Inicio", historial: "Historial", marcadores: "Marcadores", descargas: "Descargas", ajustes: "Ajustes", rendimiento: "Rendimiento", claves: "Contraseñas", extensiones: "Extensiones", quickzap: "Quickzap", memoria: "Memoria de Quickzap", dispositivos: "Dispositivos" }
        if (internal) { browser.tabs.set(tabId, "title", names[page] || "Página inexistente"); browser.tabs.set(tabId, "icon", "") }
    }
    Component.onCompleted: {
        browser.contents[tabId] = content
        browser.contentsRevision++
        if (shown) start()
    }
    Component.onDestruction: if (browser && browser.contents && browser.contents[tabId] === content) {
        delete browser.contents[tabId]
        browser.contentsRevision++
    }

    Loader {
        id: surface
        anchors.fill: parent
        active: content.started
        sourceComponent: WebSurface {
            tabId: content.tabId
            browser: content.browser
            target: content.url
            typed: content.typed
            visible: content.visible && !failure
        }
    }
    Loader {
        anchors.fill: parent
        active: content.internal && content.shown
        focus: active && content.current
        source: {
            const files = { inicio: "StartPage", historial: "HistoryPage", marcadores: "BookmarksPage", descargas: "DownloadsPage", ajustes: "SettingsPage", rendimiento: "PerformancePage", claves: "PasswordsPage", extensiones: "ExtensionsPage", quickzap: "QuickzapPage", memoria: "MemoryPage", dispositivos: "DevicesPage" }
            return content.internal ? Qt.resolvedUrl("../pages/" + (files[content.page] || "MissingPage") + ".qml") : ""
        }
        onLoaded: {
            item.browser = content.browser
            if (item.section !== undefined) item.section = Qt.binding(() => content.section)
        }
    }
    Loader {
        anchors.fill: parent
        active: content.web !== null && content.web !== undefined && content.web.failure !== null
        sourceComponent: ErrorPane { surface: content.web; browser: content.browser }
    }
    Loader { // solo existe sobre los resultados de un buscador
        readonly property string query: !content.internal && Settings.assistant && Assistant.available && Settings.searchAnswers !== "off" && !content.browser.isPrivate
            ? Urls.searchedText(content.url) : ""
        active: query !== "" && !!content.web && !content.web.failure && (content.shown || item !== null)
        anchors.fill: parent
        sourceComponent: Item {
            SearchAnswer { browser: content.browser; surface: content.web; query: parent.parent.query; anchors { top: parent.top; right: parent.right; margins: 12; rightMargin: 20 } }
        }
    }
    Loader {
        active: !!content.web && content.web.reading !== null
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 20 }
        sourceComponent: ReaderBar { surface: content.web }
    }
    LoginPrompt {
        browser: content.browser
        surface: content.web
        anchors { right: parent.right; rightMargin: 12 }
        y: 10
    }
    PermissionPrompt {
        browser: content.browser
        surface: content.web
        x: 12
        y: 10
    }
    Rectangle { visible: content.halved && content.current; z: 9; width: parent.width; height: 2; color: Theme.accent }
    MouseArea { // el primer clic en la otra mitad la activa y sigue de largo hasta la página
        anchors.fill: parent
        z: 10
        visible: content.shown && !content.current
        acceptedButtons: Qt.AllButtons
        onPressed: e => { content.browser.tabs.activate(content.tabId); Qt.callLater(content.browser.focusPage); e.accepted = false }
    }
}
