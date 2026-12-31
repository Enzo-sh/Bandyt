import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    readonly property var store: Engine.extensions
    title: "Extensiones"
    actions: [
        PushButton { text: "Buscar actualizaciones"; iconName: "reload"; visible: page.store.count > 0; enabled: !page.store.busy; onClicked: { page.store.checkUpdates(); page.browser.toast("Buscando versiones nuevas. Si hay alguna, se instala sola.") } },
        PushButton { text: "Instalar desde un archivo"; iconName: "file"; enabled: !page.store.busy; onClicked: picker.open() }
    ]
    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        Column {
            id: column
            width: page.column
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 14
            Row {
                spacing: 8
                Field { id: address; width: column.width - 8 - add.width; iconName: "puzzle"; placeholderText: "Pegá la dirección de una extensión de Chrome Web Store"
                    invalid: text !== "" && page.store.idFrom(text) === ""; onAccepted: add.clicked() }
                PushButton { id: add; primary: true; text: page.store.busy ? "Descargando…" : "Agregar"; enabled: !page.store.busy && page.store.idFrom(address.text) !== ""
                    onClicked: { page.store.installFromStore(address.text); address.text = "" } }
            }
            Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; lineHeight: 1.25; color: Theme.textSoft; font.pixelSize: Theme.fontS
                text: "El motor de Bandyt admite extensiones Manifest V3, pero solo parte de las funciones de Chrome: las que cambian páginas suelen andar; las que dependen de pestañas, menús o bloqueo de red pueden fallar. Cada una ocupa memoria mientras está activa. No funcionan en ventanas privadas." }
            Repeater {
                model: page.store
                Item {
                    id: row
                    required property string extensionId
                    required property string name
                    required property string description
                    required property string version
                    required property bool active
                    required property var access
                    width: column.width; height: texts.implicitHeight + 26
                    Rectangle { anchors.fill: parent; radius: Theme.radiusM; color: Theme.panel; border.color: Theme.line }
                    Icon { x: 16; y: 16; name: "puzzle"; size: 22; color: row.active ? Theme.accentInk : Theme.textDim }
                    Column {
                        id: texts
                        anchors { left: parent.left; leftMargin: 52; right: buttons.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
                        spacing: 4
                        Label { width: parent.width; text: row.name + "  " + row.version; font.weight: Font.Medium }
                        Label { width: parent.width; visible: text !== ""; text: row.description; color: Theme.textSoft; font.pixelSize: Theme.fontS; wrapMode: Text.Wrap; maximumLineCount: 3 }
                        Label { width: parent.width; visible: row.access.length > 0; text: row.access.join(". "); color: Theme.textDim; font.pixelSize: Theme.fontS; wrapMode: Text.Wrap; maximumLineCount: 3 }
                    }
                    Row {
                        id: buttons
                        spacing: 8
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        Toggle { anchors.verticalCenter: parent.verticalCenter; checked: row.active; text: row.name; onToggled: page.store.setEnabled(row.extensionId, checked) }
                        IconButton { iconName: "trash"; hint: "Quitar"; onClicked: page.store.remove(row.extensionId) }
                    }
                }
            }
        }
    }
    FileDialog { id: picker; title: "Instalar extensión"; currentFolder: Downloads.directoryUrl(); nameFilters: ["Extensiones (*.crx *.zip)"]; onAccepted: page.store.installFile(selectedFile) }
}
