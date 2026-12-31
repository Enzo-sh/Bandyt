import QtQuick
import QtQuick.Window
import Bandyt.Ui

Image {
    property string name
    property color color: Theme.textSoft
    property real size: 18
    width: size
    height: size
    sourceSize: Qt.size(size * Screen.devicePixelRatio, size * Screen.devicePixelRatio)
    fillMode: Image.PreserveAspectFit
    source: name ? "image://icon/" + name + "/" + color.toString().slice(-6) : ""
}
