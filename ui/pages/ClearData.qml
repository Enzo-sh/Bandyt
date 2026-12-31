import QtQuick
import Bandyt.Core
import Bandyt.Ui

Card {
    id: card
    property var browser: null
    property int span: 1
    title: "Borrar datos de navegación"
    acceptText: "Borrar"
    dangerous: true
    acceptEnabled: visits.checked || cookies.checked || cache.checked || closed.checked
    onAccepted: {
        if (visits.checked) History.clearSince(span ? Date.now() - span * 3600000 : 0)
        if (cookies.checked) Engine.clearCookies()
        if (cache.checked) Engine.clearCache()
        if (closed.checked) browser.tabs.forgetClosed()
        browser.toast("Datos borrados")
    }
    component Check: Item {
        property alias checked: box.checked
        property string label
        property string note
        width: parent ? parent.width : 0; height: 42
        Label { text: parent.label; y: 3 }
        Label { text: parent.note; y: 21; color: Theme.textDim; font.pixelSize: Theme.fontS }
        Toggle { id: box; checked: true; text: parent.label; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
    }
    Check { id: visits; label: "Historial"; note: "Del período elegido abajo" }
    Segmented { visible: visits.checked; options: [{ value: 1, text: "1 hora" }, { value: 24, text: "1 día" }, { value: 168, text: "1 semana" }, { value: 0, text: "Todo" }]; value: card.span; onPicked: v => card.span = v }
    Check { id: cookies; checked: false; label: "Cookies"; note: "Todas. Se cierran las sesiones de los sitios" }
    Check { id: cache; label: "Caché"; note: "Archivos guardados para cargar más rápido" }
    Check { id: closed; label: "Pestañas cerradas"; note: "La lista para reabrirlas en esta ventana" }
}
