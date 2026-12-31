import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: page
    property var browser: null
    color: Theme.page
    focus: true
    onBrowserChanged: if (browser) {
        const q = browser.pendingQuestion
        browser.pendingQuestion = ""
        Qt.callLater(() => q ? chat.ask(q) : chat.focusInput())
    }
    Row {
        anchors { right: parent.right; top: parent.top; margins: 14 }
        spacing: 8
        z: 1
        PushButton { text: "Nueva"; iconName: "edit"; enabled: chat.messages.count > 0; onClicked: chat.messages.clear() }
        PushButton { text: "Memoria"; iconName: "book"; onClicked: page.browser.openInternal("bandyt:memoria") }
        PushButton { text: "Abrir completa"; iconName: "external"; enabled: String(Assistant.address) !== ""; onClicked: chat.openWeb() }
    }
    QuickzapChat {
        id: chat
        browser: page.browser
        width: Math.min(parent.width - 48, 760)
        anchors { top: parent.top; topMargin: 60; bottom: parent.bottom; bottomMargin: 24; horizontalCenter: parent.horizontalCenter }
    }
}
