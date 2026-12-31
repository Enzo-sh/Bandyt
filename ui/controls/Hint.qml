import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

T.ToolTip {
    id: tip
    delay: 600
    timeout: 6000
    padding: 6
    leftPadding: 9
    rightPadding: 9
    margins: 6
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? parent.height + 6 : 0
    implicitWidth: Math.min(340, body.implicitWidth + leftPadding + rightPadding)
    implicitHeight: body.implicitHeight + topPadding + bottomPadding
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
    background: Rectangle { color: Theme.raised; radius: Theme.radiusS; border.color: Theme.line }
    contentItem: Label {
        id: body
        text: tip.text
        font.pixelSize: Theme.fontS
        wrapMode: Text.Wrap
        maximumLineCount: 4
    }
}
