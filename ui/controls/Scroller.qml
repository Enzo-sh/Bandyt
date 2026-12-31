import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.ScrollBar {
    id: control
    implicitWidth: 10
    padding: 2
    minimumSize: 0.08
    visible: size < 1
    contentItem: Rectangle { radius: 3; color: control.pressed ? Theme.textDim : control.hovered ? Theme.textDim : Theme.line }
}
