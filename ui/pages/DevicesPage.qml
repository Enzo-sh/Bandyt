import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Teléfonos vinculados: sus pestañas, y cómo vincular uno nuevo.
PageShell {
    id: page
    title: "Dispositivos"
    actions: [ PushButton { text: "Vincular un teléfono"; iconName: "plus"; primary: Sync.devices.length === 0; visible: Sync.code.length === 0; onClicked: Sync.startPairing() } ]
    Component.onDestruction: if (Sync.code.length) Sync.stopPairing()
    function ago(ms) {
        const m = Math.floor((Date.now() - ms) / 60000)
        return m < 1 ? "recién" : m < 60 ? "hace " + m + " min" : m < 1440 ? "hace " + Math.floor(m / 60) + " h" : Qt.formatDate(new Date(ms), "d/M/yyyy")
    }
    Flickable {
        id: view
        anchors.fill: parent
        contentHeight: body.height + 60
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        Column {
            id: body
            width: page.column
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 14
            Label { visible: Sync.problem !== ""; text: Sync.problem; color: Theme.danger }
            Rectangle { // código
                visible: Sync.code.length > 0
                width: parent.width; height: 272; radius: Theme.radiusL; color: Theme.raised; border.color: Theme.line
                Rectangle {
                    id: frame
                    x: 20; y: 20; width: 232; height: 232; radius: 10; color: "white"
                    Canvas {
                        anchors { fill: parent; margins: 14 }
                        readonly property var rows: Sync.code
                        onRowsChanged: requestPaint()
                        onPaint: {
                            const c = getContext("2d"), n = rows.length
                            c.reset()
                            if (!n) return
                            const s = Math.floor(width / n), o = Math.floor((width - s * n) / 2)
                            c.fillStyle = "black"
                            for (let y = 0; y < n; ++y) for (let x = 0; x < n; ++x) if (rows[y][x] === "1") c.fillRect(o + x * s, o + y * s, s, s)
                        }
                    }
                }
                Column {
                    anchors { left: frame.right; leftMargin: 24; right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
                    spacing: 12
                    Label { text: "Escanealo con la cámara del teléfono"; font.pixelSize: Theme.fontL; font.weight: Font.DemiBold; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2 }
                    Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 6; lineHeight: 1.3; color: Theme.textSoft
                        text: "Los dos tienen que estar en la misma red. Se abre una página con un botón para pasar a Bandyt; después aceptá acá. El código sirve una vez y vence en 5 minutos." }
                    Row { spacing: 8
                        PushButton { text: "Copiar el enlace"; iconName: "copy"; onClicked: { System.copyBriefly(Sync.link); page.browser.toast("Copiado por 30 segundos. Quien tenga el enlace puede pedir vincularse.") } }
                        PushButton { text: "Cancelar"; onClicked: Sync.stopPairing() } }
                }
            }
            Repeater {
                model: Sync.devices
                Column {
                    id: device
                    required property var modelData
                    width: body.width
                    spacing: 2
                    Item {
                        width: parent.width; height: 54
                        Icon { x: 4; name: "phone"; size: 22; anchors.verticalCenter: parent.verticalCenter; color: Theme.accentInk }
                        Column { x: 40; anchors.verticalCenter: parent.verticalCenter; spacing: 2
                            Label { text: device.modelData.name; font.weight: Font.DemiBold; font.pixelSize: Theme.fontL }
                            Label { color: Theme.textSoft; font.pixelSize: Theme.fontS; text: "Sincronizado " + page.ago(device.modelData.seen) + (device.modelData.waiting ? " · " + device.modelData.waiting + " página" + (device.modelData.waiting > 1 ? "s" : "") + " por enviar" : "") } }
                        PushButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: "Desvincular"; onClicked: { drop.device = device.modelData.id; drop.title = "¿Desvincular " + device.modelData.name + "?"; drop.open() } }
                    }
                    Repeater {
                        model: device.modelData.tabs
                        MenuEntry {
                            required property var modelData
                            width: device.width; implicitHeight: 38
                            text: modelData.t || modelData.u
                            shortcutText: Urls.prettyHost(modelData.u)
                            reserveIcon: true
                            onChosen: page.browser.openTab(modelData.u)
                        }
                    }
                    Label { visible: device.modelData.tabs.length === 0; x: 40; height: 34; text: "No tiene pestañas abiertas"; color: Theme.textDim }
                }
            }
            Item { width: parent.width; height: 56; visible: Sync.devices.length > 0
                Column { anchors.verticalCenter: parent.verticalCenter; spacing: 3
                    Label { text: "Mostrar las pestañas de esta PC en el teléfono" }
                    Label { text: "Las de ventanas privadas no se comparten nunca"; color: Theme.textSoft; font.pixelSize: Theme.fontS } }
                Toggle { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: "Compartir pestañas"; checked: Settings.syncTabs; onToggled: Settings.syncTabs = checked } }
            Item { width: parent.width; height: 56; visible: Sync.devices.length > 0 && Assistant.available
                Column { anchors.verticalCenter: parent.verticalCenter; spacing: 3
                    Label { text: "Usar Quickzap de esta PC desde el teléfono" }
                    Label { text: "Con cada pregunta, el modelo se carga en esta PC aunque estés en otra cosa"; color: Theme.textSoft; font.pixelSize: Theme.fontS } }
                Toggle { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: "Quickzap desde el teléfono"; checked: Settings.phoneAssistant; onToggled: Settings.phoneAssistant = checked } }
            Label { visible: Sync.devices.length > 0; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.3; color: Theme.textDim; font.pixelSize: Theme.fontS
                text: "Se sincroniza cuando abrís Bandyt en el teléfono y los dos están en la misma red. Va directo de un equipo al otro, cifrado. Para mandar una página: clic derecho, “Enviar a”." }
        }
    }
    EmptyNote { visible: Sync.devices.length === 0 && Sync.code.length === 0; iconName: "phone"; text: "Vinculá tu teléfono para tener los mismos marcadores en los dos, ver las pestañas del otro y mandarte páginas. Sin cuentas ni servidores: va directo por tu red, cifrado." }
    Card { id: drop; property string device; message: "Deja de sincronizar. Los marcadores que ya están en cada equipo se quedan."; acceptText: "Desvincular"; dangerous: true; onAccepted: Sync.remove(device) }
}
