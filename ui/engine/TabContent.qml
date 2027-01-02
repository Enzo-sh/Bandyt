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
    function applyLife(life) { if (web && Date.now() >= warmUntil) web.applyLife(life) }
    // El puntero se detuvo en su pestaña: se adelanta la carga. Si al final no se la abre, vuelve a suspenderse.
    property double warmUntil: 0
    function warm() {
        if (shown || internal || String(url) === "" || (web && web.lifecycleState !== 2) || Stats.underPressure()) return
        warmUntil = Date.now() + 15000
        start()
        if (web) web.prepare()
    }

    // ---- Quieta: una foto de la página en lugar de la página, mientras otro programa necesita el equipo ----
    property bool still: false
    property var photo: null
    function mayRest() {
        return !!web && !web.failure && !loading && !browser.pageFullscreen && !browser.tabs.get(tabId, "audible") && !browser.tabs.get(tabId, "keepAlive")
            && Speaker.owner !== web.voice && !web.translating && Settings.suspendExceptions.indexOf(Urls.prettyHost(url)) < 0
    }
    function rest() {
        if (still || !shown || !mayRest() || !Settings.suspendTabs || browser.visibility === Window.Minimized) return
        web.whenIdle(() => {
            if (Background.level !== Background.Yield || still || !web) return
            web.grabToImage(r => { if (Background.level === Background.Yield && web) { photo = r; still = true; settle.restart() } })
        })
    }
    function wake() { settle.stop(); again.stop(); still = false; photo = null }
    Timer { id: settle; interval: 400; onTriggered: content.web && content.web.quiet() ? content.web.applyLife(2) : content.wake() } // en una llamada no se toca
    Timer { id: again; interval: 15000; onTriggered: content.rest() }

    // Todo el texto de la pestaña. Si está suspendida, el que quedó guardado; si no hay, se carga.
    function readAll(done) {
        if (!web || web.lifecycleState === 2) {
            const kept = browser.isPrivate ? "" : History.textOf(url)
            if (kept) return done(kept)
            if (web) web.lifecycleState = 0
            else start()
        } else if (web.lifecycleState === 1) web.lifecycleState = 0
        let tries = 0
        const look = () => {
            if (!content || !content.browser) return done("")
            if ((!web || loading || !web.painted) && ++tries < 50) return later(look, 250)
            web ? web.readText(done, true) : done("")
        }
        later(look, 30)
    }
    readonly property Component onceLater: Component { Timer { property var run; running: true; onTriggered: { run(); destroy() } } }
    function later(run, ms) { onceLater.createObject(content, { run: run, interval: ms }) }

    // Al recuperar la sesión varias pestañas pasan por ser la activa: recién se carga cuando se sabe cuál queda.
    readonly property bool due: shown && browser.settled
    onDueChanged: if (due) start()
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
        if (due) start()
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
            visible: content.visible && !failure && !content.still
        }
    }
    Loader {
        anchors.fill: parent
        active: content.still
        sourceComponent: Item {
            Image { anchors.fill: parent; source: content.photo ? content.photo.url : ""; cache: false; fillMode: Image.Pad; horizontalAlignment: Image.AlignLeft; verticalAlignment: Image.AlignTop }
            Rectangle {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 18 }
                width: pause.width + 50; height: 34; radius: 17; color: Theme.raised; border.color: Theme.line
                Icon { x: 14; name: "moon"; size: 16; color: Theme.textSoft; anchors.verticalCenter: parent.verticalCenter }
                Label { id: pause; x: 38; height: parent.height; text: "En pausa mientras usás otro programa"; color: Theme.textSoft }
            }
        }
    }
    HoverHandler { // mover el puntero encima la despierta; que esté apoyado ahí, no
        id: glance
        property point from: Qt.point(-1, -1)
        enabled: content.still || again.running
        onEnabledChanged: from = Qt.point(-1, -1)
        onPointChanged: {
            const p = point.scenePosition
            if (!hovered || (p.x === 0 && p.y === 0)) return
            if (from.x < 0) { from = p; return }
            if (Math.abs(p.x - from.x) + Math.abs(p.y - from.y) < 4) return
            from = p
            if (content.still) content.wake()
            again.restart()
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
