import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: bar
    required property var browser
    readonly property url url: browser.currentUrl
    readonly property bool internal: browser.onInternal
    readonly property bool editing: input.activeFocus
    readonly property var parts: Urls.parts(url)
    readonly property string scheme: String(url).split(":")[0]
    readonly property bool unsafe: !internal && (scheme === "http" || (browser.web && browser.web.insecureCertificate))
    // Depende del ajuste para reevaluarse cuando cambia el buscador.
    readonly property string engine: (Settings.searchEngine, Settings.customSearch, Urls.engineName())

    radius: 10
    color: editing ? Theme.page : area.containsMouse ? Qt.tint(Theme.field, Theme.hover) : Theme.field
    border.width: editing ? 2 : 1
    border.color: editing ? Theme.accent : Theme.line

    function focusAll() { input.text = internal ? "" : String(url); input.forceActiveFocus(); input.selectAll() }
    function editBookmark() { bookmarkEditor.openFor(Bookmarks.idFor(url)) }
    function openTranslate() { translatePanel.open() }
    function leave() { suggestions.clear(); popup.close(); browser.focusPage() }
    function submit(newTab) {
        const row = popup.opened && list.currentIndex >= 0 ? suggestions.at(list.currentIndex) : null
        const text = input.text
        if (row && row.kind === "tab" && !newTab) { leave(); browser.tabs.activate(row.tabId); return }
        const usesRow = row && list.currentIndex > 0
        const address = usesRow ? row.url : Urls.resolve(text)
        if (String(address) === "") return
        const typed = !usesRow && text.indexOf("://") < 0 && String(Urls.asAddress(text)) !== ""
        leave()
        if (newTab) browser.openTab(address)
        else browser.navigate(address, typed)
    }

    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.IBeamCursor; onClicked: bar.focusAll() }

    IconButton {
        id: site
        x: 3
        width: 28; height: parent.height - 6
        anchors.verticalCenter: parent.verticalCenter
        iconSize: 16
        iconName: bar.editing || bar.internal ? "search" : bar.unsafe ? "unlock" : bar.scheme === "https" ? "lock" : "info"
        iconColor: bar.unsafe && !bar.editing ? Theme.warn : Theme.textDim
        hint: bar.internal ? "" : "Información del sitio"
        focusPolicy: Qt.NoFocus
        onClicked: bar.internal || bar.editing ? bar.focusAll() : siteInfo.open()
    }
    // En reposo se muestra la dirección con el dominio destacado.
    Row {
        id: display
        visible: !bar.editing
        clip: true
        anchors { left: site.right; leftMargin: 3; right: actions.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
        Label { visible: bar.unsafe; text: "No seguro  "; color: Theme.warn; font.weight: Font.Medium }
        Label { text: bar.internal ? "Buscá con " + bar.engine + " o escribí una dirección" : bar.parts.before; color: Theme.textDim }
        Label { visible: !bar.internal; text: bar.parts.host; elide: Text.ElideNone }
        Label { visible: !bar.internal; text: bar.parts.after; color: Theme.textDim; elide: Text.ElideNone }
    }
    T.TextField {
        id: input
        anchors { left: site.right; leftMargin: 3; right: actions.left; rightMargin: 4; top: parent.top; bottom: parent.bottom }
        opacity: activeFocus ? 1 : 0
        focusPolicy: Qt.StrongFocus
        verticalAlignment: TextInput.AlignVCenter
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentText
        selectByMouse: true
        font.family: "Onest"
        font.pixelSize: Theme.fontM
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
        Accessible.role: Accessible.EditableText
        Accessible.name: "Dirección o búsqueda"
        MouseArea { anchors.fill: parent; visible: !input.activeFocus; cursorShape: Qt.IBeamCursor; onClicked: bar.focusAll() }

        // El cursor parpadea unos segundos y queda fijo: cada parpadeo redibuja la ventana
        // y era lo único que gastaba procesador en reposo.
        cursorDelegate: Rectangle {
            id: caret
            width: 1; color: Theme.text
            property bool lit: true
            visible: input.cursorVisible && lit
            Timer { id: blink; property int left: 0; interval: 530; repeat: true; running: input.activeFocus && left > 0; onTriggered: { left--; caret.lit = left % 2 === 0 } }
            Connections {
                target: input
                function onCursorPositionChanged() { caret.lit = true; blink.left = 16; blink.restart() }
                function onActiveFocusChanged() { caret.lit = true; blink.left = 16 }
            }
        }
        property int lastLength: 0
        onActiveFocusChanged: if (activeFocus && text === "" && !bar.internal) { text = String(bar.url); selectAll() }
                              else if (!activeFocus) { text = ""; popup.close(); suggestions.clear() }
        onTextEdited: {
            const typed = text
            const grew = typed.length > lastLength
            lastLength = typed.length
            suggestions.search(typed)
            list.currentIndex = 0
            if (typed.trim() !== "" && !popup.opened) popup.open()
            if (typed.trim() === "") popup.close()
            if (!grew || cursorPosition !== typed.length) return
            const full = suggestions.completion(typed)
            if (full && full.length > typed.length) {
                text = typed + full.slice(typed.length)
                select(text.length, typed.length)
            }
        }
        Keys.onPressed: e => {
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { bar.submit(e.modifiers & Qt.AltModifier); e.accepted = true }
            else if (e.key === Qt.Key_Escape) { popup.opened ? popup.close() : bar.leave(); e.accepted = true }
            else if (e.key === Qt.Key_Down && popup.opened) { list.currentIndex = (list.currentIndex + 1) % list.count; e.accepted = true }
            else if (e.key === Qt.Key_Up && popup.opened) { list.currentIndex = (list.currentIndex + list.count - 1) % list.count; e.accepted = true }
            else if (e.key === Qt.Key_Tab && popup.opened) { list.currentIndex = (list.currentIndex + 1) % list.count; e.accepted = true }
        }
    }
    Row {
        id: actions
        anchors { right: parent.right; rightMargin: 3; verticalCenter: parent.verticalCenter }
        IconButton {
            visible: !bar.internal && bar.browser.web && Math.abs(bar.browser.web.zoomFactor - 1) > 0.01
            width: 28; height: bar.height - 6; iconSize: 16; iconName: "zoom"
            hint: "Volver al 100 %"
            onClicked: bar.browser.zoom(0)
        }
        IconButton {
            id: keyButton
            readonly property var web: bar.browser.web
            visible: !bar.internal && !bar.editing && !!web && web.loginForm && web.logins.length > 0
            width: 28; height: bar.height - 6; iconSize: 17; iconName: "key"; iconColor: Theme.accentInk
            hint: "Completar contraseña"
            onClicked: web.logins.length === 1 ? web.fillLogin(web.logins[0]) : keyMenu.open()
            Panel {
                id: keyMenu
                x: parent.width - width; y: parent.height + 6
                Repeater {
                    model: keyMenu.visible && keyButton.web ? keyButton.web.logins : []
                    MenuEntry { required property var modelData; width: parent ? parent.width : 0; iconName: "key"; text: modelData.username || "(sin usuario)"; onChosen: keyButton.web.fillLogin(modelData) }
                }
                MenuLine {}
                MenuEntry { width: parent.width; reserveIcon: true; text: "Administrar contraseñas"; onChosen: bar.browser.openInternal("bandyt:claves") }
            }
        }
        IconButton {
            readonly property var page: bar.browser.web
            visible: !bar.internal && !bar.editing && !!page && !page.failure && (page.article || page.reading !== null)
            width: 28; height: bar.height - 6; iconSize: 17; iconName: "read"
            checked: !!page && page.reading !== null
            hint: checked ? "Salir del modo lectura (F9)" : "Modo lectura (F9)"
            onClicked: bar.browser.toggleReader()
        }
        IconButton {
            readonly property var web: bar.browser.web
            visible: !bar.internal && !bar.editing && !!web && !web.failure && (!!web.translation || (web.foreign && Settings.translateOffer))
            width: 28; height: bar.height - 6; iconSize: 17; iconName: "translate"
            iconColor: web && web.translation ? Theme.accentInk : Theme.textDim
            hint: web && web.translation ? "Página traducida" : web ? "Traducir del " + Engine.translator.name(web.language).toLowerCase() + " (Ctrl+Mayús+L)" : ""
            onClicked: translatePanel.open()
        }
        IconButton {
            id: star
            readonly property bool saved: { Bookmarks.revision; return !bar.internal && Bookmarks.contains(bar.url) }
            visible: !bar.internal && !bar.editing
            width: 28; height: bar.height - 6; iconSize: 17
            iconName: saved ? "star-fill" : "star"
            iconColor: saved ? Theme.accentInk : Theme.textDim
            hint: saved ? "Editar marcador" : "Guardar en marcadores (Ctrl+D)"
            onClicked: bar.browser.toggleBookmark()
        }
    }
    // Progreso de carga.
    Rectangle {
        readonly property bool on: !!bar.browser.content && bar.browser.content.loading && !!bar.browser.web && !bar.editing
        visible: on
        anchors { bottom: parent.bottom; left: parent.left; leftMargin: 9; bottomMargin: 1 }
        height: 2; radius: 1
        color: Theme.accent
        width: (parent.width - 18) * Math.max(0.06, on ? bar.browser.web.loadProgress / 100 : 0)
    }

    SuggestionModel { id: suggestions; tabs: bar.browser.tabs }
    T.Popup {
        id: popup
        y: bar.height + 5
        width: bar.width
        height: list.contentHeight + 12
        padding: 6
        focus: false
        closePolicy: T.Popup.CloseOnPressOutsideParent
        background: Rectangle { radius: 12; color: Theme.raised; border.color: Theme.line }
        contentItem: ListView {
            id: list
            interactive: false
            model: suggestions
            currentIndex: 0
            delegate: T.AbstractButton {
                id: entry
                required property int index
                required property string kind
                required property string url
                required property string title
                required property string iconSource
                width: list.width
                height: 36
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                Accessible.role: Accessible.ListItem
                Accessible.name: title
                onClicked: { list.currentIndex = index; bar.submit(false) }
                background: Rectangle { radius: 8; color: list.currentIndex === entry.index ? Theme.pressed : entry.hovered ? Theme.hover : "transparent" }
                contentItem: Item {
                    readonly property bool site: entry.kind === "history" || entry.kind === "bookmark" || entry.kind === "tab"
                    Icon { visible: !parent.site; x: 11; anchors.verticalCenter: parent.verticalCenter; size: 17; name: entry.kind === "search" ? "search" : entry.kind === "assistant" ? "zap" : "external"; color: entry.kind === "assistant" ? Theme.accentInk : Theme.textSoft }
                    Favicon { visible: parent.site; x: 12; anchors.verticalCenter: parent.verticalCenter; source: entry.iconSource; label: Urls.prettyHost(entry.url) }
                    Label { id: main; x: 40; height: parent.height; width: Math.min(implicitWidth, parent.width - 40 - 170); text: entry.title }
                    Label {
                        height: parent.height
                        anchors { left: main.right; leftMargin: 10; right: tag.left; rightMargin: 8 }
                        color: Theme.textDim
                        text: entry.kind === "search" ? "Buscar con " + bar.engine : entry.kind === "assistant" ? "Preguntar a Quickzap" : entry.kind === "address" ? "Ir a la página" : entry.url.replace(/^https?:\/\/(www\.)?/, "")
                    }
                    Row {
                        id: tag
                        spacing: 5
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        visible: entry.kind === "tab" || entry.kind === "bookmark"
                        Icon { name: entry.kind === "tab" ? "tab" : "star"; size: 14; color: Theme.accentInk; anchors.verticalCenter: parent.verticalCenter }
                        Label { visible: entry.kind === "tab"; text: "Ir a la pestaña"; color: Theme.accentInk; font.pixelSize: Theme.fontS }
                    }
                }
            }
        }
    }
    SiteInfo { id: siteInfo; browser: bar.browser; y: bar.height + 6 }
    TranslatePanel { id: translatePanel; browser: bar.browser; x: bar.width - width; y: bar.height + 6 }
    BookmarkEditor { id: bookmarkEditor; x: bar.width - width; y: bar.height + 6 }
}
