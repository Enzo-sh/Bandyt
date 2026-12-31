import QtQuick
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: editor
    property var bookmarkId: 0
    property string address
    panelWidth: 320
    padding: 14
    spacingItems: 10
    function openFor(id) {
        const e = Bookmarks.entry(id)
        if (!e.id) return
        bookmarkId = id
        address = e.url
        name.text = e.title
        folder.text = e.folder
        open()
        name.forceActiveFocus()
        name.selectAll()
    }
    function save() { if (Bookmarks.update(bookmarkId, name.text, address, folder.text)) close() }
    Label { text: "Marcador guardado"; font.weight: Font.DemiBold }
    Field { id: name; width: parent.width; placeholderText: "Nombre"; onAccepted: editor.save() }
    Field { id: folder; width: parent.width; iconName: "folder"; placeholderText: "Carpeta (vacía: barra)"; onAccepted: editor.save() }
    Flow {
        width: parent.width; spacing: 6
        Repeater {
            model: editor.visible ? Bookmarks.folders().slice(0, 6) : []
            PushButton { required property string modelData; implicitHeight: 26; text: modelData; onClicked: folder.text = modelData }
        }
    }
    Row {
        anchors.right: parent.right; spacing: 8
        PushButton { text: "Quitar"; danger: true; onClicked: { Bookmarks.remove(editor.bookmarkId); editor.close() } }
        PushButton { text: "Listo"; primary: true; onClicked: editor.save() }
    }
}
