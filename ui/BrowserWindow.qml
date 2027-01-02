import QtQuick
import QtQuick.Window
import QtQuick.Dialogs
import Bandyt.Core
import Bandyt.Ui

Window {
    id: win
    required property var app
    property bool isPrivate: false
    property int geometryOffset: 0
    property alias tabs: tabModel
    readonly property var profile: isPrivate ? Engine.acquirePrivate() : Engine.profile
    readonly property bool sideTabs: Settings.tabLayout === "side"
    readonly property bool framed: Settings.systemFrame
    readonly property bool filled: visibility === Window.Maximized || visibility === Window.FullScreen
    readonly property color frameColor: isPrivate ? Theme.privateFrame : Theme.frame
    readonly property bool translucent: Settings.translucentTabs && !sideTabs
    readonly property color panelColor: isPrivate ? Theme.privatePanel : Theme.panel

    // Contenido de cada pestaña, por id.
    property var contents: ({})
    property int contentsRevision: 0
    readonly property var content: { contentsRevision; return contents[tabModel.currentId] || null }
    readonly property var web: content ? content.web : null
    // Con un aviso en pantalla se muestra la dirección que lo provocó.
    readonly property url currentUrl: web && web.failure ? web.failure.url : content ? content.url : ""
    readonly property bool onInternal: content ? content.internal : true

    property bool settled: false // las pestañas iniciales ya están puestas
    property bool pageFullscreen: false
    property int visibilityBefore: Window.Windowed
    property string hoveredLink
    property bool assistantOpen: false
    property string pendingQuestion
    property real splitRatio: 0.5

    // Nunca más grande que la pantalla: los botones de la ventana quedarían afuera.
    width: fit(Settings.windowWidth, Screen.desktopAvailableWidth)
    height: fit(Settings.windowHeight, Screen.desktopAvailableHeight)
    function fit(wanted, room) { return room > 600 ? Math.min(wanted, room - 24) : wanted }
    minimumWidth: 480
    minimumHeight: 360
    color: framed || filled ? frameColor : "transparent" // solo por las esquinas redondeadas
    flags: framed ? Qt.Window : Qt.Window | Qt.FramelessWindowHint
    title: (content && content.title ? content.title + " · " : "") + (isPrivate ? "Bandyt (privada)" : "Bandyt")

    TabModel {
        id: tabModel
        onAboutToClose: System.trimSoon()
        onEmptied: win.close()
        onCurrentChanged: { win.hoveredLink = ""; findBar.close() }
    }

    // ---------- Acciones ----------
    function openTab(url, options) {
        if (String(url).startsWith("bandyt:quickzap?")) { askAssistant(decodeURIComponent(String(url).split("?").slice(1).join("?"))); return tabModel.currentId }
        const o = options || {}
        const id = tabModel.add(url, o)
        if (o.background && !o.lazy) startTab(id)
        if (!o.background && isInternal(url) && String(url) === "bandyt:inicio") Qt.callLater(focusAddress)
        return id
    }
    function warmTab(id) { const c = contents[id]; if (c && Settings.preloadLinks) c.warm() }
    function startTab(id) { const c = contents[id]; if (c) c.start() }
    function isInternal(url) { return String(url).startsWith("bandyt:") }
    // Quickzap: la pregunta viaja por propiedad y no queda en la sesión ni en el historial.
    function askAssistant(text) {
        pendingQuestion = text
        if (onInternal) { tabModel.set(tabModel.currentId, "url", "bandyt:inicio"); tabModel.set(tabModel.currentId, "url", "bandyt:quickzap") }
        else openTab("bandyt:quickzap")
    }
    function toggleAssistant() {
        if (!Settings.assistant) return
        assistantOpen = !assistantOpen
        if (!assistantOpen) focusPage()
    }
    function askInPanel(text) {
        assistantOpen = true
        assistantPanel.item.ask(text)
    }
    function newGroup(id) {
        const g = tabModel.createGroup(id)
        Qt.callLater(() => { const chip = (sideTabs ? side.item : strip).chipFor(g); if (chip) showGroupMenu(g, chip) })
    }
    function showGroupMenu(group, item) { groupMenu.openFor(group, item) }
    function splitWith(id) { tabModel.split(tabModel.currentId, id) }
    // Abre una dirección al lado de la página actual.
    function openBeside(url) {
        const now = tabModel.currentId
        const id = tabModel.add(url, { openerId: now, background: true })
        tabModel.split(now, id)
        startTab(id)
        return id
    }
    function toggleSplit() {
        if (tabModel.splitId) tabModel.unsplit(tabModel.currentId)
        else { const id = openBeside("bandyt:inicio"); tabModel.activate(id); Qt.callLater(focusAddress) }
    }
    function newTab() { openTab("bandyt:inicio") }
    function openInternal(url) {
        for (let i = 0; i < tabModel.count; ++i)
            if (String(tabModel.get(tabModel.idAt(i), "url")).split("/")[0] === url.split("/")[0]) {
                tabModel.set(tabModel.idAt(i), "url", url)
                return tabModel.activateIndex(i)
            }
        if (String(currentUrl) === "bandyt:inicio") tabModel.set(tabModel.currentId, "url", url)
        else openTab(url)
    }
    // Lleva la pestaña actual a una dirección.
    function navigate(url, typed) {
        if (!url || String(url) === "") return
        if (String(url).startsWith("bandyt:quickzap?")) return askAssistant(decodeURIComponent(String(url).split("?").slice(1).join("?")))
        if (!content) { openTab(url); return }
        if (isInternal(url)) {
            if (onInternal) tabModel.set(tabModel.currentId, "url", url)
            else openInternal(String(url))
            return
        }
        content.go(url, typed === true)
        focusPage()
    }
    function goHome() { navigate(isInternal(Settings.homePage) ? Settings.homePage : Urls.resolve(Settings.homePage)) }
    function closeTab(id) {
        const c = contents[id]
        if (c) c.requestClose()
        else tabModel.close(id)
    }
    // Una página pidió abrir otra (enlace, ventana emergente).
    function adopt(request, openerId, background) {
        const id = tabModel.add("", { openerId: openerId, background: background })
        const c = contents[id]
        c.start()
        request.openIn(c.web)
    }
    function toggleBookmark() {
        if (onInternal) return
        if (!Bookmarks.contains(currentUrl))
            Bookmarks.add(currentUrl, content.title, "", tabModel.get(tabModel.currentId, "icon"))
        navBar.editBookmark()
    }
    function focusAddress() { navBar.focusAddress() }
    function focusPage() { if (web) web.forceActiveFocus(); else if (content) content.forceActiveFocus() }
    function openImport() { importCard.start() }
    function importPasswords(file) {
        const run = () => {
            const n = Vault.importCsv(file)
            if (n < 0) return toast(Vault.error || "El archivo no tiene el formato esperado")
            toast("Se importaron " + n + " contraseñas. El archivo las tiene sin cifrar.", "Borrar el archivo", () => toast(System.removeExport(file) ? "Archivo borrado" : "No se pudo borrar. Hacelo a mano."))
        }
        Vault.unlock() ? run() : Vault.master ? dialogHost.master(run) : toast(Vault.error)
    }
    function toggleReader() { if (web) web.reading ? web.closeReader() : web.openReader() }
    function openTranslate() { if (web) navBar.openTranslate() }
    function toast(text, action, callback) { toasts.show(text, action || "", callback || null) }
    function zoom(step) {
        if (!web) return
        const levels = [0.25, 0.33, 0.5, 0.67, 0.75, 0.8, 0.9, 1, 1.1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4, 5]
        const now = web.zoomFactor
        let next = 1
        if (step > 0) next = levels.find(l => l > now + 0.01) || 5
        else if (step < 0) next = levels.slice().reverse().find(l => l < now - 0.01) || 0.25
        web.zoomFactor = next
        tabModel.set(tabModel.currentId, "zoom", next)
        toast("Zoom: " + Math.round(next * 100) + " %")
    }
    function toggleFullscreen() {
        if (visibility === Window.FullScreen) {
            if (web && web.isFullScreen) web.fullScreenCancelled()
            pageFullscreen = false
            visibility = visibilityBefore
        } else {
            visibilityBefore = visibility
            showFullScreen()
        }
    }
    function toggleMaximized() { visibility = visibility === Window.Maximized ? Window.Windowed : Window.Maximized }
    function bringToFront() { if (visibility === Window.Minimized) show(); raise(); requestActivate() }
    function printPage() {
        if (!web) return
        const printers = System.printers()
        printers.length ? dialogHost.printOn(printers) : savePdf()
    }
    function savePdf() {
        if (!web) return
        const name = (content.title || "página").replace(/[\\/:*?"<>|\x00-\x1f]/g, " ").trim().slice(0, 80)
        const folder = String(Downloads.directoryUrl())
        pdfDialog.currentFolder = folder
        pdfDialog.selectedFile = folder + "/" + encodeURIComponent(name) + ".pdf"
        pdfDialog.open()
    }
    function openFind() { if (web) findBar.open() }
    function showPageMenu(view, request) { pageMenu.openFor(view, request) }
    function showTabMenu(id, item) { tabMenu.openFor(id, item) }
    function showMainMenu() { navBar.openMenu() }
    function muteTab(id, muted) {
        tabModel.set(id, "muted", muted)
        const c = contents[id]
        if (c && c.web) c.web.audioMuted = muted
    }
    function openDevTools(inspectElement) {
        if (!web) return
        if (!web.devTools) web.devTools = devToolsComponent.createObject(null, { inspected: web })
        else web.devTools.requestActivate()
        if (inspectElement) web.triggerWebAction(web.inspectAction)
    }
    readonly property Component devToolsComponent: Component { DevTools {} }
    onVisibilityChanged: () => { if (win.visibility === Window.Minimized) { releaseResources(); System.trimMemory() } }
    function discard() { Session.untrack(tabModel); destroy() }

    property alias dialogs: dialogHost

    onClosing: close => {
        if (!isPrivate) {
            if (!app.quitting) Session.untrack(tabModel)
            if (visibility === Window.Windowed) { Settings.windowWidth = width; Settings.windowHeight = height }
            Settings.windowMaximized = visibility === Window.Maximized
        }
        app.forget(win)
        // Primero se destruyen las vistas; recién después el perfil privado.
        const wasPrivate = isPrivate
        contents = {}
        viewHost.model = null
        if (wasPrivate) Engine.releasePrivate()
        win.destroy(50)
    }
    Component.onCompleted: {
        if (Graphics.recovered && app.windows.length === 0) Qt.callLater(() => win.toast("Bandyt se había cerrado al iniciar. Esta vez abrió con gráficos en modo compatible."))
        if (!isPrivate) {
            Session.track(tabModel)
            if (Settings.windowMaximized) visibility = Window.Maximized
        }
        if (geometryOffset) { x += geometryOffset; y += geometryOffset }
    }

    // ---------- Suspensión de pestañas ----------
    Timer {
        // Sin pestañas de fondo vivas no hay nada que revisar.
        interval: 10000
        repeat: true
        running: Settings.suspendTabs && tabModel.count > 1
        onTriggered: win.reviewTabs()
    }
    readonly property int courtesy: Background.level
    onCourtesyChanged: { reviewTabs(); restShown() }
    function reviewTabs() {
        Engine.planSuspension(tabModel, courtesy).forEach(a => {
            const c = contents[a.id]
            if (c) c.applyLife(a.life)
        })
        // Minimizada no se ve nada: también se detiene la página actual.
        if (visibility === Window.Minimized && courtesy !== Background.InUse && Settings.suspendTabs)
            [tabModel.currentId, tabModel.splitId].forEach(id => { const c = contents[id]; if (c && c.mayRest()) c.applyLife(2) })
    }
    function restShown() {
        [tabModel.currentId, tabModel.splitId].forEach(id => { const c = contents[id]; if (c) courtesy === Background.Yield ? c.rest() : c.wake() })
    }
    // Texto de varias pestañas, también de las suspendidas: [{title, url, text}].
    function readTabs(ids, done) {
        const out = []
        let left = ids.length
        ids.forEach((id, i) => contents[id].readAll(text => {
            out[i] = { title: tabModel.get(id, "title"), url: String(tabModel.get(id, "url")), text: text }
            if (--left === 0) done(out.filter(p => p.text.trim() !== ""))
        }))
    }
    function webTabs() {
        const out = []
        for (let i = 0; i < tabModel.count; ++i) if (!isInternal(tabModel.get(tabModel.idAt(i), "url")) && String(tabModel.get(tabModel.idAt(i), "url")) !== "") out.push(tabModel.idAt(i))
        return out
    }
    function askAboutTabs(ids, text) { assistantOpen = true; assistantPanel.item.askAbout(ids, text) }
    // Va a la pestaña que ya tiene esa dirección, o la abre.
    function showUrl(url) {
        const id = webTabs().find(t => String(tabModel.get(t, "url")) === String(url))
        id ? tabModel.activate(id) : openTab(url)
    }

    // ---------- Estructura ----------
    Rectangle { // fondo de todo lo que no es la barra de pestañas
        anchors { fill: parent; topMargin: strip.visible ? strip.height + 1 : 0 }
        color: win.frameColor
        topLeftRadius: strip.visible || win.framed || win.filled ? 0 : 12
        topRightRadius: topLeftRadius
    }
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        topLeftRadius: win.framed || win.filled ? 0 : 12
        topRightRadius: topLeftRadius
        border.width: win.framed || win.filled ? 0 : 1
        border.color: Theme.line
    }

    Item {
        id: shell
        anchors.fill: parent
        anchors.margins: win.framed || win.filled ? 0 : 1

        TabStrip {
            id: strip
            browser: win
            width: parent.width
            visible: !win.sideTabs && !win.pageFullscreen
            height: visible ? (Settings.compact ? 36 : 42) : 0
        }
        NavBar {
            id: navBar
            browser: win
            width: parent.width
            anchors.top: strip.bottom
            visible: !win.pageFullscreen
            height: visible ? (Settings.compact ? 40 : 46) : 0
        }
        BookmarkBar {
            id: bookmarkBar
            browser: win
            width: parent.width
            anchors.top: navBar.bottom
            visible: Settings.showBookmarksBar && !win.pageFullscreen
            height: visible ? 34 : 0
        }
        Rectangle { anchors { top: bookmarkBar.bottom; left: parent.left; right: parent.right }
            z: 2; height: 1; color: Theme.line; visible: !win.pageFullscreen }

        Loader {
            id: side
            active: win.sideTabs
            visible: active && !win.pageFullscreen
            anchors { top: bookmarkBar.bottom; bottom: parent.bottom; left: parent.left }
            width: visible && item ? item.implicitWidth : 0
            sourceComponent: SideTabs { browser: win }
        }

        Loader { // cerrado no existe: ni memoria ni proceso
            id: assistantPanel
            active: win.assistantOpen && Settings.assistant
            visible: active && !win.pageFullscreen
            anchors { top: bookmarkBar.bottom; bottom: parent.bottom; right: parent.right }
            width: visible ? Math.min(380, win.width * 0.45) : 0
            sourceComponent: QuickzapPanel { browser: win }
        }
        Rectangle {
            id: stage
            color: Theme.page
            anchors { top: bookmarkBar.bottom; left: side.right; right: assistantPanel.left; bottom: parent.bottom }
            Repeater {
                id: viewHost
                model: tabModel
                TabContent { browser: win }
            }
            Item { // divisor de la vista dividida
                visible: tabModel.splitId !== 0 && !win.pageFullscreen
                x: Math.round(stage.width * win.splitRatio) - 4
                z: 4; width: 8; height: parent.height
                Rectangle { anchors.centerIn: parent; width: 3; height: 36; radius: 1.5; color: grip.containsMouse || grip.pressed ? Theme.accent : Theme.textDim }
                MouseArea {
                    id: grip
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.SplitHCursor
                    onPositionChanged: e => { if (pressed) win.splitRatio = Math.max(0.2, Math.min(0.8, mapToItem(stage, e.x, 0).x / stage.width)) }
                    onDoubleClicked: win.splitRatio = 0.5
                }
            }
            FindBar { id: findBar; browser: win; anchors { top: parent.top; right: parent.right; topMargin: 10; rightMargin: 18 } z: 5 }
            // Destino del enlace bajo el puntero.
            Rectangle {
                visible: win.hoveredLink !== ""
                z: 5
                anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
                width: Math.min(linkText.implicitWidth + 18, stage.width * 0.6)
                height: 24
                radius: 6
                color: Theme.raised
                border.color: Theme.line
                Label { id: linkText; anchors { fill: parent; leftMargin: 9; rightMargin: 9 } text: win.hoveredLink; font.pixelSize: Theme.fontS; color: Theme.textSoft; elide: Text.ElideMiddle }
            }
            Toasts { id: toasts; z: 6; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 22 } }
        }
    }

    ResizeFrame { target: win; anchors.fill: parent; visible: !win.framed && !win.filled }
    PageMenu { id: pageMenu; browser: win }
    TabMenu { id: tabMenu; browser: win }
    GroupMenu { id: groupMenu; browser: win }
    DialogHost { id: dialogHost; browser: win }
    ImportCard { id: importCard; browser: win }
    Shortcuts { browser: win; navBar: navBar }

    FileDialog {
        id: pdfDialog
        title: "Guardar página como PDF"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pdf"
        nameFilters: ["PDF (*.pdf)"]
        onAccepted: if (win.web) win.web.printToPdf(Urls.localPath(selectedFile))
    }

    Connections {
        target: Downloads
        enabled: win.active
        function onStarted(name) { win.toast("Descargando " + name) }
        function onLocationNeeded(id, suggested) { dialogHost.askLocation(id, suggested) }
    }
    Connections {
        target: Downloads
        function onRiskFound(id, name) {
            if (win === win.app.lastNormal() || win.active) win.toast(name + " puede dañar tu equipo", "Revisar", () => win.openInternal("bandyt:descargas"))
        }
        function onFinished(id, name, ok) {
            if (win !== win.app.windows[win.app.windows.length - 1] && !win.active) return
            if (ok) win.toast("Se descargó " + name, "Ver", () => win.openInternal("bandyt:descargas"))
            else win.toast("Falló la descarga de " + name)
        }
    }
    Connections {
        target: Importer
        enabled: win.active
        function onFinished(marks, visits, error) {
            win.toast(error && !marks && !visits ? "No se pudo importar. " + error.slice(0, 120)
                : !marks && !visits ? "No había nada nuevo para traer" : "Se trajeron " + marks + " marcadores y " + visits + " visitas")
        }
    }
    Connections {
        target: Sync
        enabled: win === win.app.lastNormal()
        function onPairRequested(name) { dialogHost.confirmPairing(name); win.bringToFront() }
        function onPaired(name) { win.toast(name + " quedó vinculado") }
        function onArrived(url, title, from) {
            const id = win.openTab(url, { background: true, title: title })
            win.toast("Llegó una página desde " + from, "Ver", () => win.tabs.activate(id))
        }
    }
    Connections {
        target: Updater
        enabled: win === win.app.lastNormal()
        function onUpdated() { win.toast("Hay un motor nuevo listo. Se usa al reabrir Bandyt.") }
        function onVersionFound(version) { win.toast("Hay una versión nueva de Bandyt: " + version, "Actualizar", () => { Updater.install(); win.toast("Instalando. Podés seguir navegando.") }) }
        function onVersionInstalled(version) { win.toast("Bandyt " + version + " está listo", "Reiniciar", () => Updater.restart()) }
        function onInstallFailed(reason) { win.toast("No se pudo actualizar. " + reason.slice(0, 160)) }
    }
    Connections {
        target: Engine.extensions
        enabled: win.active
        function onMessage(text) { win.toast(text) }
        function onConfirmationNeeded(name, access) { dialogHost.confirmExtension(name, access) }
    }
    Connections {
        target: Engine
        enabled: win === win.app.lastNormal()
        function onNotificationArrived(data) {
            const n = data.source
            win.toast(data.origin + ": " + data.title + (data.message ? "\n" + data.message : ""), "Abrir",
                      () => { if (n) n.click(); win.bringToFront() })
        }
    }
}
