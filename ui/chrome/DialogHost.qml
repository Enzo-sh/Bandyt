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
