import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    title: "Marcadores"
    searchHint: "Buscar marcadores"
    actions: [
        PushButton { text: "Traer de otro navegador"; onClicked: page.browser.openImport() },
        PushButton { text: "Importar"; onClicked: importer.open() },
        PushButton { text: "Exportar"; enabled: list.count > 0; onClicked: exporter.open() },
        PushButton { text: "Agregar"; iconName: "plus"; primary: true; onClicked: editor.openFor(0) }
    ]
    ListView {
        id: list
        width: page.column
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: BookmarkModel { allFolders: true; query: page.query }
        T.ScrollBar.vertical: Scroller { parent: list.parent; height: list.height; anchors.right: parent.right }
        section.property: "folder"
        section.delegate: Row {
            required property string section
            height: 44; spacing: 8
            Icon { name: parent.section ? "folder" : "bookmark"; y: 16 }
            Label { text: parent.section || "Barra de marcadores"; height: 44; topPadding: 10; font.weight: Font.DemiBold }
        }
        delegate: Item {
            id: row
            required property int index
            required property var bookmarkId
            required property string title
            required property string url
            required property string folder
            required property string iconSource
            width: page.column; height: 40
            HoverHandler { id: hover }
            Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: hover.hovered ? Theme.hover : "transparent" }
            TapHandler { onTapped: page.browser.navigate(row.url) }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.browser.openTab(row.url, { background: true }) }
            Favicon { x: 12; anchors.verticalCenter: parent.verticalCenter; source: row.iconSource; label: Urls.prettyHost(row.url) }
            Label { id: name; x: 42; height: parent.height; width: Math.min(implicitWidth, parent.width * 0.5); text: row.title }
            Label { height: parent.height; anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 140 } text: Urls.prettyHost(row.url); color: Theme.textDim }
            Row {
                visible: hover.hovered
                anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                readonly property int place: { let first = row.index; while (first > 0 && list.model.data(list.model.index(first - 1, 0), 260) === row.folder) --first; return row.index - first }
                IconButton { visible: page.query === ""; width: 28; height: 28; iconSize: 15; iconName: "chevron-up"; hint: "Subir"; enabled: parent.place > 0; onClicked: Bookmarks.move(row.bookmarkId, parent.place - 1) }
                IconButton { visible: page.query === ""; width: 28; height: 28; iconSize: 15; iconName: "chevron-down"; hint: "Bajar"; onClicked: Bookmarks.move(row.bookmarkId, parent.place + 1) }
                IconButton { width: 28; height: 28; iconSize: 15; iconName: "edit"; hint: "Editar"; onClicked: editor.openFor(row.bookmarkId) }
                IconButton { width: 28; height: 28; iconSize: 15; iconName: "trash"; hint: "Eliminar"; onClicked: { const m = { url: row.url, title: row.title, folder: row.folder }; const b = page.browser; Bookmarks.remove(row.bookmarkId); b.toast("Marcador eliminado", "Deshacer", () => Bookmarks.add(m.url, m.title, m.folder)) } }
            }
        }
        EmptyNote { visible: list.count === 0; iconName: "star"; text: page.query ? "Nada coincide con “" + page.query + "”." : "Guardá la página que estés viendo con Ctrl+D, o importá los marcadores de otro navegador." }
    }
    Card {
        id: editor
        property var bookmarkId: 0
        function openFor(id) {
            const e = id ? Bookmarks.entry(id) : { title: "", url: "", folder: "" }
            bookmarkId = id; name.text = e.title; address.text = e.url; folder.text = e.folder
            open(); (id ? name : address).forceActiveFocus()
        }
        title: bookmarkId ? "Editar marcador" : "Agregar marcador"
        acceptText: "Guardar"
        acceptEnabled: String(Urls.asAddress(address.text)) !== "" && (bookmarkId === 0 || name.text.trim() !== "")
        onAccepted: bookmarkId ? Bookmarks.update(bookmarkId, name.text, address.text, folder.text)
                               : Bookmarks.add(Urls.asAddress(address.text), name.text, folder.text)
        Field { id: address; width: parent.width; placeholderText: "Dirección"; onAccepted: editor.accept() }
        Field { id: name; width: parent.width; placeholderText: "Nombre"; onAccepted: editor.accept() }
        Field { id: folder; width: parent.width; iconName: "folder"; placeholderText: "Carpeta (vacía: barra)"; onAccepted: editor.accept() }
    }
    FileDialog { id: importer; title: "Importar marcadores"; currentFolder: Downloads.directoryUrl(); nameFilters: ["Marcadores (*.html *.htm)"]
        onAccepted: { const n = Bookmarks.importHtml(selectedFile); page.browser.toast(n < 0 ? "No se pudo leer el archivo" : n === 0 ? "No había marcadores nuevos" : "Se importaron " + n + " marcadores") } }
    FileDialog { id: exporter; title: "Exportar marcadores"; fileMode: FileDialog.SaveFile; defaultSuffix: "html"; nameFilters: ["Marcadores (*.html)"]
        onAccepted: page.browser.toast(Bookmarks.exportHtml(selectedFile) ? "Marcadores exportados" : "No se pudo escribir el archivo") }
}
