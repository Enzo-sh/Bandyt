import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: prompt
    required property var browser
    property var surface
    readonly property var request: surface && surface.permissionQueue.length ? surface.permissionQueue[0] : null
    visible: request !== null
    width: 372
    height: column.implicitHeight + 30
    radius: Theme.radiusL
    color: Theme.raised
    border.color: Theme.line
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.text
    MouseArea { anchors.fill: parent; hoverEnabled: true }
    Column {
        id: column
        x: 16; y: 15; width: parent.width - 32
        spacing: 12
        Row {
            spacing: 11
            Icon { name: prompt.request ? Permissions.icon(prompt.request.type) : ""; size: 22; color: Theme.accentInk }
            Label { id: title; width: 300; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.2
                text: prompt.request ? Urls.prettyHost(prompt.request.origin) + " quiere " + Permissions.question(prompt.request.type) + "." : "" }
        }
        Item {
            width: parent.width; height: 24; visible: !prompt.browser.isPrivate
            Toggle { id: keep; checked: true; text: "Recordar" }
            Label { x: 50; height: 24; text: "Recordar para este sitio"; color: Theme.textSoft }
        }
        Row {
            anchors.right: parent.right; spacing: 8
            PushButton { text: "Bloquear"; onClicked: prompt.surface.answerPermission(false, keep.checked) }
            PushButton { text: "Permitir"; primary: true; onClicked: prompt.surface.answerPermission(true, keep.checked) }
        }
    }
}
