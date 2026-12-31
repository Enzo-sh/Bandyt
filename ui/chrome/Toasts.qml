import QtQuick
import Bandyt.Ui

// Un aviso breve por vez.
Rectangle {
    id: toast
    property string action
    property var callback: null
    visible: false
    width: Math.min(parent.width - 40, row.width + 28)
    height: Math.max(42, message.implicitHeight + 20)
    radius: 12
    color: Theme.raised
    border.color: Theme.line
    Accessible.role: Accessible.AlertMessage
    Accessible.name: message.text
    function show(text, actionText, fn) {
        message.text = text; action = actionText; callback = fn; visible = true
        timer.interval = actionText ? 6000 : 2600
        timer.restart()
    }
    Timer { id: timer; onTriggered: { toast.visible = false; toast.callback = null } }
    HoverHandler { onHoveredChanged: hovered ? timer.stop() : timer.restart() }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 12
        Label { id: message; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, 460); wrapMode: Text.Wrap; maximumLineCount: 3 }
        PushButton { visible: toast.action !== ""; implicitHeight: 28; anchors.verticalCenter: parent.verticalCenter; text: toast.action; onClicked: { const f = toast.callback; toast.visible = false; toast.callback = null; if (f) f() } }
    }
}
