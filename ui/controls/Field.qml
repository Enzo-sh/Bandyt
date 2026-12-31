import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.TextField {
    id: control
    property string iconName
    property bool invalid: false
    implicitHeight: 34
    implicitWidth: 240
    leftPadding: iconName ? 34 : 11
    rightPadding: 11
    color: Theme.text
    placeholderTextColor: Theme.textDim
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    selectByMouse: true
    verticalAlignment: TextInput.AlignVCenter
    font.family: "Onest"
    font.pixelSize: Theme.fontM
    Accessible.role: Accessible.EditableText
    Accessible.name: placeholderText
    background: Rectangle {
        radius: Theme.radiusS
        color: Theme.field
        border.width: control.activeFocus || control.invalid ? 2 : 1
        border.color: control.invalid ? Theme.danger : control.activeFocus ? Theme.accent : Theme.line
    }
    Icon { visible: control.iconName !== ""; name: control.iconName; size: 16; x: 11; anchors.verticalCenter: parent.verticalCenter; color: Theme.textDim }
    Label {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height
        visible: control.length === 0 && control.preeditText === ""
        text: control.placeholderText
        color: Theme.textDim
    }
}
