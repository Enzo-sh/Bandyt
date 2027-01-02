import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Raíz de la aplicación: crea y sigue las ventanas.
QtObject {
    id: app
    property string launchMode: "tab"
    property list<string> launchUrls: []
    property var windows: []
    property bool quitting: false

    readonly property Component windowComponent: Component { BrowserWindow {} }

    function openWindow(options) {
        const w = windowComponent.createObject(null, Object.assign({ app: app }, options))
        windows = windows.concat([w]) // asignar y no push(): así se enteran los avisos que dependen de la lista
        return w
    }
    // Primero sale el pedido de la página y después se dibuja la ventana: la respuesta llega mientras tanto.
    function present(w) { w.settled = true; Qt.callLater(() => w.show()) }
    function openPrivate(urls) {
        const w = openWindow({ isPrivate: true })
        if (urls && urls.length) urls.forEach(u => w.openTab(Urls.resolve(u)))
        else w.openTab("bandyt:inicio")
        present(w)
        return w
    }
    function openNormal(urls) {
        const w = openWindow({})
        if (urls && urls.length) urls.forEach(u => w.openTab(Urls.resolve(u)))
        else w.openTab("bandyt:inicio")
        present(w)
        return w
    }
    function openSettings(from) { from.openInternal("bandyt:ajustes") }
    function forget(w) { windows = windows.filter(x => x !== w) }
    function quit() {
        quitting = true
        Session.finish()
        windows.slice().forEach(w => w.close())
        Qt.quit()
    }
    function lastNormal() {
        const normal = windows.filter(w => !w.isPrivate)
        return normal.find(w => w.active) || normal[normal.length - 1] || null
    }

    // Otra instancia pidió abrir algo.
    function handleLaunch(mode, urls) {
        if (mode === "private") return openPrivate(urls)
        const w = lastNormal()
        if (mode === "window" || !w) return openNormal(urls)
        if (urls.length) urls.forEach(u => w.openTab(Urls.resolve(u)))
        w.bringToFront()
    }

    // Con otro programa adelante, Bandyt se achica. El detalle está en src/platform/Background.h.
    readonly property bool inFront: Qt.application.state === Qt.ApplicationActive
    onInFrontChanged: Background.away = !inFront
    readonly property Binding courtesy: Binding { target: Background; property: "mode"; value: Settings.yieldMode }
    readonly property Connections onLevel: Connections {
        target: Background
        function onLevelChanged() { if (Background.level === Background.Yield) Assistant.rest() }
    }
    readonly property Timer longGone: Timer { interval: 180000; running: Background.level === Background.Behind; onTriggered: Assistant.rest() }

    function start() {
        if (launchMode === "private") return openPrivate(launchUrls)
        let opened = 0
        if (Settings.startup === "restore") {
            for (let i = 0; i < Session.savedWindows; ++i) {
                const w = openWindow({ geometryOffset: i * 28 })
                if (Session.restore(i, w.tabs) > 0) { ++opened }
                else { forget(w); w.discard() }
            }
        }
        if (!opened) {
            const custom = Settings.startup === "custom" ? Urls.asAddress(Settings.startupPage).toString() : ""
            if (launchUrls.length) return openNormal(launchUrls)
            return openNormal(custom ? [custom] : [])
        }
        if (launchUrls.length) launchUrls.forEach(u => lastNormal().openTab(Urls.resolve(u)))
        windows.slice().forEach(present)
    }
    Component.onCompleted: start()
}
