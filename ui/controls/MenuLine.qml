import QtQuick
import Bandyt.Ui

Item {
    implicitHeight: 11
    implicitWidth: 10
    width: parent ? parent.width : 0
    Rectangle { x: 6; width: parent.width - 12; height: 1; y: 5; color: Theme.line }
}
