import QtQuick
import Bandyt.Ui

Rectangle {
    property var browser: null
    color: Theme.page
    EmptyNote { iconName: "warning"; text: "Bandyt no tiene ninguna página con esa dirección." }
}
