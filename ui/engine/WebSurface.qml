import QtQuick
import QtWebChannel
import QtWebEngine
import Bandyt.Core
import Bandyt.Ui

// Único archivo de la interfaz (junto con DevTools) que conoce a QtWebEngine.
// Hacia afuera expone lo mínimo: navegar, estado y avisos.
WebEngineView {
    id: view
    required property int tabId
    required property var browser
    property url target          // primera dirección a cargar
    property bool typed: false   // escrita sin esquema: si https falla, se prueba http
    property bool painted: false // ya hay algo para mostrar
    property var failure: null   // { kind, url, text }
    property var pendingCertificate: null
    property var trustedHosts: []
    property bool dirty: false   // formulario con cambios sin enviar
    property url recorded
    property bool closing: false
    property int matches: 0
    property int activeMatch: 0
    property var permissionQueue: []
    property var devTools: null  // ventana de herramientas, si está abierta
    readonly property int inspectAction: WebEngineView.InspectElement
    readonly property var tabs: browser.tabs
    readonly property bool insecureCertificate: trustedHosts.indexOf(Urls.host(url)) >= 0

    // ---- Contraseñas: un guion en un mundo aislado que la página no puede ver ----
    property var logins: []            // guardadas para este sitio
    property bool loginForm: false     // hay un campo de contraseña
    property var candidate: null       // { origin, user, password, kind } para ofrecer guardar
    readonly property var submitted: candidate && !waiting.running ? candidate : null
    webChannelWorld: WebEngineScript.ApplicationWorld
    webChannel: WebChannel { registeredObjects: [bridge] }
    QtObject {
        id: bridge
        WebChannel.id: "bandyt"
        function formSeen(origin) { if (origin === Urls.origin(view.url)) view.loginFormSeen() }
        // Guion de página (assets/scripts/pagina.js y traducir.js).
        function hide(address, names, first) { return Engine.ads.hide(address, names, first) }
        function holes(address, frames) { return Engine.ads.holes(address, frames) }
        function language(address, code, article) { if (address !== String(view.url)) return; view.article = article === true; view.languageSeen(code) }
        function translate(run, ids, texts) { view.translateTexts(run, ids, texts) }
        function translated(run, idle) { if (run === view.run) view.translating = !idle }
        function submitted(origin, user, password) {
            if (view.browser.isPrivate || !Settings.savePasswords || !password) return
            const kind = Vault.compare(origin, user, password)
            if (kind !== "new" && kind !== "changed") return
            view.candidate = { origin: origin, user: user, password: password, kind: kind }
            waiting.restart()
        }
    }
    Timer { id: waiting; interval: 1200 } // deja que el sitio responda antes de preguntar
    function loginFormSeen() {
        const first = !loginForm
        logins = Vault.loginsFor(Urls.origin(url))
        loginForm = true
        const safe = String(url).startsWith("https:") || Urls.host(url) === "localhost"
        if (first && safe && logins.length === 1 && Settings.autofillPasswords && !browser.isPrivate) fillLogin(logins[0])
    }
    function fillLogin(login) {
        const secret = Vault.password(login.id)
        if (secret === "") return Vault.master ? browser.dialogs.master(() => fillLogin(login)) : browser.toast(Vault.error || "No se pudo leer la contraseña")
        const args = JSON.stringify([Urls.origin(url), login.username, secret])
        runJavaScript("globalThis.__bandytFill && globalThis.__bandytFill(..." + args + ")", WebEngineScript.ApplicationWorld)
    }

    // ---- Traducción ----
    property string language: ""       // idioma de la página
    property var translation: null     // { from, to, host } mientras se muestra traducida
    property var carried: null         // la anterior: al seguir en el mismo sitio, sigue traducido
    property bool translating: false
    property int run: 0
    readonly property string translateTo: Settings.translateTo || Engine.translator.systemLanguage()
    readonly property bool foreign: language !== "" && language !== translateTo && Engine.translator.name(language) !== ""
    function languageSeen(code) {
        language = ({ nb: "no", nn: "no", iw: "he", in: "id" })[code] || code
        if (translation || !foreign) return
        const same = carried && carried.host === Urls.host(url) && carried.from === language
        if (same) translatePage(carried.from, carried.to)
        else if (Settings.translateAlways.indexOf(language) >= 0 && Engine.translator.installed(language, translateTo)) translatePage(language, translateTo)
    }
    function translatePage(from, to) {
        if (!from || from === to) return
        if (translation) showOriginal()
        run++
        translation = { from: from, to: to, host: Urls.host(url) }
        translating = true
        runJavaScript(Engine.script("traducir") + "\n__bandytTr.start(" + run + ")", WebEngineScript.ApplicationWorld)
    }
    function translateTexts(ofRun, ids, texts) {
        if (!translation || ofRun !== run) return
        Engine.translator.translate("t" + tabId, translation.from, translation.to, texts, (out, error) => {
            if (!view || !translation || ofRun !== run) return
            if (error) { showOriginal(); return browser.toast(error) }
            runJavaScript("__bandytTr.put(" + ofRun + "," + JSON.stringify(ids) + "," + JSON.stringify(out) + ")", WebEngineScript.ApplicationWorld)
        })
    }
    function showOriginal() {
        Engine.translator.cancel("t" + tabId)
        runJavaScript("globalThis.__bandytTr && __bandytTr.restore()", WebEngineScript.ApplicationWorld)
        translation = null
        carried = null
        translating = false
    }

    // ---- Modo lectura ----
    property bool article: false      // la página parece un artículo
    property var reading: null        // { title, minutes, lang } mientras está abierto
    readonly property string voice: "v" + tabId
    readonly property var readerStyle: {
        const base = { size: 19, width: 680, tone: Theme.dark ? "oscuro" : "claro", font: "sans", rate: 1 }
        try { return Object.assign(base, JSON.parse(Settings.readerStyle || "{}")) } catch (e) { return base }
    }
    onReaderStyleChanged: if (reading) runJavaScript("__bandytLectura.estilo(" + JSON.stringify(readerStyle) + ")", WebEngineScript.ApplicationWorld)
    function openReader() {
        if (reading || failure) return
        runJavaScript(Engine.script("readability") + "\n;" + Engine.script("lectura") + "\n__bandytLectura.abrir(" + JSON.stringify(readerStyle) + ")", WebEngineScript.ApplicationWorld, r => {
            if (!r) return browser.toast("No se encontró un artículo en esta página")
            reading = r
            forceActiveFocus()
        })
    }
    function closeReader() {
        if (Speaker.owner === voice) Speaker.stop()
        runJavaScript("globalThis.__bandytLectura && __bandytLectura.cerrar()", WebEngineScript.ApplicationWorld)
        reading = null
    }
    function listen() {
        runJavaScript("__bandytLectura.frases()", WebEngineScript.ApplicationWorld, r => {
            if (!r || !r.texts.length) return browser.toast("No hay texto para leer")
            Speaker.speak(voice, r.texts, r.from, translation ? translation.to : language || r.lang, readerStyle.rate)
        })
    }
    Connections {
        target: Speaker
        enabled: view.reading !== null
        function onReached(owner, index) { if (owner === view.voice) view.runJavaScript("__bandytLectura.marcar(" + index + ")", WebEngineScript.ApplicationWorld) }
        function onSpeakingChanged() { if (!Speaker.speaking) view.runJavaScript("globalThis.__bandytLectura && __bandytLectura.marcar(-1)", WebEngineScript.ApplicationWorld) }
        function onFailed() { view.browser.toast("La voz del sistema no respondió") }
    }

    // Oculta para siempre, en este sitio, el elemento de un punto de la página.
    function hideAt(x, y) {
        runJavaScript(PageScripts.pick.replace("X,Y", Math.round(x / zoomFactor) + "," + Math.round(y / zoomFactor)), WebEngineScript.ApplicationWorld, selector => {
            if (!selector) return browser.toast("Ese elemento no se puede ocultar")
            const rule = Urls.host(url).replace(/^www\./, "") + "##" + selector, before = Settings.ownFilters
            Settings.ownFilters = before + (before && !before.endsWith("\n") ? "\n" : "") + rule
            runJavaScript("__bandytPage.hide([" + JSON.stringify(selector) + "])", WebEngineScript.ApplicationWorld)
            browser.toast("Oculto en este sitio", "Deshacer", () => { Settings.ownFilters = Settings.ownFilters.split("\n").filter(l => l !== rule).join("\n"); view.reload() })
        })
    }

    profile: browser.profile
    userScripts.collection: [{
        name: "bandyt-pagina", injectionPoint: WebEngineScript.DocumentCreation,
        worldId: WebEngineScript.ApplicationWorld, runsOnSubFrames: false,
        sourceUrl: "qrc:/bandyt/scripts/pagina.js"
    }, {
        name: "bandyt-contrasenas", injectionPoint: WebEngineScript.DocumentReady,
        worldId: WebEngineScript.ApplicationWorld, runsOnSubFrames: false,
        sourceUrl: "qrc:/bandyt/scripts/contrasenas.js"
    }].concat(Settings.preloadLinks ? [{
        name: "bandyt-adelantar", injectionPoint: WebEngineScript.DocumentReady,
        worldId: WebEngineScript.ApplicationWorld, runsOnSubFrames: false,
        sourceUrl: "qrc:/bandyt/scripts/adelantar.js"
    }] : []).concat([{ // en el acceso a Google, JavaScript también ve la identificación real del motor
        name: "bandyt-identidad", injectionPoint: WebEngineScript.DocumentCreation,
        worldId: WebEngineScript.MainWorld, runsOnSubFrames: true,
        sourceCode: "// ==UserScript==\n// @match https://accounts.google.com/*\n// @match https://accounts.youtube.com/*\n// ==/UserScript==\n" +
            "(() => { const real = " + JSON.stringify(Engine.realAgent) + ";" +
            " Object.defineProperty(Navigator.prototype, 'userAgent', { get: () => real, configurable: true });" +
            " Object.defineProperty(Navigator.prototype, 'appVersion', { get: () => real.replace(/^Mozilla\\//, ''), configurable: true }) })()"
    }])
    backgroundColor: "white"
    settings.errorPageEnabled: false
    settings.pluginsEnabled: true
    settings.pdfViewerEnabled: true
    settings.fullScreenSupportEnabled: true
    settings.screenCaptureEnabled: true
    settings.scrollAnimatorEnabled: Settings.smoothScrolling && !Settings.reduceMotion
    settings.javascriptCanAccessClipboard: true
    settings.javascriptCanPaste: false
    settings.dnsPrefetchEnabled: true
    settings.focusOnNavigationEnabled: false
    settings.localContentCanAccessRemoteUrls: false
    settings.touchIconsEnabled: false

    function open(address, wasTyped) {
        failure = null
        typed = wasTyped
        target = address
        url = address
    }
    function retry() {
        const f = failure
        failure = null
        pendingCertificate = null
        if (f && f.url && String(f.url) !== String(url)) url = f.url
        else reload()
    }
    function trustAndContinue() {
        const e = pendingCertificate
        trustedHosts = trustedHosts.concat([failure.host])
        pendingCertificate = null
        failure = null
        e.acceptCertificate()
    }
    function rejectCertificate() {
        if (pendingCertificate) pendingCertificate.rejectCertificate()
        pendingCertificate = null
        failure = null
    }

    Component.onCompleted: {
        audioMuted = tabs.get(tabId, "muted") === true
        if (String(target) !== "") url = target
        tabs.set(tabId, "life", 1)
    }

    Component.onDestruction: {
        Engine.translator.cancel("t" + tabId)
        if (Speaker.owner === voice) Speaker.stop()
        if (devTools) devTools.close()
    }

    // ---------- Estado hacia el modelo ----------
    onUrlChanged: {
        const s = String(url)
        if (s === "" || (s === "about:blank" && String(target) !== "")) return
        tabs.set(tabId, "url", url)
        inPage.restart()
    }
    onTitleChanged: {
        tabs.set(tabId, "title", title)
        if (remembers()) History.setTitle(url, title)
    }
    onIconChanged: {
        tabs.set(tabId, "icon", icon)
        if (!browser.isPrivate) History.setIcon(url, icon)
    }
    onRecentlyAudibleChanged: on => tabs.set(tabId, "audible", on)
    onAudioMutedChanged: if (!early) tabs.set(tabId, "muted", audioMuted)
    // ---- Cargada porque el puntero está sobre su pestaña: hasta que se la mire, en silencio y sin historial. ----
    property bool early: false
    function prepare() {
        early = true
        audioMuted = true
        if (lifecycleState === WebEngineView.LifecycleState.Discarded) lifecycleState = WebEngineView.LifecycleState.Active
    }
    onVisibleChanged: if (visible && early) {
        audioMuted = tabs.get(tabId, "muted") === true
        early = false
        if (!loading && !failure) record()
    }
    onRenderProcessPidChanged: tabs.set(tabId, "pid", renderProcessPid)
    onLifecycleStateChanged: tabs.set(tabId, "life", 1 + lifecycleState)
    onLoadProgressChanged: if (loadProgress >= 40) painted = true
    onLinkHovered: link => { if (visible) browser.hoveredLink = String(link) }

    Timer { // cambio de dirección sin carga: navegación interna del sitio (pushState)
        id: inPage
        interval: 400
        onTriggered: if (!view.loading && !view.failure) view.record()
    }

    function remembers() { return !browser.isPrivate && Settings.rememberHistory }
    function record() {
        const bare = String(url).split("#")[0]
        if (!remembers() || early || failure || bare === String(recorded)) return
        recorded = bare
        History.addVisit(url, title)
        gleaned = false
    }

    // ---- Texto para buscar en el historial. Solo de lo que se miró unos segundos. ----
    property bool gleaned: true
    Timer {
        interval: 4000
        running: !view.gleaned && view.visible && !view.loading
        onTriggered: {
            view.gleaned = true
            const from = String(view.url), host = Urls.host(view.url)
            if (!view.remembers() || !Settings.indexPages || view.loginForm || view.failure || Settings.indexExceptions.some(e => host === e || host.endsWith("." + e))) return
            view.runJavaScript(PageScripts.glean, WebEngineScript.ApplicationWorld, text => { if (text && String(view.url) === from) History.setText(view.url, text) })
        }
    }

    onLoadingChanged: info => {
        tabs.set(tabId, "loading", info.status === WebEngineView.LoadStartedStatus)
        switch (info.status) {
        case WebEngineView.LoadStartedStatus:
            if (!pendingCertificate) failure = null
            permissionQueue = []
            if (translation) { carried = translation; translation = null; translating = false; Engine.translator.cancel("t" + tabId) }
            language = ""
            article = false
            if (reading) { reading = null; if (Speaker.owner === voice) Speaker.stop() }
            loginForm = false
            logins = []
            dirty = false
            recorded = ""
            break
        case WebEngineView.LoadSucceededStatus:
            painted = true
            typed = false
            upgraded = ""
            tabs.set(tabId, "pid", renderProcessPid)
            record()
            const z = tabs.get(tabId, "zoom")
            if (z && Math.abs(z - zoomFactor) > 0.01) zoomFactor = z
            break
        case WebEngineView.LoadStoppedStatus:
            painted = true
            break
        case WebEngineView.LoadFailedStatus:
            painted = true
            if (info.errorCode === -3 || info.isDownload || pendingCertificate) break // cancelada o convertida en descarga
            if (upgraded !== "" && upgraded === Urls.host(info.url) && String(info.url).startsWith("https://")) {
                upgraded = ""
                block("insecure", Urls.withScheme(info.url, "http"), Urls.host(info.url))
                break
            }
            if (typed && Settings.httpsFirst && !Urls.isLocalHost(Urls.host(info.url)) && info.errorDomain === WebEngineView.ConnectionErrorDomain && info.errorCode !== -105 && info.errorCode !== -106) {
                typed = false
                block("insecure", Urls.withScheme(info.url, "http"), Urls.host(info.url))
                break
            }
            if (typed && String(info.url).startsWith("https://") && info.errorDomain === WebEngineView.ConnectionErrorDomain) {
                typed = false
                const plain = Urls.withScheme(info.url, "http")
                Qt.callLater(() => { view.target = plain; view.url = plain })
                break
            }
            typed = false
            failure = { kind: "load", url: info.url, host: Urls.host(info.url), code: info.errorCode, text: info.errorString.replace(/<[^>]*>|\$\d/g, "").trim(), domain: info.errorDomain }
            tabs.set(tabId, "url", info.url)
            tabs.set(tabId, "title", Urls.prettyHost(info.url) || String(info.url))
            tabs.set(tabId, "icon", "")
        }
    }
    // ---------- Seguridad de la navegación ----------
    property string upgraded // dominio que se está probando por https en lugar de http
    property var acceptedRisk: []
    property string leaving // dominio de la última navegación pedida
    onNavigationRequested: request => {
        if (!request.isMainFrame) return
        const address = request.url, host = Urls.host(address), scheme = String(address).split(":")[0]
        if (scheme !== "http" && scheme !== "https") return
        if (Engine.threats.matches(host) && acceptedRisk.indexOf(host) < 0) {
            request.reject()
            return block("danger", address, host)
        }
        // Tras una redirección el motor ya no deja cambiar la identificación: se entra de nuevo, directo.
        if (request.navigationType === WebEngineNavigationRequest.RedirectNavigation && Engine.needsRealAgent(host) && !Engine.needsRealAgent(leaving)) {
            leaving = host
            request.reject()
            Qt.callLater(() => { view.url = address })
            return
        }
        leaving = host
        if (scheme === "https" || !Settings.httpsFirst || Urls.isLocalHost(host) || Settings.httpExceptions.indexOf(host) >= 0) return
        request.reject()
        // El sitio devuelve a http aun entrando por https: no hay versión segura.
        if (upgraded === host) return block("insecure", address, host)
        upgraded = host
        upgradeLimit.restart()
        Qt.callLater(() => { view.url = Urls.withScheme(address, "https") })
    }
    Timer { // un servidor sin HTTPS puede quedarse callado en vez de rechazar
        id: upgradeLimit
        interval: 6000
        onTriggered: if (view.upgraded !== "" && view.loading && view.loadProgress < 40) {
            const host = view.upgraded, address = Urls.withScheme(view.url, "http")
            view.upgraded = ""
            view.stop()
            view.block("insecure", address, host)
        }
    }
    function block(kind, address, host) {
        painted = true
        Qt.callLater(() => {
            failure = { kind: kind, url: address, host: host, code: 0, text: "" }
            tabs.set(tabId, "url", address)
            tabs.set(tabId, "title", Urls.prettyHost(address))
            tabs.set(tabId, "loading", false)
        })
    }
    function proceed() {
        const f = failure
        if (f.kind === "danger") acceptedRisk = acceptedRisk.concat([f.host])
        else Settings.httpExceptions = Settings.httpExceptions.concat([f.host])
        upgraded = ""
        failure = null
        url = f.url
    }
    onRenderProcessTerminated: (status, code) => {
        if (status !== WebEngineView.NormalTerminationStatus)
            failure = { kind: "crash", url: url, host: Urls.host(url), code: code, text: "" }
    }
    onCertificateError: error => {
        if (!error.isMainFrame) return error.rejectCertificate()
        if (trustedHosts.indexOf(Urls.host(error.url)) >= 0) return error.acceptCertificate()
        error.defer()
        pendingCertificate = error
        painted = true
        failure = { kind: "certificate", url: error.url, host: Urls.host(error.url), text: error.description, overridable: error.overridable }
    }

    // ---------- Pedidos de la página ----------
    onNewWindowRequested: request => {
        const background = request.destination === WebEngineNewWindowRequest.InNewBackgroundTab
        if (request.userInitiated) return browser.adopt(request, tabId, background)
        const address = request.requestedUrl
        browser.toast("Se bloqueó una ventana emergente de " + Urls.prettyHost(url), "Abrir",
                      () => browser.openTab(address, { openerId: tabId }))
    }
    onWindowCloseRequested: tabs.close(tabId)
    onFullScreenRequested: request => {
        request.accept()
        if (request.toggleOn) {
            if (browser.visibility !== 5) { browser.visibilityBefore = browser.visibility; browser.showFullScreen() }
            browser.pageFullscreen = true
            browser.toast("Pantalla completa. Esc para salir.")
        } else {
            browser.pageFullscreen = false
            browser.visibility = browser.visibilityBefore
        }
    }
    onContextMenuRequested: request => { request.accepted = true; browser.showPageMenu(view, request) }
    onJavaScriptDialogRequested: request => {
        request.accepted = true
        closeGuard.stop()
        const kind = request.type === JavaScriptDialogRequest.DialogTypePrompt ? "prompt"
                   : request.type === JavaScriptDialogRequest.DialogTypeConfirm ? "confirm"
                   : request.type === JavaScriptDialogRequest.DialogTypeBeforeUnload ? "unload" : "alert"
        browser.tabs.activate(tabId)
        browser.dialogs.script(kind, request, Urls.prettyHost(url))
    }
    onAuthenticationDialogRequested: request => {
        request.accepted = true
        browser.dialogs.authenticate(request)
    }
    onDesktopMediaRequested: request => browser.dialogs.pickScreen(request)
    onPrintRequested: browser.printPage()
    property var printing: null // { path, options } de lo que va a la impresora
    function sendToPrinter(options) {
        const path = System.temporaryPdf()
        if (!path) return browser.toast("No se pudo preparar la impresión")
        printing = { path: path, options: options }
        printToPdf(path)
    }
    onPdfPrintingFinished: (path, ok) => {
        if (printing && path === printing.path) {
            const job = printing
            printing = null
            return browser.toast(ok && System.print(job.path, job.options) ? "Enviado a la impresora" : "No se pudo imprimir. Revisá la impresora en los ajustes del sistema")
        }
        finishedPdf(path, ok)
    }
    function finishedPdf(path, ok) { ok
        ? browser.toast("Página guardada como PDF", "Abrir", () => System.openFile(path))
        : browser.toast("No se pudo guardar el PDF") }
    onFindTextFinished: result => { matches = result.numberOfMatches; activeMatch = result.activeMatch }
    onPermissionRequested: permission => {
        const type = Permissions.typeFor(permission.permissionType)
        // Una ventana privada no hereda ni deja permisos guardados.
        const saved = type === "" ? 2 : browser.isPrivate && type !== "pointer" ? 0 : Permissions.decision(permission.origin, type)
        if (saved === 1) permission.grant()
        else if (saved === 2) permission.deny()
        else permissionQueue = permissionQueue.concat([{ permission: permission, type: type, origin: permission.origin }])
    }
    function answerPermission(allow, remember) {
        const p = permissionQueue[0]
        permissionQueue = permissionQueue.slice(1)
        if (remember && !browser.isPrivate) Permissions.remember(p.origin, p.type, allow)
        if (allow) p.permission.grant()
        else p.permission.deny()
    }

    // Texto visible, para preguntarle a Quickzap por esta página.
    function readText(callback, whole) {
        runJavaScript("(() => { const s = " + (whole ? "''" : "String(getSelection())") + "; if (s.length > 200) return s;" +
                      " const m = document.querySelector('article, main, [role=main]'); const t = m ? m.innerText : '';" +
                      " return (t.length > 400 ? t : document.body ? document.body.innerText : '').slice(0, " + (whole ? 60000 : 20000) + ") })()",
                      WebEngineScript.ApplicationWorld, r => callback(String(r || "")))
    }

    // Resultados de un buscador: títulos con enlace y el texto que los acompaña. Sin selectores
    // propios de cada buscador, que cambian seguido. No hace ningún pedido: lee lo que ya se cargó.
    function readResults(callback) {
        runJavaScript(PageScripts.results, WebEngineScript.ApplicationWorld, r => callback(r || []))
    }

    // ---------- Búsqueda en la página ----------
    function find(text, backwards) {
        if (text === "") { findText(""); matches = 0; activeMatch = 0 }
        else if (backwards) findText(text, WebEngineView.FindBackward)
        else findText(text)
    }

    // ---------- Cierre y ciclo de vida ----------
    function requestClose() {
        if (closing || failure || lifecycleState !== WebEngineView.LifecycleState.Active || url.toString() === "")
            return tabs.close(tabId)
        closing = true
        closeGuard.start()
        triggerWebAction(WebEngineView.RequestClose) // respeta "hay cambios sin guardar"
    }
    function closeRefused() { closing = false }
    Timer { id: closeGuard; interval: 700; onTriggered: view.tabs.close(view.tabId) } // la página no responde

    readonly property string dirtyProbe: "(() => { for (const e of document.querySelectorAll('input,textarea,select')) {" +
        " if (['hidden','submit','button','search','range','color'].includes(e.type)) continue;" +
        " if (e.type === 'checkbox' || e.type === 'radio') { if (e.checked !== e.defaultChecked) return true; }" +
        " else if (e.tagName === 'SELECT') { continue; }" +
        " else if (e.value !== e.defaultValue && e.value.trim() !== '') return true; }" +
        " for (const e of document.querySelectorAll('[contenteditable=\"\"],[contenteditable=\"true\"]'))" +
        " if (e.innerText.trim() !== '') return true; return false; })()"

    function applyLife(life) {
        if (visible) return
        if (lifecycleState === WebEngineView.LifecycleState.Active)
            runJavaScript(dirtyProbe, WebEngineScript.ApplicationWorld, result => { dirty = result === true; settle(life) })
        else settle(life)
    }
    // Nada que el motor considere en curso: llamadas, grabaciones, herramientas abiertas.
    function quiet() { return recommendedState !== WebEngineView.LifecycleState.Active }
    // Un video grande andando, aunque sea sin sonido, es algo que se está mirando.
    function whenIdle(done) {
        runJavaScript("[...document.querySelectorAll('video')].some(v => { const r = v.getBoundingClientRect(); return !v.paused && !v.ended && r.width * r.height > innerWidth * innerHeight * 0.2 && r.bottom > 0 && r.top < innerHeight })",
                      WebEngineScript.ApplicationWorld, playing => { if (!playing) done() })
    }
    function settle(life) {
        // El motor sabe si hay audio, llamadas, herramientas abiertas, etc.
        if (visible || recommendedState === WebEngineView.LifecycleState.Active) return
        const discard = life === 3 && !dirty && recommendedState === WebEngineView.LifecycleState.Discarded
        const next = discard ? WebEngineView.LifecycleState.Discarded : WebEngineView.LifecycleState.Frozen
        if (next > lifecycleState) lifecycleState = next
    }

    Rectangle { anchors.fill: parent; color: Theme.page; visible: !view.painted }
}
