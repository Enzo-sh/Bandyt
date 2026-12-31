import QtQuick
import Bandyt.Ui

Rectangle {
    id: bar
    required property var browser
    readonly property var web: browser.web
    visible: false
    width: 380; height: 44; radius: 12
    color: Theme.raised
    border.color: Theme.line
    function open() { visible = true; input.forceActiveFocus(); input.selectAll(); if (input.text && web) web.find(input.text, false) }
    function close() { if (!visible) return; visible = false; if (web) web.find("", false); browser.focusPage() }
    Row {
        anchors { fill: parent; margins: 5 }
        spacing: 2
        Field {
            id: input
            width: 216; height: 34; iconName: "search"; placeholderText: "Buscar en la página"
            invalid: text !== "" && bar.web && bar.web.matches === 0 && !typing.running
            onTextEdited: { typing.restart(); if (bar.web) bar.web.find(text, false) }
            Keys.onEscapePressed: bar.close()
            Keys.onReturnPressed: e => { if (bar.web) bar.web.find(text, e.modifiers & Qt.ShiftModifier) }
            Timer { id: typing; interval: 350 }
        }
        Label { width: 56; height: 34; horizontalAlignment: Text.AlignHCenter; color: Theme.textSoft; font.pixelSize: Theme.fontS; text: input.text && bar.web ? bar.web.activeMatch + "/" + bar.web.matches : "" }
        IconButton { iconName: "chevron-up"; hint: "Anterior"; onClicked: bar.web.find(input.text, true) }
        IconButton { iconName: "chevron-down"; hint: "Siguiente"; onClicked: bar.web.find(input.text, false) }
        IconButton { iconName: "close"; iconSize: 16; hint: "Cerrar"; onClicked: bar.close() }
    }
}
