import QtQuick
import QtWebEngine
import Bandyt.Core
import Bandyt.Ui

// Busca para Quickzap con el buscador del usuario, sin mostrar la página. Se crea
// para cada búsqueda y se destruye al terminar: en reposo no hay ningún proceso.
Item {
    id: researcher
    required property var browser
    property var queue: []
    visible: false
    function find(query, done) { queue = queue.concat([{ query: query, done: done }]); next() }
    function next() { if (!hidden.active && queue.length) hidden.active = true }
    function finish(results) {
        const job = queue[0]
        queue = queue.slice(1)
        hidden.active = false
        job.done(results)
        Qt.callLater(next)
    }
    Loader {
        id: hidden
        active: false
        sourceComponent: WebEngineView {
            id: view
            property int tries: 0
            width: 1100; height: 900
            profile: researcher.browser.profile
            audioMuted: true
            settings.autoLoadImages: false
            settings.errorPageEnabled: false
            settings.pluginsEnabled: false
            Component.onCompleted: url = Urls.webSearchUrl(researcher.queue[0].query)
            onNewWindowRequested: {}
            onPermissionRequested: p => p.deny()
            onCertificateError: e => e.rejectCertificate()
            onNavigationRequested: r => { if (Engine.threats.matches(Urls.host(r.url))) r.reject() }
            onLoadingChanged: info => { if (info.status === WebEngineView.LoadSucceededStatus) read.start(); else if (info.status === WebEngineView.LoadFailedStatus && info.errorCode !== -3) end([]) }
            function end(results) { read.stop(); limit.stop(); Qt.callLater(researcher.finish, results) }
            Timer { id: read; interval: 600; repeat: true
                onTriggered: view.runJavaScript(PageScripts.results, WebEngineScript.ApplicationWorld, r => {
                    if (!read.running) return
                    if (r && (r.length >= 3 || view.tries >= 7)) view.end(r)
                    else if (++view.tries > 8) view.end(r || [])
                }) }
            Timer { id: limit; interval: 12000; running: true; onTriggered: view.end([]) }
        }
    }
}
