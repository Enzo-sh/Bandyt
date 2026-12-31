import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: pane
    required property var surface
    required property var browser
    readonly property var f: surface && surface.failure ? surface.failure : ({ kind: "", host: "", url: "", text: "", code: 0 })
    readonly property bool certificate: f.kind === "certificate"
    readonly property bool danger: f.kind === "danger"
    readonly property bool insecure: f.kind === "insecure"
    readonly property bool warning: certificate || danger || insecure
    readonly property var known: ({
        "-105": ["No se encontró el sitio", "Revisá que la dirección esté bien escrita."],
        "-106": ["No hay conexión a internet", "Revisá la red y volvé a intentar."],
        "-102": ["El sitio rechazó la conexión", "Puede estar caído o no aceptar conexiones en esa dirección."],
        "-118": ["El sitio tardó demasiado en responder", "Puede estar sobrecargado, o la conexión es lenta."],
        "-7": ["El sitio tardó demasiado en responder", "Puede estar sobrecargado, o la conexión es lenta."],
        "-109": ["No se puede llegar al sitio", "La dirección existe pero la red no la alcanza."],
        "-310": ["La página redirige sin fin", "Borrar las cookies de este sitio suele resolverlo."],
        "-6": ["No se encontró el archivo", "Puede que se haya movido o borrado."],
        "-300": ["La dirección no es válida", "Revisá cómo está escrita."]
    })[String(f.code)] || ["No se pudo cargar la página", "Volvé a intentar en un momento."]
    color: danger ? (Theme.dark ? "#2A0F16" : "#FBE3E5") : Theme.page
    MouseArea { anchors.fill: parent; hoverEnabled: true }
    Column {
        width: Math.min(parent.width - 48, 460)
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -40
        spacing: 14
        Icon { name: pane.certificate || pane.insecure ? "unlock" : "warning"; size: 34; color: pane.certificate || pane.danger ? Theme.danger : pane.insecure ? Theme.warn : Theme.textSoft }
        Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 3; font.pixelSize: 21; font.weight: Font.DemiBold
            text: pane.danger ? "Sitio peligroso" : pane.insecure ? pane.f.host + " no admite una conexión segura" : pane.certificate ? "La conexión con este sitio no es segura" : pane.f.kind === "crash" ? "Esta página dejó de funcionar" : pane.known[0] }
        Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 7; lineHeight: 1.3; color: Theme.textSoft
            text: pane.danger ? pane.f.host + " figura en listas de sitios que roban datos o instalan programas dañinos. Lo más seguro es salir."
                : pane.insecure ? "Lo que veas o escribas ahí viaja sin cifrar: alguien en la misma red podría leerlo o cambiarlo. No pongas contraseñas ni datos de pago."
                : pane.certificate ? "Bandyt no pudo confirmar que " + pane.f.host + " sea quien dice ser. Alguien podría estar interceptando la conexión para robar contraseñas o datos de pago."
                : pane.f.kind === "crash" ? "Se cerró su proceso, posiblemente por falta de memoria. Las demás pestañas no se ven afectadas." : pane.known[1] }
        Label { width: parent.width; wrapMode: Text.WrapAnywhere; maximumLineCount: 3; color: Theme.textDim; font.pixelSize: Theme.fontS; text: String(pane.f.url) + (pane.f.text ? "\n" + pane.f.text : ""); visible: pane.f.kind !== "crash" && !pane.danger }
        Row {
            spacing: 8
            PushButton { primary: true; text: pane.warning ? "Volver a un lugar seguro" : "Reintentar"
                onClicked: {
                    if (!pane.warning) return pane.surface.retry()
                    const b = pane.browser, s = pane.surface
                    if (pane.certificate) s.rejectCertificate()
                    else s.failure = null
                    if (s.canGoBack && pane.certificate) s.goBack(); else if (String(s.url) !== "" && String(s.url) !== "about:blank") { b.tabs.set(s.tabId, "url", s.url); b.tabs.set(s.tabId, "title", s.title) } else b.tabs.set(s.tabId, "url", "bandyt:inicio")
                } }
            PushButton { visible: pane.danger || pane.insecure; danger: pane.danger; text: pane.danger ? "Entrar igual, bajo mi riesgo" : "Continuar sin cifrar"; onClicked: pane.surface.proceed() }
            PushButton { visible: pane.certificate && pane.f.overridable === true; danger: true; text: "Continuar igual"; onClicked: pane.surface.trustAndContinue() }
        }
    }
}
