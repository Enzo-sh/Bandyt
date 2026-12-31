import QtQuick
import Bandyt.Core
import Bandyt.Ui

Panel {
    id: panel
    required property var browser
    panelWidth: 380
    ListView {
        width: parent.width
        height: Math.min(contentHeight, 56 * 5)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.visible ? Downloads : null
        delegate: DownloadRow { width: ListView.view ? ListView.view.width : 0 }
    }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "download"; text: "Ver todas las descargas"; shortcutText: "Ctrl+J"; onChosen: panel.browser.openInternal("bandyt:descargas") }
}
