import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

// Superficie flotante de menús, avisos y paneles. La sombra son tres bordes
// translúcidos: evita un desenfoque en la GPU.
T.Popup {
    id: control
    property real panelWidth: 264
    default property alias items: column.data
    property alias spacingItems: column.spacing
    padding: 6
    margins: 8
    width: panelWidth
    height: Math.min(column.implicitHeight + topPadding + bottomPadding, parent && parent.Window.window ? parent.Window.window.height - 20 : 9999)
    focus: true
    onAboutToShow: MenuState.open = control
    onClosed: if (MenuState.open === control) MenuState.open = null
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
    background: Item {
        Repeater {
            model: 3
            Rectangle { required property int index; anchors.fill: parent; anchors.margins: -(index + 1); anchors.topMargin: -index; radius: Theme.radiusM + index + 1; color: "transparent"; border.width: 1; border.color: Qt.rgba(0, 0, 0, 0.16 - index * 0.045) }
        }
        Rectangle { anchors.fill: parent; radius: Theme.radiusM; color: Theme.raised; border.color: Theme.line }
    }
    contentItem: Flickable {
        clip: contentHeight > height
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        Column { id: column; width: parent.width }
    }
}
