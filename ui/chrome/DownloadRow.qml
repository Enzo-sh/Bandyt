import QtQuick
import Bandyt.Core
import Bandyt.Ui

Item {
    id: row
    required property var downloadId
    required property string name
    required property string path
    required property string url
    required property string status
    required property real fraction
    required property real total
    required property string detail
    required property bool fileExists
    readonly property bool running: status === "progress" || status === "paused"
    property bool roomy: false
    height: roomy ? 66 : 56
    HoverHandler { id: hover }
    Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: hover.hovered ? Theme.hover : "transparent" }
    TapHandler { enabled: row.fileExists; onDoubleTapped: System.openFile(row.path) }
    Rectangle {
        id: badge
        x: 10; width: 34; height: 34; radius: 9; color: Theme.field; anchors.verticalCenter: parent.verticalCenter
        Icon { anchors.centerIn: parent; name: row.status === "failed" || row.status === "risky" ? "warning" : row.running ? "download" : "file"; color: row.status === "failed" || row.status === "risky" ? Theme.danger : row.running ? Theme.accentInk : Theme.textSoft }
    }
    Column {
        anchors { left: badge.right; leftMargin: 12; right: buttons.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 3
        Label { width: parent.width; text: row.name; elide: Text.ElideMiddle; font.strikeout: row.status === "cancelled"; font.weight: Font.Medium }
        Label { width: parent.width; text: row.detail; color: row.status === "failed" ? Theme.danger : Theme.textSoft; font.pixelSize: Theme.fontS }
        Rectangle {
            visible: row.running; width: parent.width; height: 3; radius: 1.5; color: Theme.line
            Rectangle { height: 3; radius: 1.5; width: parent.width * (row.total > 0 ? row.fraction : 0.35); color: row.status === "paused" ? Theme.textDim : Theme.accent }
        }
    }
    Row {
        id: buttons
        anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
        PushButton { visible: row.status === "risky"; implicitHeight: 28; text: "Descartar"; onClicked: Downloads.discard(row.downloadId) }
        Item { visible: row.status === "risky"; width: 6; height: 1 }
        PushButton { visible: row.status === "risky"; implicitHeight: 28; danger: true; text: "Conservar"; onClicked: Downloads.keep(row.downloadId) }
        IconButton { visible: row.status === "progress"; iconName: "pause"; hint: "Pausar"; onClicked: Downloads.pause(row.downloadId) }
        IconButton { visible: row.status === "paused" || row.status === "failed" && row.detail.indexOf("reintentar") > 0; iconName: row.status === "failed" ? "reload" : "play"; hint: row.status === "failed" ? "Reintentar" : "Continuar"; onClicked: Downloads.resume(row.downloadId) }
        IconButton { visible: row.running; iconName: "close"; hint: "Cancelar"; onClicked: Downloads.cancel(row.downloadId) }
        IconButton { visible: row.fileExists; iconName: "external"; hint: "Abrir"; onClicked: System.openFile(row.path) }
        IconButton { visible: row.fileExists; iconName: "folder"; hint: "Mostrar en la carpeta"; onClicked: System.showInFolder(row.path) }
        IconButton { visible: !row.running && row.status !== "risky" && (row.roomy || !row.fileExists); iconName: "trash"; hint: "Quitar de la lista"; onClicked: Downloads.removeEntry(row.downloadId) }
    }
}
