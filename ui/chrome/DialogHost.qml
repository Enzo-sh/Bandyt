import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Diálogos que pide una página o una descarga. Se atienden de a uno.
Item {
    id: host
    required property var browser
    property var queue: []
    property var active: null

    function push(job) { queue = queue.concat([job]); next() }
    function next() {
        if (active || !queue.length) return
        active = queue[0]
        queue = queue.slice(1)
        active.show()
    }
    function done() { active = null; Qt.callLater(next) }

    // ---- alert, confirm, prompt y "¿salir de la página?" ----
    function script(kind, request, site) {
        const surface = browser.web
        push({ show: () => {
            js.kind = kind; js.request = request; js.surface = surface
            js.title = kind === "unload" ? "¿Salir de esta página?" : site + " dice"
            js.message = kind === "unload" ? "Hay cambios sin guardar que se van a perder." : request.message
            answer.text = request.defaultText
            js.open()
            if (kind === "prompt") { answer.forceActiveFocus(); answer.selectAll() }
        } })
    }
    Card {
        id: js
        property string kind
        property var request
        property var surface
        showReject: kind !== "alert"
        acceptText: kind === "unload" ? "Salir" : "Aceptar"
        rejectText: kind === "unload" ? "Quedarme" : "Cancelar"
        onAccepted: { kind === "prompt" ? request.dialogAccept(answer.text) : request.dialogAccept(); host.done() }
        onRejected: { kind === "alert" ? request.dialogAccept() : request.dialogReject(); if (kind === "unload" && surface) surface.closeRefused(); host.done() }
        Field { id: answer; visible: js.kind === "prompt"; width: parent.width; onAccepted: js.accept() }
    }

    // ---- clave maestra, cuando el sistema no tiene llavero ----
    function master(then) {
        push({ show: () => { vault.creating = Vault.master === "create"; vault.then = then; vault.problem = ""; first.text = ""; second.text = ""; vault.open(); first.forceActiveFocus() } })
    }
    Card {
        id: vault
        property bool creating: false
        property string problem
        property var then: null
        title: creating ? "Creá una clave maestra" : "Clave maestra"
        message: creating ? "Tu sistema no tiene un llavero. Con esta clave Bandyt cifra tus contraseñas. Si la olvidás, no se pueden recuperar." : "Escribila para usar tus contraseñas. Se pide una vez por sesión."
        acceptText: creating ? "Crear" : "Abrir"
        acceptEnabled: first.text !== "" && (!creating || (first.text.length >= 8 && first.text === second.text))
        onAccepted: {
            const run = then, ok = Vault.useMaster(first.text)
            first.text = ""; second.text = ""
            if (ok) { host.done(); if (run) run() }
            else { problem = Vault.error; Qt.callLater(() => { vault.open(); first.forceActiveFocus() }) }
        }
        onRejected: host.done()
        Field { id: first; width: parent.width; placeholderText: vault.creating ? "Al menos 8 caracteres" : "Clave maestra"; echoMode: TextInput.Password; onAccepted: vault.creating ? second.forceActiveFocus() : vault.accept() }
        Field { id: second; visible: vault.creating; width: parent.width; placeholderText: "Repetila"; echoMode: TextInput.Password; invalid: text !== "" && text !== first.text; onAccepted: vault.accept() }
        Label { visible: text !== ""; text: vault.problem; color: Theme.danger; font.pixelSize: Theme.fontS }
    }

    // ---- imprimir ----
    function printOn(printers) {
        const surface = browser.web
        push({ show: () => { paper.surface = surface; paper.printers = printers; paper.printer = printers[0].value; pages.text = ""; paper.open() } })
    }
    Card {
        id: paper
        property var surface
        property var printers: []
        property string printer
        property int copies: 1
        title: "Imprimir"
        acceptText: "Imprimir"
        acceptEnabled: System.validPages(pages.text)
        onAccepted: { if (surface) surface.sendToPrinter({ printer: printer, copies: copies, pages: pages.text, duplex: duplex.checked, gray: gray.checked }); copies = 1; host.done() }
        onRejected: { copies = 1; host.done() }
        DropDown { width: parent.width; options: paper.printers; value: paper.printer; onPicked: v => paper.printer = v }
        Row { spacing: 10; width: parent.width
            Field { id: pages; width: parent.width - 170; placeholderText: "Todas las páginas, o 1-3, 5"; invalid: !System.validPages(text); onAccepted: paper.accept() }
            IconButton { iconName: "minimize"; hint: "Menos copias"; enabled: paper.copies > 1; onClicked: paper.copies-- }
            Label { width: 58; height: 34; horizontalAlignment: Text.AlignHCenter; text: paper.copies === 1 ? "1 copia" : paper.copies + " copias" }
            IconButton { iconName: "plus"; hint: "Más copias"; enabled: paper.copies < 99; onClicked: paper.copies++ } }
        Row { spacing: 9; Toggle { id: duplex; text: "Doble faz" } Label { height: 24; text: "Doble faz" } Item { width: 12; height: 1 } Toggle { id: gray; text: "Blanco y negro" } Label { height: 24; text: "Blanco y negro" } }
        PushButton { text: "Guardar como PDF"; iconName: "download"; onClicked: { paper.close(); Qt.callLater(host.browser.savePdf) } }
    }

    // ---- usuario y contraseña del servidor ----
    function authenticate(request) {
        push({ show: () => { auth.request = request; user.text = ""; password.text = ""; auth.open(); user.forceActiveFocus() } })
    }
    Card {
        id: auth
        property var request
        title: "Iniciar sesión"
        message: request ? Urls.origin(request.url) + " pide usuario y contraseña." + (request.realm ? " Dice: “" + request.realm + "”." : "")
                         + (String(request.url).startsWith("http:") ? " La conexión no está cifrada." : "") : ""
        acceptText: "Entrar"
        acceptEnabled: user.text !== ""
        onAccepted: { request.dialogAccept(user.text, password.text); password.text = ""; host.done() }
        onRejected: { request.dialogReject(); password.text = ""; host.done() }
        Field { id: user; width: parent.width; placeholderText: "Usuario"; onAccepted: password.forceActiveFocus() }
        Field { id: password; width: parent.width; placeholderText: "Contraseña"; echoMode: TextInput.Password; onAccepted: auth.accept() }
    }

    // ---- compartir pantalla ----
    function pickScreen(request) { push({ show: () => { screens.request = request; screens.open() } }) }
    Card {
        id: screens
        property var request: null
        property var choice: null
        property string choiceKind
        title: "Compartir pantalla"
        message: "Elegí qué puede ver el sitio."
        acceptText: "Compartir"
        acceptEnabled: choice !== null
        onAboutToShow: choice = null
        onAccepted: { choiceKind === "screen" ? request.selectScreen(choice) : request.selectWindow(choice); host.done() }
        onRejected: { request.cancel(); host.done() }
        component Source: MenuEntry {
            required property var model
            required property int index
            property string kind
            property var origin
            width: parent ? parent.width : 0
            text: model.display
            iconName: kind === "screen" ? "screen" : "window"
            highlighted: screens.choiceKind === kind && screens.choice !== null && screens.choice.row === index
            onClicked: { screens.choiceKind = kind; screens.choice = origin.index(index, 0) }
        }
        Flickable {
            width: parent.width; height: Math.min(260, sources.implicitHeight); contentHeight: sources.implicitHeight; clip: true
            Column {
                id: sources
                width: parent.width
                Repeater { model: screens.request ? screens.request.screensModel : null; Source { kind: "screen"; origin: screens.request.screensModel } }
                Repeater { model: screens.request ? screens.request.windowsModel : null; Source { kind: "window"; origin: screens.request.windowsModel } }
            }
        }
    }

    // ---- vincular un teléfono ----
    function confirmPairing(name) { push({ show: () => { phone.name = name; phone.open() } }) }
    Card {
        id: phone
        property string name
        title: "¿Vincular “" + name + "”?"
        message: "Va a compartir con esta PC sus marcadores y pestañas. Aceptá solo si acabás de escanear el código."
        acceptText: "Vincular"
        onAccepted: { Sync.answer(true); host.done() }
        onRejected: { Sync.answer(false); host.done() }
    }

    // ---- instalar una extensión ----
    function confirmExtension(name, access) { push({ show: () => { extension.name = name; extension.access = access; extension.open() } }) }
    Card {
        id: extension
        property string name
        property var access: []
        title: "¿Agregar “" + name + "”?"
        message: access.length ? "Va a poder:" : "No pide accesos especiales."
        acceptText: "Agregar"
        onAccepted: { Engine.extensions.confirmInstall(true); host.done() }
        onRejected: { Engine.extensions.confirmInstall(false); host.done() }
        Repeater {
            model: extension.access
            Label { required property string modelData; width: parent ? parent.width : 0; text: "•  " + modelData; wrapMode: Text.Wrap; maximumLineCount: 3 }
        }
    }

    // ---- dónde guardar una descarga ----
    function askLocation(id, suggested) {
        push({ show: () => { place.downloadId = id; place.currentFolder = String(suggested).replace(/\/[^/]*$/, ""); place.selectedFile = suggested; place.open() } })
    }
    FileDialog {
        id: place
        property var downloadId
        title: "Guardar como"
        fileMode: FileDialog.SaveFile
        onAccepted: { Downloads.chooseLocation(downloadId, selectedFile); host.done() }
        onRejected: { Downloads.chooseLocation(downloadId, ""); host.done() }
    }
}
