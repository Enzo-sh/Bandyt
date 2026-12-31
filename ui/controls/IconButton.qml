import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.AbstractButton {
    id: control
    property string iconName
    property real iconSize: 18
    property color iconColor: control.checked ? Theme.accentInk : Theme.textSoft
    property string hint: text
    property real corner: Theme.radiusS
    implicitWidth: 32
    implicitHeight: 32
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.35
    Accessible.role: Accessible.Button
    Accessible.name: hint
    background: Rectangle {
        radius: control.corner
        color: control.down ? Theme.pressed : control.hovered ? Theme.hover : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
    contentItem: Item {
        Icon { anchors.centerIn: parent; name: control.iconName; size: control.iconSize; color: control.iconColor }
    }
    Hint { text: control.hint; visible: control.hovered && !control.down && text !== "" && MenuState.open === null }
}
