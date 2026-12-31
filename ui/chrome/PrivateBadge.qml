import QtQuick
import Bandyt.Ui

Rectangle {
    width: row.width + 18
    height: 24
    radius: 12
    color: Theme.dark ? "#3A2F63" : "#CFC5EE"
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5
        Icon { name: "mask"; size: 15; color: Theme.text; anchors.verticalCenter: parent.verticalCenter }
        Label { text: "Privada"; font.pixelSize: Theme.fontS; anchors.verticalCenter: parent.verticalCenter }
    }
}
