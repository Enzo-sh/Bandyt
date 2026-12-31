import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.Button {
    id: control
    property string iconName
    property bool primary: false
    property bool danger: false
    readonly property color ink: primary ? Theme.accentText : danger ? Theme.danger : Theme.text
    implicitHeight: 34
    implicitWidth: row.implicitWidth + 28
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.45
    Accessible.role: Accessible.Button
    Accessible.name: text
    Keys.onReturnPressed: clicked()
    background: Rectangle {
        radius: Theme.radiusS
        color: control.primary ? (control.down ? Qt.darker(Theme.accent, 1.2) : control.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
                               : control.down ? Theme.pressed : control.hovered ? Theme.hover : "transparent"
        border.width: control.visualFocus ? 2 : control.primary ? 0 : 1
        border.color: control.visualFocus ? (control.primary ? Theme.text : Theme.accent) : Theme.line
    }
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 7
            Icon { visible: control.iconName !== ""; name: control.iconName; size: 16; color: control.ink; anchors.verticalCenter: parent.verticalCenter }
            Label { text: control.text; color: control.ink; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
