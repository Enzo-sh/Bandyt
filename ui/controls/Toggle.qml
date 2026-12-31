import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.Switch {
    id: control
    implicitWidth: 40
    implicitHeight: 24
    hoverEnabled: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.checked: checked
    indicator: Rectangle {
        width: 40; height: 24; radius: 12
        color: control.checked ? Theme.accent : Theme.dark ? "#3A3F55" : "#AEB6C9"
        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.text
        Rectangle {
            width: 18; height: 18; radius: 9; y: 3
            x: control.checked ? 19 : 3
            color: "#FFFFFF"
            Behavior on x { NumberAnimation { duration: Theme.fast } }
        }
    }
}
