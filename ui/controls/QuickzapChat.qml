import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Conversación con Quickzap: la usan el panel lateral y la página completa.
Item {
    id: chat
    property var browser: null
    property bool offerPage: false      // permite preguntar sobre la página abierta
    property bool usePage: false
    readonly property int state_: Assistant.state
    readonly property bool blocked: state_ === Assistant.NoOllama || state_ === Assistant.OllamaStopped || state_ === Assistant.NoModel || state_ === Assistant.Failed
    property alias messages: conversation

    function ask(text) {
        if (!text.trim() || conversation.busy || gathering) return
        if (offerPage && !chosen.length && asksForTabs(text)) picked = near(natural())
        if (offerPage && chosen.length) {
            const ids = chosen
            gathering = true
            return browser.readTabs(ids, pages => {
                gathering = false
                if (!pages.length) return browser.toast("No se pudo leer el texto de esas pestañas")
                if (pages.length < ids.length) browser.toast(pages.length + " de " + ids.length + " pestañas tenían texto para leer")
                conversation.askPages(text, pages)
                input.text = ""
            })
        }
        const web = browser ? browser.web : null
        if (offerPage && usePage && web) {
            const title = browser.content.title
            web.readText(body => conversation.ask(text, title, body))
        } else conversation.ask(text)
        input.text = ""
    }
    // ---- Varias pestañas a la vez ----
    readonly property int most: 8
    property var picked: []       // ids elegidos; siguen elegidos para repreguntar
    property bool gathering: false
    readonly property var chosen: { if (!browser) return []; browser.tabs.count; const open = browser.webTabs(); return picked.filter(id => open.indexOf(id) >= 0) }
    function asksForTabs(text) {
        if (browser.webTabs().length < 2) return false
        return /\b(pesta[nñ]as|lo que tengo abierto|todo lo (que est[aá] )?abierto|open tabs)\b/i.test(text)
            || /\bcompar\S*\s+(est[oa]s|los|las|entre|todos|todas)\b/i.test(text)
            || /\b(est[oa]s|cu[aá]l de (los|las)) (dos|tres|cuatro|cinco|seis|\d)\b/i.test(text)
    }
    // Si la actual está en un grupo, «estas» son las del grupo.
    function natural() {
        const t = browser.tabs, group = t.get(t.currentId, "groupId"), all = browser.webTabs()
        const same = group ? all.filter(id => t.get(id, "groupId") === group) : []
        return same.length > 1 ? same : all
    }
    // Si hay demasiadas, las vecinas de la actual.
    function near(ids) {
        if (ids.length <= most) return ids
        const at = Math.max(0, ids.indexOf(browser.tabs.currentId))
        const from = Math.max(0, Math.min(ids.length - most, at - Math.floor(most / 2)))
        return ids.slice(from, from + most)
    }
    function askAbout(ids, text) { picked = near(ids); if (text) ask(text); else focusInput() }
    function focusInput() { input.forceActiveFocus() }
    function openWeb() { Assistant.webOpen = true; browser.openTab(Assistant.address) }

    readonly property bool canLearn: !!browser && !browser.isPrivate
    function savePage() {
        const web = browser.web, content = browser.content
        web.readText(body => Assistant.call("POST", "/api/memory/documents", { title: content.title, source: String(content.url), text: body },
            (data, error) => browser.toast(error || "Página guardada en la memoria de Quickzap", error ? "" : "Ver", () => browser.openInternal("bandyt:memoria"))))
    }

    AssistantChat {
        id: conversation
        ephemeral: chat.browser ? chat.browser.isPrivate : false
        onSearchNeeded: query => researcher.find(query, results => conversation.provide(results))
        onProofNeeded: (fact, query) => researcher.find(query, results => conversation.corroborate(fact, results))
    }
    Loader { id: researcherHost; active: !!chat.browser; sourceComponent: Researcher { browser: chat.browser } }
    readonly property var researcher: researcherHost.item
    Component.onCompleted: Assistant.start()
    Connections { target: Assistant; enabled: chat.visible; function onDownloadFailed(message) { chat.browser.toast(message) } }

    ListView {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: composer.top; bottomMargin: notice.height + 16 }
        clip: true
        spacing: 14
        boundsBehavior: Flickable.StopAtBounds
        visible: count > 0
        opacity: chat.blocked ? 0.1 : 1 // delante se ve qué falta para poder responder
        model: conversation
        property bool follow: true
        onMovementStarted: follow = false
        onMovementEnded: follow = atYEnd
        onContentHeightChanged: if (follow) positionViewAtEnd()
        onCountChanged: { follow = true; positionViewAtEnd() }
        T.ScrollBar.vertical: Scroller {}
        delegate: Item {
            id: row
            required property bool mine
            required property string body
            required property string html
            required property bool failed
            required property bool working
            required property var sources
            required property var lesson
            required property string stage
            required property int index
            width: list.width - 12
            height: bubble.height + (tools.visible ? tools.height + 6 : 0) + (learned.visible ? learned.height + 8 : 0)
            Rectangle {
                id: bubble
                anchors.right: row.mine ? parent.right : undefined
                width: row.mine ? Math.min(own.implicitWidth + 24, parent.width * 0.86) : parent.width
                height: row.mine ? own.implicitHeight + 18 : Math.max(24, answer.implicitHeight + (thinking.visible ? 24 : 0))
                radius: 12
                color: row.mine ? Theme.raised : "transparent"
                Label { id: own; visible: row.mine; x: 12; y: 9; width: parent.width - 24; text: row.mine ? row.body : ""; wrapMode: Text.Wrap; elide: Text.ElideNone; lineHeight: 1.2 }
                TextEdit {
                    id: answer
                    visible: !row.mine
                    width: parent.width
                    readOnly: true
                    selectByMouse: true
                    textFormat: TextEdit.RichText
                    wrapMode: TextEdit.Wrap
                    text: row.mine ? "" : row.html.replace(/#0000ff/gi, String(Theme.accentInk))
                    color: row.failed ? Theme.danger : Theme.text
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.accentText
                    font.family: "Onest"; font.pixelSize: Theme.fontM + 1
                    onLinkActivated: link => { if (/^https?:/.test(link)) chat.browser.openTab(link) }
                    HoverHandler { cursorShape: answer.hoveredLink ? Qt.PointingHandCursor : Qt.IBeamCursor }
                }
                Label { id: thinking; visible: !row.mine && row.working && row.body === ""; height: 24; text: row.stage ? row.stage : Assistant.state === Assistant.Starting ? "Encendiendo Quickzap…" : "Pensando…"; color: Theme.textSoft }
            }
            Column { // lo que aprendió de este mensaje
                id: learned
                visible: row.lesson.status !== undefined
                anchors { top: tools.visible ? tools.bottom : bubble.bottom; topMargin: 8 }
                width: parent.width
                spacing: 6
                Row { width: parent.width; spacing: 7
                    Icon { y: 1; size: 15; name: ({ verified: "check", disputed: "warning", error: "warning" })[row.lesson.status] || "book"
                        color: ({ verified: Theme.good, disputed: Theme.warn, error: Theme.warn })[row.lesson.status] || Theme.textSoft }
                    Label { width: parent.width - 24; text: row.lesson.text || ""; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.2; font.pixelSize: Theme.fontS; color: Theme.textSoft }
                }
                Row { spacing: 6; visible: row.lesson.status === "pending" || row.lesson.status === "disputed"
                    PushButton { implicitHeight: 26; iconName: "check"; text: "Estoy seguro, usalo"; onClicked: conversation.confirm(row.lesson.id) }
                    PushButton { implicitHeight: 26; text: "Ver"; onClicked: chat.browser.openInternal("bandyt:memoria") }
                }
            }
            Flow { // de dónde salió
                id: tools
                visible: !row.mine && !row.working && !row.failed && row.sources.length > 0
                anchors { top: bubble.bottom; topMargin: 6 }
                width: parent.width
                spacing: 6
                Repeater {
                    model: row.sources
                    PushButton {
                        required property var modelData
                        required property int index
                        implicitHeight: 26
                        width: Math.min(implicitWidth, tools.width)
                        clip: true
                        iconName: modelData.kind === "fact" ? "check" : modelData.kind === "web" || modelData.kind === "tab" ? "" : "book"
                        text: modelData.kind === "web" ? (index + 1) + "  " + Urls.prettyHost(modelData.url) : (modelData.kind === "tab" ? (index + 1) + "  " : "") + modelData.title.length > 34 ? modelData.title.slice(0, 33) + "…" : modelData.title
                        onClicked: /^https?:/.test(modelData.url || "") ? chat.browser.showUrl(modelData.url) : chat.browser.openInternal("bandyt:memoria")
                    }
                }
            }
        }
    }
    // Sin conversación, o falta algo para poder responder.
    Column {
        visible: list.count === 0 || chat.blocked
        anchors { left: parent.left; right: parent.right; verticalCenter: list.verticalCenter }
        spacing: 12
        Icon { name: "zap"; size: 34; color: Theme.accentInk; anchors.horizontalCenter: parent.horizontalCenter }
        Label { width: parent.width; horizontalAlignment: Text.AlignHCenter; font.pixelSize: 17; font.weight: Font.DemiBold; text: "Quickzap" }
        Label {
            width: Math.min(parent.width - 20, 400); anchors.horizontalCenter: parent.horizontalCenter
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; maximumLineCount: 6; lineHeight: 1.3; color: Theme.textSoft
            text: chat.state_ === Assistant.NoOllama ? "Para responder necesita Ollama, que ejecuta el modelo en tu equipo. Su asistente te guía para instalarlo."
                : chat.state_ === Assistant.OllamaStopped ? "Ollama está instalado, pero apagado."
                : chat.state_ === Assistant.NoModel ? (Assistant.download >= 0 ? "Descargando " + Assistant.recommended + ": " + Assistant.download + " %. Podés seguir navegando."
                    : "Falta descargar un modelo. Para este equipo conviene " + Assistant.recommended + ".")
                : chat.state_ === Assistant.Failed ? Assistant.detail
                : "Responde en tu equipo. Si se equivoca, decíselo en el chat con la respuesta correcta: lo comprueba y aprende."
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8
            visible: chat.blocked
            PushButton { visible: chat.state_ === Assistant.OllamaStopped; primary: true; text: "Encender Ollama"; onClicked: Assistant.startOllama() }
            PushButton { visible: chat.state_ === Assistant.NoModel && Assistant.download < 0; primary: true; text: "Descargar"; onClicked: Assistant.useModel(Assistant.recommended) }
            PushButton { visible: Assistant.download >= 0; text: "Cancelar"; onClicked: Assistant.cancelDownload() }
            PushButton { visible: (chat.state_ === Assistant.NoOllama || chat.state_ === Assistant.NoModel) && Assistant.download < 0; primary: chat.state_ === Assistant.NoOllama; text: chat.state_ === Assistant.NoModel ? "Elegir otro" : "Abrir asistente"; onClicked: chat.openWeb() }
            PushButton { visible: Assistant.download < 0; text: "Reintentar"; onClicked: Assistant.state === Assistant.Failed ? Assistant.start() : Assistant.refresh() }
        }
        Column {
            visible: !chat.blocked && chat.offerPage && (chat.usePage || chat.chosen.length > 0)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6
            Repeater {
                model: chat.chosen.length > 1 ? ["Compará estas pestañas", "Resumí cada una", "¿Cuál me conviene y por qué?"]
                    : ["Resumí esta página", "¿Cuáles son los puntos clave?", "Explicalo en palabras simples"].concat(chat.browser && chat.browser.tabs.count > 1 && chat.browser.webTabs().length > 1 ? ["Resumí lo que tengo abierto"] : [])
                PushButton { required property string modelData; anchors.horizontalCenter: parent.horizontalCenter; text: modelData; onClicked: chat.ask(modelData) }
            }
        }
    }
    Panel {
        id: picker
        property var rows: []
        parent: composer
        panelWidth: Math.min(330, chat.width)
        y: -height - 6
        function openHere() {
            const t = chat.browser.tabs
            rows = chat.browser.webTabs().map(id => ({ id: id, title: t.get(id, "title"), icon: t.get(id, "icon"), host: Urls.prettyHost(t.get(id, "url")) }))
            open()
        }
        function flip(id) { const now = chat.chosen; now.indexOf(id) >= 0 ? chat.picked = now.filter(x => x !== id) : now.length < chat.most ? chat.picked = now.concat([id]) : chat.browser.toast("Hasta " + chat.most + " pestañas por pregunta") }
        Label { leftPadding: 10; height: 30; text: "Pestañas para Quickzap"; color: Theme.textSoft; font.pixelSize: Theme.fontS }
        Repeater {
            model: picker.rows
            Item {
                id: option
                required property var modelData
                readonly property bool on: chat.chosen.indexOf(modelData.id) >= 0
                width: parent ? parent.width : 0; height: 34
                Accessible.role: Accessible.CheckBox
                Accessible.name: modelData.title
                Accessible.checked: on
                Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: over.hovered ? Theme.hover : "transparent" }
                HoverHandler { id: over; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: picker.flip(option.modelData.id) }
                Rectangle { x: 10; width: 16; height: 16; radius: 5; anchors.verticalCenter: parent.verticalCenter; color: option.on ? Theme.accent : "transparent"; border { width: option.on ? 0 : 1; color: Theme.textDim }
                    Icon { visible: option.on; name: "check"; size: 12; anchors.centerIn: parent; color: Theme.accentText } }
                Favicon { x: 36; anchors.verticalCenter: parent.verticalCenter; source: option.modelData.icon; label: option.modelData.host }
                Label { x: 62; width: parent.width - 70; height: parent.height; text: option.modelData.title || option.modelData.host }
            }
        }
        Label { visible: picker.rows.length === 0; leftPadding: 10; height: 34; text: "No hay páginas abiertas"; color: Theme.textDim }
    }
    Row { // siempre a la vista, también con la conversación empezada
        id: notice
        anchors { left: parent.left; right: parent.right; bottom: composer.top; leftMargin: 4; rightMargin: 4; bottomMargin: 8 }
        spacing: 8
        Icon { name: "warning"; size: 15; color: Theme.warn; y: 1 }
        Label { width: parent.width - 23; wrapMode: Text.Wrap; maximumLineCount: 3; lineHeight: 1.2; font.pixelSize: Theme.fontS; color: Theme.textSoft
            text: "Quickzap está en desarrollo y puede cometer varios errores. Verificá lo importante." }
    }
    Rectangle {
        id: composer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Math.min(170, input.implicitHeight + 24) + (chat.offerPage ? 34 : 0)
        radius: 14
        color: Theme.field
        border.width: input.activeFocus ? 2 : 1
        border.color: input.activeFocus ? Theme.accent : Theme.line
        Flickable {
            id: scroll
            anchors { left: parent.left; leftMargin: 14; right: send.left; rightMargin: 8; top: parent.top; topMargin: 12; bottom: parent.bottom; bottomMargin: chat.offerPage ? 44 : 12 }
            contentHeight: input.implicitHeight
            clip: true
            T.TextArea.flickable: T.TextArea {
                id: input
                color: Theme.text
                font.family: "Onest"; font.pixelSize: Theme.fontM + 1
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                selectionColor: Theme.accent
                selectedTextColor: Theme.accentText
                Accessible.role: Accessible.EditableText
                Accessible.name: "Mensaje para Quickzap"
                Keys.onReturnPressed: e => { if (e.modifiers & Qt.ShiftModifier) e.accepted = false; else chat.ask(text) }
                Label { visible: input.text === "" && input.preeditText === ""; text: "Preguntale a Quickzap"; color: Theme.textDim; font.pixelSize: input.font.pixelSize }
            }
        }
        IconButton {
            id: send
            anchors { right: parent.right; bottom: parent.bottom; margins: 7 }
            width: 32; height: 32; corner: 10
            iconName: conversation.busy ? "close" : "send"
            iconColor: conversation.busy || input.text.trim() ? Theme.accentInk : Theme.textDim
            enabled: conversation.busy || input.text.trim() !== ""
            hint: conversation.busy ? "Detener" : "Enviar (Enter)"
            onClicked: conversation.busy ? conversation.stop() : chat.ask(input.text)
        }
        Row {
            visible: chat.offerPage
            enabled: !!chat.browser && (!!chat.browser.web || chat.chosen.length > 0 || (chat.browser.tabs.count > 1 && chat.browser.webTabs().length > 0))
            opacity: enabled ? 1 : 0.4
            anchors { left: parent.left; leftMargin: 12; bottom: parent.bottom; bottomMargin: 10 }
            spacing: 9
            Toggle { checked: chat.chosen.length > 0 || chat.usePage; text: "Usar esta página"
                onToggled: { if (chat.chosen.length) { chat.picked = []; chat.usePage = true } else chat.usePage = checked; checked = Qt.binding(() => chat.chosen.length > 0 || chat.usePage) } }
            Label { height: 24; text: chat.gathering ? "Leyendo las pestañas…" : chat.chosen.length ? "Usar " + chat.chosen.length + (chat.chosen.length === 1 ? " pestaña" : " pestañas") : "Usar esta página"; color: chat.chosen.length ? Theme.accentInk : Theme.textSoft; font.pixelSize: Theme.fontS }
            IconButton { id: choose; width: 26; height: 24; iconSize: 16; iconName: "layers"; hint: "Elegir varias pestañas"; onClicked: picker.openHere() }
        }
    }
}
