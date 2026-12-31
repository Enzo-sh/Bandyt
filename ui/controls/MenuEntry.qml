import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.AbstractButton {
    id: control
    property string iconName
    property string shortcutText
    property bool reserveIcon: false
    property bool highlighted: false
    property bool danger: false
    // Los menús se cierran solos al elegir.
    signal chosen()
    implicitHeight: visible ? 32 : 0
    implicitWidth: 240
    height: implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.MenuItem
    Accessible.name: text
    onClicked: { MenuState.closeAll(); chosen() }
    background: Rectangle { radius: Theme.radiusS; color: control.hovered || control.highlighted || control.visualFocus ? Theme.hover : "transparent" }
    contentItem: Item {
        Icon { visible: control.iconName !== ""; name: control.iconName; size: 17; x: 9; anchors.verticalCenter: parent.verticalCenter; color: control.danger ? Theme.danger : Theme.textSoft }
        Label {
            x: control.iconName || control.reserveIcon ? 36 : 12
            width: parent.width - x - (keys.visible ? keys.implicitWidth + 22 : 10)
            height: parent.height
            text: control.text
            color: control.danger ? Theme.danger : Theme.text
        }
        Label { id: keys; visible: text !== ""; text: control.shortcutText; font.pixelSize: Theme.fontS; color: Theme.textDim; anchors { right: parent.right; rightMargin: 11; verticalCenter: parent.verticalCenter } }
    }
}
