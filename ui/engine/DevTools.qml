import QtQuick
import QtQuick.Window
import QtWebEngine
import Bandyt.Ui

Window {
    id: tools
    required property var inspected
    width: 1000
    height: 680
    visible: true
    color: Theme.page
    title: "Herramientas de desarrollo"
    onClosing: { if (inspected) inspected.devTools = null; destroy(10) }
    WebEngineView {
        anchors.fill: parent
        profile: tools.inspected.profile
        inspectedView: tools.inspected
        onWindowCloseRequested: tools.close()
    }
}
