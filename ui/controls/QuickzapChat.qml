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
        if (!text.trim() || conversation.busy) return
        const web = browser ? browser.web : null
        if (offerPage && usePage && web) {
            const title = browser.content.title
            web.readText(body => conversation.ask(text, title, body))
        } else conversation.ask(text)
        input.text = ""
    }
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
                        iconName: modelData.kind === "fact" ? "check" : modelData.kind === "web" ? "" : "book"
                        text: modelData.kind === "web" ? (index + 1) + "  " + Urls.prettyHost(modelData.url) : modelData.title.length > 34 ? modelData.title.slice(0, 33) + "…" : modelData.title
                        onClicked: /^https?:/.test(modelData.url || "") ? chat.browser.openTab(modelData.url) : chat.browser.openInternal("bandyt:memoria")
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
            visible: !chat.blocked && chat.offerPage && chat.usePage
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6
            Repeater {
                model: ["Resumí esta página", "¿Cuáles son los puntos clave?", "Explicalo en palabras simples"]
                PushButton { required property string modelData; anchors.horizontalCenter: parent.horizontalCenter; text: modelData; onClicked: chat.ask(modelData) }
            }
        }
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
            enabled: !!chat.browser && !!chat.browser.web
            opacity: enabled ? 1 : 0.4
            anchors { left: parent.left; leftMargin: 12; bottom: parent.bottom; bottomMargin: 10 }
            spacing: 9
            Toggle { checked: chat.usePage; text: "Usar esta página"; onToggled: chat.usePage = checked }
            Label { height: 24; text: "Usar esta página"; color: Theme.textSoft; font.pixelSize: Theme.fontS }
        }
    }
}
