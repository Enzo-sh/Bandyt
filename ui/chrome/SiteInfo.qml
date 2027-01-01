import QtQuick
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: info
    required property var browser
    readonly property url url: browser.currentUrl
    readonly property string host: Urls.host(url)
    property int revision: 0
    panelWidth: 330
    padding: 14
    spacingItems: 10
    onAboutToShow: revision++
    Row {
        spacing: 10
        Icon { name: String(info.url).startsWith("https") ? "lock" : "unlock"; color: String(info.url).startsWith("https") ? Theme.good : Theme.warn; size: 20 }
        Column {
            Label { text: Urls.prettyHost(info.url) || "Archivo local"; font.weight: Font.DemiBold; width: 260 }
            Label {
                width: 260; wrapMode: Text.Wrap; maximumLineCount: 3; color: Theme.textSoft; font.pixelSize: Theme.fontS
                text: info.browser.web && info.browser.web.insecureCertificate ? "Aceptaste un certificado que no se pudo verificar."
                    : String(info.url).startsWith("https") ? "La conexión está cifrada."
                    : String(info.url).startsWith("http:") ? "La conexión no está cifrada. No escribas contraseñas ni datos de pago acá."
                    : "Página de tu equipo."
            }
        }
    }
    MenuLine {}
    Item {
        width: parent.width; height: 42; visible: info.host !== ""
        Column {
            anchors.verticalCenter: parent.verticalCenter
            readonly property int cut: { Engine.filter.blocked; return Engine.filter.blockedOn(info.host) }
            Label { text: "Bloquear anuncios acá" }
            Label { visible: block.checked; font.pixelSize: Theme.fontS; color: Theme.textSoft
                text: parent.cut === 0 ? "Nada bloqueado en esta página" : parent.cut === 1 ? "1 pedido bloqueado en esta página" : parent.cut + " pedidos bloqueados en esta página" }
        }
        Toggle {
            id: block
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            enabled: Settings.blockTrackers
            checked: { info.revision; return Settings.blockTrackers && !Engine.isExcepted(info.host) }
            text: "Bloquear anuncios acá"
            onToggled: { Engine.setExcepted(info.host, !checked); info.revision++; info.browser.web.reload() }
        }
    }
    Item {
        width: parent.width; height: 36; visible: info.host !== ""
        Label { text: "No suspender este sitio"; anchors.verticalCenter: parent.verticalCenter }
        Toggle {
            readonly property string site: Urls.prettyHost(info.url)
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            checked: Settings.suspendExceptions.indexOf(site) >= 0
            text: "No suspender este sitio"
            onToggled: Settings.suspendExceptions = checked ? Settings.suspendExceptions.concat([site]) : Settings.suspendExceptions.filter(s => s !== site)
        }
    }
    Item {
        width: parent.width; height: 36; visible: info.host !== "" && Settings.indexPages && !info.browser.isPrivate
        Label { text: "Guardar el texto para buscarlo"; anchors.verticalCenter: parent.verticalCenter }
        Toggle {
            readonly property string site: Urls.prettyHost(info.url)
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            checked: Settings.indexExceptions.indexOf(site) < 0
            text: "Guardar el texto para buscarlo"
            onToggled: {
                Settings.indexExceptions = checked ? Settings.indexExceptions.filter(s => s !== site) : Settings.indexExceptions.concat([site])
                if (!checked) History.forgetTexts(site)
            }
        }
    }
    Repeater {
        model: { info.revision; return info.browser.isPrivate ? [] : Permissions.forOrigin(info.url) }
        Item {
            id: row
            required property var modelData
            width: parent ? parent.width : 0; height: 36
            Icon { name: row.modelData.icon; anchors.verticalCenter: parent.verticalCenter }
            Label { x: 28; text: row.modelData.label; anchors.verticalCenter: parent.verticalCenter }
            Toggle {
                anchors { right: forget.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
                checked: row.modelData.allowed
                text: row.modelData.label
                onToggled: { Permissions.remember(info.url, row.modelData.type, checked); info.revision++ }
            }
            IconButton { id: forget; anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 28; height: 28; iconSize: 15; iconName: "trash"; hint: "Volver a preguntar"; onClicked: { Permissions.forget(Urls.origin(info.url), row.modelData.type); info.revision++ } }
        }
    }
    PushButton { width: parent.width; text: "Todos los permisos"; onClicked: { info.close(); info.browser.openInternal("bandyt:ajustes/privacidad") } }
}
