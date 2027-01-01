import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: panel
    required property var browser
    color: Theme.page
    function ask(text) { chat.ask(text) }
    function askAbout(ids, text) { chat.askAbout(ids, text) }
    function focusInput() { chat.focusInput() }
    Rectangle { width: 1; height: parent.height; color: Theme.line }
    Item {
        id: head
        x: 16; width: parent.width - 24; height: 46
        Icon { name: "zap"; size: 18; color: Theme.accentInk; anchors.verticalCenter: parent.verticalCenter }
        Label { x: 27; height: parent.height; text: "Quickzap"; font.weight: Font.DemiBold }
        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            IconButton { iconName: "edit"; iconSize: 16; hint: "Conversación nueva"; enabled: chat.messages.count > 0; onClicked: chat.messages.clear() }
            IconButton { iconName: "bookmark"; iconSize: 16; hint: "Guardar esta página en su memoria"; visible: chat.canLearn; enabled: Assistant.state === Assistant.Ready && !!panel.browser.web; onClicked: chat.savePage() }
            IconButton { iconName: "book"; iconSize: 16; hint: "Memoria"; onClicked: panel.browser.openInternal("bandyt:memoria") }
            IconButton { iconName: "external"; iconSize: 16; hint: "Abrir Quickzap completa"; enabled: String(Assistant.address) !== ""; onClicked: chat.openWeb() }
            IconButton { iconName: "close"; iconSize: 16; hint: "Cerrar (Alt+Q)"; onClicked: panel.browser.assistantOpen = false }
        }
    }
    QuickzapChat {
        id: chat
        browser: panel.browser
        offerPage: true
        usePage: true
        anchors { top: head.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 16; rightMargin: 14; bottomMargin: 14 }
        Component.onCompleted: focusInput()
    }
}
