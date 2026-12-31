import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    title: "Contraseñas"
    searchHint: "Buscar por sitio o usuario"
    actions: [
        PushButton { text: "Importar"; onClicked: importer.open() },
        PushButton { text: "Agregar"; iconName: "plus"; primary: true; onClicked: editor.openFor("", "") }
    ]
    function copy(text, what) { System.copyBriefly(text); browser.toast(what + " copiada. Se borra del portapapeles en 30 segundos.") }
    ListView {
        id: list
        width: page.column; height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: VaultModel { query: page.query }
        T.ScrollBar.vertical: Scroller { parent: list.parent; height: list.height; anchors.right: parent.right }
        header: Column {
            width: page.column
            Repeater {
                model: [["savePasswords", "Ofrecer guardar contraseñas"], ["autofillPasswords", "Completarlas al abrir el sitio"]]
                Item { required property var modelData; width: page.column; height: 42
                    Label { text: parent.modelData[1]; height: parent.height }
                    Toggle { anchors { right: parent.right; verticalCenter: parent.verticalCenter } checked: Settings[parent.modelData[0]]; text: parent.modelData[1]; onToggled: Settings[parent.modelData[0]] = checked } }
            }
            Item { width: 1; height: 14 }
        }
        delegate: Item {
            id: row
            required property var loginId
            required property string origin
            required property string username
            required property string iconSource
            property string secret
            width: page.column; height: 46
            HoverHandler { id: hover; onHoveredChanged: if (!hovered) row.secret = "" }
            Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: hover.hovered ? Theme.hover : "transparent" }
            Favicon { x: 12; size: 18; anchors.verticalCenter: parent.verticalCenter; source: row.iconSource; label: Urls.prettyHost(row.origin) }
            Label { x: 44; height: parent.height; width: parent.width * 0.34; text: row.origin.replace(/^https?:\/\/(www\.)?/, "") }
            Label { x: 54 + parent.width * 0.34; height: parent.height; width: parent.width * 0.27; text: row.username || "(sin usuario)"; color: Theme.textSoft }
            Label { anchors { right: tools.left; rightMargin: 8 } height: parent.height; width: parent.width * 0.18; horizontalAlignment: Text.AlignRight; text: row.secret || "••••••••"; color: Theme.textSoft }
            Row {
                id: tools
                anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                IconButton { width: 30; iconSize: 16; iconName: "eye"; hint: "Ver"; onClicked: { row.secret = row.secret ? "" : Vault.password(row.loginId); if (!row.secret && Vault.error) page.browser.toast(Vault.error) } }
                IconButton { width: 30; iconSize: 16; iconName: "copy"; hint: "Copiar contraseña"; onClicked: { const p = Vault.password(row.loginId); p ? page.copy(p, "Contraseña") : page.browser.toast(Vault.error) } }
                IconButton { width: 30; iconSize: 16; iconName: "edit"; hint: "Cambiar"; onClicked: editor.openFor(row.origin, row.username) }
                IconButton { width: 30; iconSize: 16; iconName: "trash"; hint: "Eliminar"; onClicked: { confirm.loginId = row.loginId; confirm.message = "Se borra la de " + row.username + " en " + row.origin + ". No se puede deshacer."; confirm.open() } }
            }
        }
        footer: Column {
            readonly property var never: { Vault.revision; return Vault.neverList() }
            width: page.column; topPadding: 20; spacing: 10; visible: never.length > 0
            Label { text: "Sitios en los que no se ofrece guardar"; font.weight: Font.DemiBold; visible: parent.visible }
            Flow { width: parent.width; spacing: 6; Repeater { model: parent.parent.never; PushButton { required property string modelData; implicitHeight: 28; iconName: "close"; text: modelData.replace(/^https?:\/\//, ""); onClicked: Vault.allowAgain(modelData) } } }
        }
        EmptyNote { visible: list.count === 0; iconName: "key"; text: page.query ? "Nada coincide con “" + page.query + "”." : "Cuando inicies sesión en un sitio, Bandyt te va a ofrecer guardar la contraseña. También podés importar las de otro navegador desde un archivo CSV." }
    }
    Card { id: confirm; property var loginId: 0; title: "¿Eliminar esta contraseña?"; acceptText: "Eliminar"; dangerous: true; onAccepted: Vault.remove(loginId) }
    Card {
        id: editor
        property bool existing: false
        function openFor(origin, user) { existing = origin !== ""; site.text = origin; name.text = user; pass.text = ""; open(); (existing ? pass : site).forceActiveFocus() }
        title: existing ? "Cambiar contraseña" : "Agregar contraseña"
        acceptText: "Guardar"
        acceptEnabled: String(Urls.asAddress(site.text)) !== "" && pass.text !== ""
        onAccepted: page.browser.toast(Vault.save(Urls.origin(Urls.asAddress(site.text)), name.text.trim(), pass.text) ? "Contraseña guardada" : Vault.error)
        Field { id: site; width: parent.width; placeholderText: "Sitio, por ejemplo github.com"; readOnly: editor.existing }
        Field { id: name; width: parent.width; placeholderText: "Usuario"; readOnly: editor.existing }
        Row { spacing: 8; width: parent.width
            Field { id: pass; width: parent.width - make.width - 8; placeholderText: "Contraseña"; echoMode: make.shown ? TextInput.Normal : TextInput.Password; onAccepted: editor.accept() }
            PushButton { id: make; property bool shown: false; text: "Generar"; onClicked: { shown = true; pass.text = Vault.generate() } } }
    }
    Component.onDestruction: pass.text = ""
    FileDialog { id: importer; title: "Importar contraseñas"; currentFolder: Downloads.directoryUrl(); nameFilters: ["CSV (*.csv)"]
        onAccepted: { const n = Vault.importCsv(selectedFile); page.browser.toast(n < 0 ? Vault.error || "El archivo no tiene el formato esperado" : "Se importaron " + n + ". Borrá el CSV: las contiene sin cifrar.") } }
}
