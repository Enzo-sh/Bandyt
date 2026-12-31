import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

// Diálogo modal con título, contenido y botones.
T.Popup {
    id: control
    property string title
    property string message
    property string acceptText: "Aceptar"
    property string rejectText: "Cancelar"
    property bool showReject: true
    property bool acceptEnabled: true
    property bool dangerous: false
    property bool decided: false
    default property alias items: extra.data
    signal accepted()
    signal rejected()
    function accept() { if (!acceptEnabled) return; decided = true; close(); accepted() }
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    width: Math.min(420, parent ? parent.width - 40 : 420)
    height: Math.min(body.implicitHeight + 40, parent ? parent.height - 40 : 600)
    padding: 20
    closePolicy: T.Popup.CloseOnEscape
    onAboutToShow: decided = false
    onClosed: if (!decided) rejected()
    T.Overlay.modal: Rectangle { color: "#8C05070D" }
    background: Rectangle { radius: Theme.radiusL; color: Theme.raised; border.color: Theme.line }
    contentItem: Flickable {
        contentHeight: body.implicitHeight
        clip: contentHeight > height
        interactive: contentHeight > height
        Column {
            id: body
            width: parent.width
            spacing: 14
            Label { width: parent.width; text: control.title; font.pixelSize: 17; font.weight: Font.DemiBold; wrapMode: Text.Wrap; maximumLineCount: 3; visible: text !== "" }
            Label { width: parent.width; text: control.message; color: Theme.textSoft; wrapMode: Text.Wrap; maximumLineCount: 14; lineHeight: 1.25; visible: text !== "" }
            Column { id: extra; width: parent.width; spacing: 10; visible: children.length > 0 }
            Row {
                anchors.right: parent.right
                spacing: 8
                PushButton { visible: control.showReject; text: control.rejectText; onClicked: control.close() }
                PushButton { text: control.acceptText; primary: !control.dangerous; danger: control.dangerous; enabled: control.acceptEnabled; onClicked: control.accept() }
            }
        }
    }
}
