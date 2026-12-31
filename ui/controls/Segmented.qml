import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

// Opciones cortas y excluyentes: [{ value, text }]
Rectangle {
    id: control
    property var options: []
    property var value
    signal picked(var value)
    implicitWidth: row.width + 6
    implicitHeight: 34
    radius: Theme.radiusS
    color: Theme.field
    Row {
        id: row
        x: 3; y: 3
        Repeater {
            model: control.options
            T.AbstractButton {
                id: option
                required property var modelData
                readonly property bool on: control.value === modelData.value
                width: caption.implicitWidth + 24
                height: 28
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.text
                Accessible.checked: on
                onClicked: control.picked(modelData.value)
                background: Rectangle {
                    radius: 5
                    color: option.on ? Theme.raised : option.hovered ? Theme.hover : "transparent"
                    border.width: option.visualFocus ? 2 : option.on ? 1 : 0
                    border.color: option.visualFocus ? Theme.accent : Theme.line
                }
                contentItem: Label { id: caption; text: option.modelData.text; horizontalAlignment: Text.AlignHCenter; color: option.on ? Theme.text : Theme.textSoft; font.weight: option.on ? Font.Medium : Font.Normal }
            }
        }
    }
}
