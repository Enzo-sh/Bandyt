import QtQuick

Item {
    id: frame
    required property var target
    component Edge: MouseArea {
        property int edges
        hoverEnabled: false
        onPressed: frame.target.startSystemResize(edges)
    }
    Edge { edges: Qt.TopEdge; height: 3; anchors { top: parent.top; left: parent.left; right: parent.right } cursorShape: Qt.SizeVerCursor }
    Edge { edges: Qt.BottomEdge; height: 4; anchors { bottom: parent.bottom; left: parent.left; right: parent.right } cursorShape: Qt.SizeVerCursor }
    Edge { edges: Qt.LeftEdge; width: 4; anchors { top: parent.top; bottom: parent.bottom; left: parent.left } cursorShape: Qt.SizeHorCursor }
    Edge { edges: Qt.RightEdge; width: 4; anchors { top: parent.top; bottom: parent.bottom; right: parent.right } cursorShape: Qt.SizeHorCursor }
    Edge { edges: Qt.TopEdge | Qt.LeftEdge; width: 9; height: 9; cursorShape: Qt.SizeFDiagCursor }
    Edge { edges: Qt.TopEdge | Qt.RightEdge; width: 9; height: 9; anchors.right: parent.right; cursorShape: Qt.SizeBDiagCursor }
    Edge { edges: Qt.BottomEdge | Qt.LeftEdge; width: 11; height: 11; anchors.bottom: parent.bottom; cursorShape: Qt.SizeBDiagCursor }
    Edge { edges: Qt.BottomEdge | Qt.RightEdge; width: 11; height: 11; anchors { right: parent.right; bottom: parent.bottom } cursorShape: Qt.SizeFDiagCursor }
}
