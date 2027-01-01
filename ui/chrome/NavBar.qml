import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: bar
    required property var browser
    readonly property var web: browser.web
    readonly property bool standalone: browser.sideTabs // sin barra de pestañas arriba
    readonly property bool buttons: standalone && !browser.framed
    readonly property bool leftButtons: buttons && Settings.windowButtons === "left"
    color: standalone ? "transparent" : browser.panelColor

    function focusAddress() { address.focusAll() }
    function openMenu() { menu.open() }
    function openTranslate() { address.openTranslate() }
    function editBookmark() { address.editBookmark() }
    function toggleDownloads() { downloads.opened ? downloads.close() : downloads.open() }

    DragZone { browser: bar.browser; anchors.fill: parent; enabled: bar.standalone }

    Row {
        id: left
        x: 8
        height: parent.height
        spacing: 2
        Item {
            visible: bar.leftButtons
            width: 72; height: parent.height
            WindowButtons { browser: bar.browser; x: 6; anchors.verticalCenter: parent.verticalCenter; lights: Settings.macButtons }
        }
        IconButton {
            id: backButton
            anchors.verticalCenter: parent.verticalCenter
            iconName: "back"; hint: "Atrás (Alt+←)"
            enabled: bar.web ? bar.web.canGoBack : false
            onClicked: bar.web.goBack()
            onPressAndHold: trail.openFor(this, true)
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: trail.openFor(backButton, true) }
        }
        IconButton {
            id: forwardButton
            anchors.verticalCenter: parent.verticalCenter
            iconName: "forward"; hint: "Adelante (Alt+→)"
            enabled: bar.web ? bar.web.canGoForward : false
            onClicked: bar.web.goForward()
            onPressAndHold: trail.openFor(this, false)
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: trail.openFor(forwardButton, false) }
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            readonly property bool busy: bar.browser.content ? bar.browser.content.loading : false
            iconName: busy ? "close" : "reload"
            hint: busy ? "Detener (Esc)" : "Recargar (Ctrl+R)"
            enabled: !!bar.web
            onClicked: busy ? bar.web.stop() : bar.web.failure ? bar.web.retry() : bar.web.reload()
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            visible: Settings.showHomeButton
            iconName: "home"; hint: "Inicio (Alt+Inicio)"
            onClicked: bar.browser.goHome()
        }
    }
    AddressBar {
        id: address
        browser: bar.browser
        readonly property real room: right.x - left.x - left.width - 20
        width: Math.min(room, 860)
        x: Math.max(left.x + left.width + 10, Math.min(right.x - width - 10, (bar.width - width) / 2))
        anchors.verticalCenter: parent.verticalCenter
        height: Settings.compact ? 30 : 34
    }
    Row {
        id: right
        anchors { right: parent.right; rightMargin: 8 }
        height: parent.height
        spacing: 2
        PrivateBadge { visible: bar.standalone && bar.browser.isPrivate; anchors.verticalCenter: parent.verticalCenter }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            visible: Settings.assistant && Assistant.available
            iconName: "zap"; hint: "Quickzap (Alt+Q)"
            checked: bar.browser.assistantOpen
            onClicked: bar.browser.toggleAssistant()
        }
        IconButton {
            id: extensionButton
            anchors.verticalCenter: parent.verticalCenter
            visible: Engine.extensions.count > 0 && !bar.browser.isPrivate
            iconName: "puzzle"; hint: "Extensiones"
            checked: extensions.opened
            onClicked: extensions.open()
        }
        IconButton {
            id: downloadButton
            anchors.verticalCenter: parent.verticalCenter
            visible: Downloads.count > 0
            iconName: "download"
            hint: Downloads.active ? "Descargando " + Downloads.active : "Descargas"
            iconColor: Downloads.active ? Theme.accentInk : Theme.textSoft
            onClicked: bar.toggleDownloads()
            Rectangle {
                visible: Downloads.active > 0
                anchors { bottom: parent.bottom; bottomMargin: 2; horizontalCenter: parent.horizontalCenter }
                width: 20; height: 3; radius: 1.5; color: Theme.line
                Rectangle { height: 3; radius: 1.5; color: Theme.accent; width: parent.width * (Downloads.progress < 0 ? 0.5 : Downloads.progress) }
            }
        }
        IconButton {
            id: menuButton
            anchors.verticalCenter: parent.verticalCenter
            iconName: "menu"; hint: "Menú (Alt+F)"
            checked: menu.opened
            onClicked: menu.open()
        }
        WindowButtons { browser: bar.browser; visible: bar.buttons && !bar.leftButtons; anchors.verticalCenter: parent.verticalCenter }
    }
    MainMenu { id: menu; browser: bar.browser; parent: menuButton; x: parent.width - width; y: parent.height + 6 }
    ExtensionsPanel { id: extensions; browser: bar.browser; parent: extensionButton; x: parent.width - width; y: parent.height + 6 }
    DownloadsPanel { id: downloads; browser: bar.browser; parent: downloadButton; x: parent.width - width; y: parent.height + 6 }
    Panel { // recorrido de la pestaña
        id: trail
        property bool backwards: true
        panelWidth: 320
        y: parent ? parent.height + 6 : 0
        function openFor(item, back) { if (!item.enabled) return; backwards = back; parent = item; open() }
        Repeater {
            model: trail.visible && bar.web ? (trail.backwards ? bar.web.history.backItems : bar.web.history.forwardItems) : null
            MenuEntry {
                required property var model
                visible: model.index < 12
                width: parent ? parent.width : 0
                text: model.title || String(model.url)
                onChosen: bar.web.goBackOrForward(model.offset)
            }
        }
    }
}
