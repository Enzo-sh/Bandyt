import QtQuick
import QtWebEngine
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: panel
    required property var browser
    property url popup: ""
    readonly property bool showing: String(popup) !== ""
    panelWidth: showing ? Math.max(200, Math.min(800, page.item ? page.item.contentsSize.width + 12 : 320)) : 280
    onClosed: popup = ""
    Repeater {
        model: panel.visible && !panel.showing ? Engine.extensions : null
        MenuEntry {
            required property string name
            required property url popupUrl
            required property bool active
            width: parent ? parent.width : 0
            iconName: "puzzle"; text: name
            enabled: active && String(popupUrl) !== ""
            onClicked: { panel.popup = popupUrl; panel.open() }
        }
    }
    MenuLine { visible: !panel.showing }
    MenuEntry { width: parent.width; visible: !panel.showing; iconName: "settings"; text: "Administrar extensiones"; onChosen: panel.browser.openInternal("bandyt:extensiones") }
    Loader { // la ventanita de la extensión existe solo mientras está a la vista
        id: page
        active: panel.showing
        width: parent.width
        height: active && item ? Math.max(60, Math.min(560, item.contentsSize.height)) : 0
        sourceComponent: WebEngineView {
            profile: Engine.profile
            url: panel.popup
            onNewWindowRequested: request => { panel.browser.openTab(request.requestedUrl); panel.close() }
            onWindowCloseRequested: panel.close()
        }
    }
}
