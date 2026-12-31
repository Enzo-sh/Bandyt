import QtQuick
import Bandyt.Ui

// Icono de un sitio; si no hay, su inicial sobre un color estable.
Item {
    id: control
    property string source
    property string label
    property real size: 16
    property string symbol // icono propio para páginas internas
    implicitWidth: size
    implicitHeight: size
    Image {
        id: picture
        anchors.fill: parent
        source: control.symbol ? "" : control.source
        sourceSize: Qt.size(32, 32)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        mipmap: true
    }
    Icon { visible: control.symbol !== ""; name: control.symbol; size: control.size; anchors.centerIn: parent }
    Rectangle {
        anchors.fill: parent
        visible: !control.symbol && picture.status !== Image.Ready
        radius: control.size * 0.28
        color: Theme.tint(control.label)
        Label { anchors.centerIn: parent; text: (control.label[0] || "?").toUpperCase(); color: "#FFFFFF"; font.pixelSize: control.size * 0.6; font.weight: Font.DemiBold }
    }
}
