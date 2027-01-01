import QtQuick
import QtQuick.Dialogs
import Bandyt.Core
import Bandyt.Ui

// Traer datos de otro navegador.
Card {
    id: card
    required property var browser
    property var sources: []
    property int chosen: 0
    readonly property var source: sources[chosen] || null
    function start() { sources = Importer.sources(); chosen = 0; open() }
    title: "Traer de otro navegador"
    message: sources.length ? "" : "No se encontró otro navegador en este equipo. Podés importar un archivo de marcadores desde la página de Marcadores."
    acceptText: Importer.busy ? "Importando…" : "Importar"
    acceptEnabled: !!source && !Importer.busy && (marks.checked || past.checked)
    onAccepted: Importer.run(source, marks.checked, past.checked)
    component Line: Item {
        property string label
        default property alias control: slot.data
        width: parent ? parent.width : 0; height: 32
        Label { text: parent.label; height: parent.height }
        Item { id: slot; width: childrenRect.width; height: childrenRect.height; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
    }
    Column {
        width: parent.width; spacing: 2
        Repeater {
            model: card.sources
            MenuEntry {
                required property var modelData
                required property int index
                width: parent ? parent.width : 0; implicitHeight: 36
                text: modelData.name + (modelData.profile ? " · " + modelData.profile : "")
                iconName: card.chosen === index ? "check" : ""; reserveIcon: true
                highlighted: card.chosen === index
                onClicked: card.chosen = index
            }
        }
    }
    Line { visible: !!card.source; label: "Marcadores"; Toggle { id: marks; checked: true; text: "Marcadores" } }
    Line { visible: !!card.source; label: "Historial"; Toggle { id: past; checked: true; text: "Historial" } }
    Column {
        width: parent.width; spacing: 8
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Label { text: "Contraseñas"; font.weight: Font.DemiBold; topPadding: 4 }
        Label {
            width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 6; lineHeight: 1.25; color: Theme.textSoft; font.pixelSize: Theme.fontS
            text: card.source && card.source.kind === "firefox"
                ? "Solo Firefox puede abrir las suyas. En Firefox entrá a about:logins, menú ⋯, “Exportar contraseñas”, y después elegí ese archivo acá."
                : "Solo el otro navegador puede abrir las suyas. En Chrome, Brave o Edge entrá a Ajustes, Contraseñas, “Exportar”, y después elegí ese archivo acá."
        }
        PushButton { text: "Elegir el archivo"; iconName: "key"; onClicked: { card.close(); csv.open() } }
    }
    FileDialog {
        id: csv
        title: "Importar contraseñas"
        currentFolder: Downloads.directoryUrl()
        nameFilters: ["CSV (*.csv)"]
        onAccepted: card.browser.importPasswords(selectedFile)
    }
}
