import QtQuick
import Bandyt.Ui

Column {
    property string iconName
    property string text
    anchors.centerIn: parent
    anchors.verticalCenterOffset: -50
    spacing: 12
    Icon { name: parent.iconName; size: 34; color: Theme.textDim; anchors.horizontalCenter: parent.horizontalCenter }
    Label { text: parent.text; color: Theme.textSoft; wrapMode: Text.Wrap; width: 340; horizontalAlignment: Text.AlignHCenter; lineHeight: 1.25; maximumLineCount: 4 }
}
