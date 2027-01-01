import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Rótulo de un grupo de pestañas. Un clic lo pliega; clic derecho, sus opciones.
Rectangle {
    id: chip
    required property var browser
    property int group: 0
    property string name
    property string tone
    property bool collapsed: false
    property int size: 0
    property bool vertical: false
    property bool thin: false
    readonly property color ink: Theme.contrastOn(color)
    color: tone || "transparent"
    radius: 7
    opacity: area.containsMouse ? 0.88 : 1
    Accessible.role: Accessible.Button
    Accessible.name: "Grupo " + (name || "sin nombre") + (collapsed ? ", plegado" : "")
    Accessible.onPressAction: browser.tabs.setCollapsed(group, !collapsed)
    Label {
        anchors { fill: parent; leftMargin: chip.thin ? 0 : 8; rightMargin: chip.thin ? 0 : 8 }
        horizontalAlignment: chip.vertical && !chip.thin ? Text.AlignLeft : Text.AlignHCenter
        text: chip.thin ? (chip.name ? chip.name[0].toUpperCase() : chip.size) : (chip.name || (chip.collapsed ? "" : "•")) + (chip.collapsed ? (chip.name ? " · " : "") + chip.size : "")
        color: chip.ink
        font.pixelSize: Theme.fontS
        font.weight: Font.DemiBold
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: e => e.button === Qt.RightButton ? chip.browser.showGroupMenu(chip.group, chip) : chip.browser.tabs.setCollapsed(chip.group, !chip.collapsed)
    }
}
