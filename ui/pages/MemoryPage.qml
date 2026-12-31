import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Lo que Quickzap aprendió: correcciones con sus pruebas y textos guardados.
PageShell {
    id: page
    title: "Memoria de Quickzap"
    property var facts: []
    property var documents: []
    property var options: ({})
    property int checking: -1          // corrección que se está corroborando
    readonly property bool ready: Assistant.state !== Assistant.Off && Assistant.state !== Assistant.Starting && Assistant.state !== Assistant.Failed
    actions: [
        PushButton { text: "Compartir"; enabled: page.facts.some(f => f.status === "verified"); onClicked: exporter.open() },
        PushButton { text: "Agregar archivo"; iconName: "plus"; primary: true; enabled: page.ready; onClicked: adder.open() }
    ]
    function reload() {
        if (!ready) return
        Assistant.call("GET", "/api/memory", {}, (data, error) => { if (!error) { page.facts = data.facts; page.documents = data.documents } })
        Assistant.call("GET", "/api/settings", {}, (data, error) => { if (!error) page.options = data })
    }
    function act(method, path) { Assistant.call(method, path, {}, (data, error) => { page.checking = -1; if (error || data.warning) page.browser.toast(error || data.warning); page.reload() }) }
    onReadyChanged: reload()
    Component.onCompleted: { Assistant.start(); reload() }
    Connections { target: Assistant; function onDownloadFailed(message) { page.browser.toast(message) } }

    component Heading: Label { width: parent.width; height: 44; verticalAlignment: Text.AlignBottom; bottomPadding: 6; font.weight: Font.DemiBold; font.pixelSize: Theme.fontM + 1 }
    component Note: Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; lineHeight: 1.3; color: Theme.textSoft; font.pixelSize: Theme.fontS }

    Flickable {
        anchors { fill: parent; bottomMargin: 10 }
        contentHeight: body.implicitHeight + 50
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        Column {
            id: body
            width: page.column
            anchors.horizontalCenter: parent.horizontalCenter
            Note { visible: !page.ready; text: Assistant.state === Assistant.Failed ? Assistant.detail : "Encendiendo Quickzap…" }

            // ---- modelo ----
            Item {
                visible: page.ready
                width: parent.width; height: 58
                readonly property bool best: Assistant.model === Assistant.recommended && Assistant.state === Assistant.Ready
                Column { anchors.verticalCenter: parent.verticalCenter; spacing: 3; width: parent.width - 210
                    Label { width: parent.width; text: Assistant.state === Assistant.NoModel ? "Sin modelo descargado" : "Modelo: " + Assistant.model }
                    Note { text: Assistant.download >= 0 ? "Descargando " + Assistant.recommended + ": " + Assistant.download + " %"
                               : Assistant.state === Assistant.NoOllama ? "Falta instalar Ollama" : Assistant.state === Assistant.OllamaStopped ? "Ollama está apagado"
                               : parent.parent.best ? "Es el que mejor se adapta a este equipo" : "Para este equipo conviene " + Assistant.recommended } }
                PushButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    visible: Assistant.download >= 0 || !parent.best
                    text: Assistant.download >= 0 ? "Cancelar" : Assistant.state === Assistant.OllamaStopped ? "Encender Ollama" : Assistant.state === Assistant.NoOllama ? "Abrir asistente" : "Usar " + Assistant.recommended
                    onClicked: Assistant.download >= 0 ? Assistant.cancelDownload() : Assistant.state === Assistant.OllamaStopped ? Assistant.startOllama()
                             : Assistant.state === Assistant.NoOllama ? page.browser.openInternal("bandyt:quickzap") : Assistant.useModel(Assistant.recommended) }
            }
            Repeater {
                model: page.ready ? [["use_memory", "Usar la memoria al responder", ""], ["check_online", "Buscar en fuentes confiables", "Usa tu buscador para responder preguntas y comprobar correcciones: envía esas palabras a internet"]] : []
                Item { required property var modelData; width: body.width; height: 50
                    Column { anchors.verticalCenter: parent.verticalCenter; spacing: 2; width: parent.width - 70
                        Label { text: modelData[1] } Note { visible: text !== ""; text: modelData[2] } }
                    Toggle { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: modelData[1]; checked: page.options[modelData[0]] === true
                        onToggled: { const o = {}; o[modelData[0]] = checked; Assistant.call("POST", "/api/settings", o, (data, error) => page.reload()) } } }
            }

            Item { visible: page.ready && page.options.check_online === true; width: parent.width; height: visible ? 64 : 0
                Column { anchors.verticalCenter: parent.verticalCenter; spacing: 3; width: parent.width - 330
                    Label { text: "Otros sitios confiables" }
                    Note { text: "Además de organismos públicos, universidades, enciclopedias, agencias de noticias y documentación oficial" } }
                Field { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 310; placeholderText: "ejemplo.org, otro.com.ar"
                    text: (page.options.trusted_sites || []).join(", ")
                    onEditingFinished: { const list = text.toLowerCase().split(/[\s,]+/).filter(s => s).map(s => s.replace(/^https?:\/\/(www\.)?/, "").replace(/\/.*$/, ""))
                        if (list.join(", ") !== (page.options.trusted_sites || []).join(", ")) Assistant.call("POST", "/api/settings", { trusted_sites: list }, (data, error) => { page.browser.toast(error ? "Escribí solo los dominios, por ejemplo ejemplo.org" : "Lista guardada"); page.reload() }) } } }

            // ---- correcciones ----
            Heading { visible: page.ready; text: "Correcciones" }
            Note { visible: page.ready && page.facts.length === 0; text: "Si una respuesta está mal, decíselo en el chat, por ejemplo: “no, mide 2345 metros”. Quickzap busca pruebas y solo usa lo que queda verificado." }
            Repeater {
                model: page.facts
                Rectangle {
                    id: fact
                    required property var modelData
                    readonly property var look: ({ verified: ["Verificada", Theme.good], pending: ["Pendiente", Theme.warn], disputed: ["En duda", Theme.danger], rejected: ["Descartada", Theme.textDim] })[modelData.status]
                    readonly property var proof: modelData.evidence.filter(e => e.verdict !== "unrelated")
                    width: body.width; height: inside.implicitHeight + 24
                    color: "transparent"
                    Rectangle { width: parent.width; height: 1; color: Theme.line }
                    Column {
                        id: inside
                        y: 12; width: parent.width; spacing: 6
                        Item { width: parent.width; height: 20
                            Label { width: parent.width - 100; height: 20; text: fact.modelData.question; color: Theme.textSoft }
                            Label { anchors.right: parent.right; height: 20; text: fact.look[0]; color: fact.look[1]; font.weight: Font.Medium; font.pixelSize: Theme.fontS } }
                        Label { width: parent.width; text: fact.modelData.answer; wrapMode: Text.Wrap; maximumLineCount: 8; lineHeight: 1.25; font.pixelSize: Theme.fontM + 1 }
                        Repeater {
                            model: fact.proof
                            Note {
                                required property var modelData
                                text: (modelData.verdict === "supports" ? "Lo confirma " : "Lo contradice ") + modelData.site + ": “" + modelData.quote + "”"
                                HoverHandler { cursorShape: modelData.url ? Qt.PointingHandCursor : Qt.ArrowCursor }
                                TapHandler { enabled: !!modelData.url; onTapped: page.browser.openTab(modelData.url) }
                            }
                        }
                        Flow { // otras formas de preguntar lo mismo
                            visible: fact.modelData.status === "verified"
                            width: parent.width; spacing: 6
                            Label { height: 26; color: Theme.textSoft; font.pixelSize: Theme.fontS; text: "También responde a:" }
                            Repeater { model: fact.modelData.phrases
                                PushButton { required property var modelData; implicitHeight: 26; width: Math.min(implicitWidth, inside.width); clip: true; iconName: "close"; text: modelData.text
                                    Accessible.name: "Quitar “" + modelData.text + "”"; onClicked: page.act("DELETE", "/api/memory/phrases/" + modelData.id) } }
                            PushButton { implicitHeight: 26; iconName: "plus"; text: "Agregar pregunta"; onClicked: another.openFor(fact.modelData) }
                        }
                        Note { visible: fact.modelData.confirmed; text: "La confirmaste vos." }
                        Note { visible: fact.modelData.origin === "research"; text: "La investigó Quickzap por su cuenta." }
                        Row { spacing: 6
                            PushButton { implicitHeight: 28; visible: fact.modelData.status !== "verified"; text: "Confirmar"; iconName: "check"; onClicked: page.act("POST", "/api/memory/facts/" + fact.modelData.id + "/confirm") }
                            PushButton { implicitHeight: 28; visible: fact.modelData.status === "pending" || fact.modelData.status === "disputed"; enabled: page.checking < 0 && Assistant.state === Assistant.Ready
                                text: page.checking === fact.modelData.id ? "Buscando pruebas…" : "Corroborar de nuevo"; onClicked: { page.checking = fact.modelData.id; page.act("POST", "/api/memory/facts/" + fact.modelData.id + "/check") } }
                            PushButton { implicitHeight: 28; visible: fact.modelData.status !== "rejected"; text: "Descartar"; onClicked: page.act("POST", "/api/memory/facts/" + fact.modelData.id + "/reject") }
                            PushButton { implicitHeight: 28; text: "Olvidar"; iconName: "trash"; onClicked: page.act("DELETE", "/api/memory/facts/" + fact.modelData.id) }
                        }
                    }
                }
            }

            // ---- textos ----
            Heading { visible: page.ready; text: "Textos guardados" }
            Note { visible: page.ready && page.documents.length === 0; text: "Sumá apuntes (.txt o .md) o guardá páginas desde el panel de Quickzap. Los consulta cuando tienen que ver con tu pregunta." }
            Repeater {
                model: page.documents
                Item {
                    id: doc
                    required property var modelData
                    width: body.width; height: 44
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: /^https?:/.test(doc.modelData.source || "") ? "bookmark" : "file"; size: 16; color: Theme.textSoft }
                    Label { x: 28; width: parent.width - 80; height: parent.height; text: doc.modelData.title }
                    IconButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 30; iconSize: 16; iconName: "trash"; hint: "Olvidar"; onClicked: page.act("DELETE", "/api/memory/documents/" + doc.modelData.id) }
                }
            }
        }
    }
    Card {
        id: another
        property var fact: null
        function openFor(f) { fact = f; way.text = ""; open(); way.forceActiveFocus() }
        title: "Otra forma de preguntarlo"
        message: fact ? "Va a responder lo mismo que a “" + fact.question + "”." : ""
        acceptText: "Agregar"
        acceptEnabled: way.text.trim() !== ""
        onAccepted: Assistant.call("POST", "/api/memory/facts/" + fact.id + "/phrases", { text: way.text }, (data, error) => { if (error) page.browser.toast(error); page.reload() })
        Field { id: way; width: parent.width; maximumLength: 300; placeholderText: "Por ejemplo: ¿quién te hizo?"; onAccepted: another.accept() }
    }
    FileDialog { id: adder; title: "Agregar a la memoria"; nameFilters: ["Textos y memorias compartidas (*.txt *.md *.json)"]
        onAccepted: Assistant.addFile(selectedFile, (data, error) => { page.browser.toast(error || (data.added !== undefined ? "Se sumaron " + data.added + " correcciones. Quedan pendientes hasta corroborarlas." : "Texto guardado")); page.reload() }) }
    FileDialog { id: exporter; title: "Compartir lo verificado"; fileMode: FileDialog.SaveFile; defaultSuffix: "json"; nameFilters: ["Memoria de Quickzap (*.json)"]
        onAccepted: { const file = selectedFile; Assistant.call("GET", "/api/memory/export", {}, (data, error) => page.browser.toast(error || (Assistant.save(file, data) ? "Archivo listo para compartir" : "No se pudo guardar"))) } }
}
