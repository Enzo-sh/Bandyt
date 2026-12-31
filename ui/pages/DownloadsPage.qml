import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    title: "Descargas"
    actions: [
        PushButton { text: "Abrir carpeta"; iconName: "folder"; onClicked: System.openFile(Downloads.directory) },
        PushButton { text: "Limpiar lista"; enabled: Downloads.count > Downloads.active; onClicked: Downloads.clearFinished() }
    ]
    ListView {
        id: list
        width: page.column
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: Downloads
        T.ScrollBar.vertical: Scroller { parent: list.parent; height: list.height; anchors.right: parent.right }
        delegate: DownloadRow { roomy: true; width: page.column }
        EmptyNote { visible: list.count === 0; iconName: "download"; text: "Los archivos que descargues van a aparecer acá. Se guardan en " + Downloads.directory + "." }
    }
}
