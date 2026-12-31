import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Respuesta de Quickzap sobre los resultados de un buscador. Primero la memoria
// corroborada; si no alcanza, el modelo con los resultados que ya están en pantalla.
Item {
    id: card
    required property var browser
    required property var surface
    required property string query
    property bool open: false
    property bool asked: false
    property bool none: false          // los resultados no contestan la búsqueda
    property bool fromMemory: false
    property int tries: 0
    // Sin Ollama o sin modelo no se molesta: eso se resuelve en el panel.
    readonly property bool usable: [Assistant.Off, Assistant.Starting, Assistant.Ready].indexOf(Assistant.state) >= 0
    // "youtube" o "facebook" buscan un sitio, no una respuesta.
    readonly property bool question: query.trim().split(/\s+/).length > 1
    visible: usable && !!surface
    width: open ? Math.min(384, parent.width - 24) : pill.width
    height: open ? Math.min(parent.height - 24, 60 + Math.min(answer.implicitHeight, 380) + sources.height + actions.height + 38) : pill.height

    function ask() {
        if (asked) { open = true; return }
        asked = true
        open = true
        tries = 0
        gather()
    }
    function gather() { // algunos buscadores agregan los resultados después de cargar
        if (!surface) return
        surface.readResults(results => {
            if (results.length < 3 && ++tries < 8) return again.restart()
            conversation.search(card.query, results)
        })
    }
    onQueryChanged: { conversation.clear(); asked = false; none = false; open = false; start.restart() }
    Component.onCompleted: start.start()
    Timer { id: again; interval: 500; onTriggered: card.gather() }
    Timer { id: start; interval: 500; onTriggered: if (Settings.searchAnswers === "auto" && card.question && card.browser.width > 860) card.ask() }

    AssistantChat {
        id: conversation
        onNothingFound: { card.none = true; card.open = false }
    }
    Rectangle { // minimizada
        id: pill
        visible: !card.open
        width: caption.width + 26; height: 34; radius: 17
        color: tap.hovered ? Theme.hover : Theme.raised
        border.color: Theme.line
        Rectangle { anchors.fill: parent; radius: 17; z: -1; color: Theme.raised }
        Row { id: caption; anchors.centerIn: parent; spacing: 7
            Icon { name: "zap"; size: 16; color: Theme.accentInk; anchors.verticalCenter: parent.verticalCenter }
            Label { text: conversation.count === 0 ? "Responder con Quickzap" : "Quickzap"; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter } }
        HoverHandler { id: tap; cursorShape: Qt.PointingHandCursor }
        MouseArea { anchors.fill: parent; Accessible.role: Accessible.Button; Accessible.name: "Responder con Quickzap"; onClicked: card.ask() }
    }
    Rectangle {
        visible: card.open
        anchors.fill: parent
        radius: Theme.radiusL
        color: Theme.raised
        border.color: Theme.line
        MouseArea { anchors.fill: parent; hoverEnabled: true; onWheel: e => e.accepted = true }
        Repeater {
            id: rows
            model: conversation
            Item {
                required property bool mine
                required property string html
                required property bool working
                required property bool failed
                required property var sources
                required property int index
                Binding { when: !mine; target: answer; property: "text"; value: html.replace(/#0000ff/gi, String(Theme.accentInk)) }
                Binding { when: !mine; target: card; property: "fromMemory"; value: sources.length > 0 && sources[0].kind === "fact" }
                Binding { when: !mine; target: sourceList; property: "model"; value: sources.slice(0, 5) }
                Binding { when: !mine; target: actions; property: "finished"; value: !working && !failed }
                Binding { when: !mine; target: answer; property: "failed"; value: failed }
            }
        }
        Item { id: head; x: 16; width: parent.width - 24; height: 46
            Icon { name: "zap"; size: 18; color: Theme.accentInk; anchors.verticalCenter: parent.verticalCenter }
            Label { x: 26; height: parent.height; text: "Quickzap"; font.weight: Font.DemiBold }
            Rectangle { visible: card.fromMemory; x: 104; anchors.verticalCenter: parent.verticalCenter; width: checkedText.implicitWidth + 32; height: 22; radius: 11; color: Theme.hover
                Icon { x: 8; name: "check"; size: 13; color: Theme.good; anchors.verticalCenter: parent.verticalCenter }
                Label { id: checkedText; x: 24; height: 22; text: "De tu memoria"; font.pixelSize: Theme.fontS; color: Theme.good } }
            IconButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "minimize"; iconSize: 16; hint: "Minimizar"; onClicked: { conversation.stop(); card.open = false } }
        }
        Flickable {
            id: scroll
            anchors { top: head.bottom; left: parent.left; right: parent.right; bottom: sources.top; leftMargin: 16; rightMargin: 12; bottomMargin: 10 }
            contentHeight: answer.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: Scroller {}
            TextEdit {
                id: answer
                property bool failed: false
                width: scroll.width - 8
                readOnly: true; selectByMouse: true
                textFormat: TextEdit.RichText; wrapMode: TextEdit.Wrap
                color: failed ? Theme.danger : Theme.text
                selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                visible: !card.none
                font.family: "Onest"; font.pixelSize: Theme.fontM + 1
                onLinkActivated: link => { if (/^https?:/.test(link)) card.browser.openTab(link) }
                HoverHandler { cursorShape: answer.hoveredLink ? Qt.PointingHandCursor : Qt.IBeamCursor }
            }
            Label { visible: answer.length === 0 || card.none; width: scroll.width - 8; wrapMode: Text.Wrap; maximumLineCount: 3; lineHeight: 1.25; color: Theme.textSoft; text: card.none ? "Los resultados no alcanzan para responder esto." : Assistant.state !== Assistant.Ready ? "Encendiendo Quickzap…" : "Leyendo los resultados…" }
        }
        Flow {
            id: sources
            anchors { left: parent.left; right: parent.right; bottom: actions.top; leftMargin: 16; rightMargin: 16; bottomMargin: visible ? 10 : 0 }
            spacing: 6
            visible: answer.length > 0 && !card.none
            height: visible ? implicitHeight : 0
            Repeater {
                id: sourceList
                PushButton {
                    required property var modelData
                    required property int index
                    readonly property string address: modelData.url || ""
                    implicitHeight: 26
                    iconName: modelData.kind === "fact" ? "check" : ""
                    text: modelData.kind === "fact" ? (address ? Urls.prettyHost(address) : "Ver en la memoria") : (index + 1) + "  " + (/^https?:/.test(address) ? Urls.prettyHost(address) : modelData.title.slice(0, 24))
                    onClicked: /^https?:/.test(address) ? card.browser.openTab(address) : card.browser.openInternal("bandyt:memoria")
                }
            }
        }
        Item {
            id: actions
            property bool finished: false
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 16; rightMargin: 16; bottomMargin: 14 }
            height: finished && answer.length > 0 && !card.none ? 50 : 0
            visible: height > 0
            Row { spacing: 6
                PushButton { implicitHeight: 28; iconName: "zap"; text: "Seguir en el panel"; onClicked: card.browser.askInPanel(card.query) }
            }
            Label { y: 34; width: parent.width; height: 16; text: "En desarrollo: puede cometer varios errores."; color: Theme.textSoft; font.pixelSize: Theme.fontS }
        }
    }
}
