import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Controles del modo lectura. Viven fuera de la página.
Rectangle {
    id: bar
    required property var surface
    readonly property var style: surface.readerStyle
    readonly property bool mine: Speaker.owner === surface.voice
    function change(key, value) { const s = Object.assign({}, style); s[key] = value; Settings.readerStyle = JSON.stringify(s) }
    width: row.width + 14
    height: 46
    radius: 23
    color: Theme.raised
    border.color: Theme.line
    MouseArea { anchors.fill: parent } // los clics no pasan a la página
    component Rule: Rectangle { width: 1; height: 20; color: Theme.line; anchors.verticalCenter: parent.verticalCenter }
    component Mini: IconButton { anchors.verticalCenter: parent.verticalCenter; corner: 16 }
    Row {
        id: row
        x: 7
        height: parent.height
        spacing: 3
        Mini { iconName: bar.mine ? "pause" : "play"; checked: bar.mine; visible: Speaker.available; hint: bar.mine ? "Detener la voz" : "Escuchar desde acá"; onClicked: bar.mine ? Speaker.stop() : bar.surface.listen() }
        Mini { visible: Speaker.available; text: ""; iconName: "gauge"; hint: "Velocidad: " + bar.style.rate + "×"; onClicked: { const all = [0.8, 1, 1.25, 1.5, 2], i = all.indexOf(bar.style.rate); bar.change("rate", all[(i + 1) % all.length]); if (bar.mine) bar.surface.listen() } }
        Label { visible: Speaker.available; text: bar.style.rate + "×"; color: Theme.textSoft; font.pixelSize: Theme.fontS; anchors.verticalCenter: parent.verticalCenter; rightPadding: 6 }
        Rule { visible: Speaker.available }
        Mini { iconName: "minus"; hint: "Letra más chica"; enabled: bar.style.size > 14; onClicked: bar.change("size", bar.style.size - 1) }
        Mini { iconName: "plus"; hint: "Letra más grande"; enabled: bar.style.size < 32; onClicked: bar.change("size", bar.style.size + 1) }
        Mini { iconName: "columns"; hint: "Ancho de la columna"; onClicked: { const all = [560, 680, 860]; bar.change("width", all[(all.indexOf(bar.style.width) + 1) % 3]) } }
        Mini { iconName: "letter"; checked: bar.style.font === "serif"; hint: bar.style.font === "serif" ? "Letra sin remates" : "Letra con remates"; onClicked: bar.change("font", bar.style.font === "serif" ? "sans" : "serif") }
        Rule {}
        Repeater {
            model: [["claro", "#fbfcfe"], ["sepia", "#f0dfbf"], ["oscuro", "#11131d"]]
            Item {
                required property var modelData
                width: 30; height: row.height
                Rectangle { anchors.centerIn: parent; width: 20; height: 20; radius: 10; color: parent.modelData[1]; border { width: bar.style.tone === parent.modelData[0] ? 2 : 1; color: bar.style.tone === parent.modelData[0] ? Theme.accent : Theme.textDim } }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: bar.change("tone", parent.modelData[0]); Accessible.role: Accessible.RadioButton; Accessible.name: "Fondo " + parent.modelData[0] }
            }
        }
        Rule {}
        Mini { iconName: "close"; hint: "Salir del modo lectura (F9)"; onClicked: bar.surface.closeReader() }
    }
}
