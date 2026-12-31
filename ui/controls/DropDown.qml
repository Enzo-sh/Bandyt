import QtQuick
import QtQuick.Templates as T
import Bandyt.Ui

// Lista desplegable: options = [{ value, text }]
T.ComboBox {
    id: control
    property var options: []
    property var value
    signal picked(var value)
    model: options
    textRole: "text"
    valueRole: "value"
    implicitWidth: 200
    implicitHeight: 34
    hoverEnabled: true
    currentIndex: options.findIndex(o => o.value === value)
    onActivated: i => picked(options[i].value)
    Accessible.role: Accessible.ComboBox
    background: Rectangle {
        radius: Theme.radiusS
        color: control.hovered ? Theme.hover : "transparent"
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? Theme.accent : Theme.line
    }
    contentItem: Label { leftPadding: 11; rightPadding: 30; text: control.displayText }
    indicator: Icon { name: "chevron-down"; size: 16; x: control.width - 25; anchors.verticalCenter: parent.verticalCenter }
    delegate: MenuEntry {
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : 0
        text: modelData.text
        iconName: control.currentIndex === index ? "check" : ""
        reserveIcon: true
        highlighted: control.highlightedIndex === index
    }
    popup: T.Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(list.contentHeight + 10, 320)
        padding: 5
        background: Rectangle { color: Theme.raised; radius: Theme.radiusM; border.color: Theme.line }
        contentItem: ListView {
            id: list
            clip: true
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
        }
    }
}
