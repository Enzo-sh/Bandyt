import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

// Marco común de las páginas con lista: título, buscador y acciones.
Rectangle {
    id: shell
    property var browser: null
    property string title
    property string searchHint
    property alias query: search.text
    property alias actions: actionRow.data
    default property alias body: area.data
    readonly property real column: Math.min(width - 48, 860)
    color: Theme.page
    focus: true
    Item {
        id: head
        width: shell.column; height: 96
        anchors.horizontalCenter: parent.horizontalCenter
        Label { id: heading; text: shell.title; font.pixelSize: Theme.fontXL; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
        Row {
            id: actionRow
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
        }
        Field {
            id: search
            visible: shell.searchHint !== ""
            iconName: "search"; placeholderText: shell.searchHint
            anchors { left: heading.right; leftMargin: 24; right: actionRow.left; rightMargin: 14; verticalCenter: parent.verticalCenter }
            Component.onCompleted: if (visible) forceActiveFocus()
        }
    }
    Item { id: area; anchors { top: head.bottom; bottom: parent.bottom; left: parent.left; right: parent.right } }
}
