import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: bar
    required property var browser
    color: browser.sideTabs ? "transparent" : browser.panelColor
    component Chip: T.AbstractButton {
        id: chip
        property string iconSource
        property string symbol
        property string host
        width: Math.min(170, name.implicitWidth + 40)
        height: 26
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.Button
        Accessible.name: text
        background: Rectangle { radius: 6; color: chip.hovered ? Theme.hover : "transparent"; border.width: chip.visualFocus ? 2 : 0; border.color: Theme.accent }
        contentItem: Item {
            Favicon { x: 8; anchors.verticalCenter: parent.verticalCenter; source: chip.iconSource; symbol: chip.symbol; label: chip.host }
            Label { id: name; x: 30; width: parent.width - 36; height: parent.height; text: chip.text; font.pixelSize: Theme.fontS; color: Theme.textSoft }
        }
    }
    Loader { // si está oculta no consulta la base
        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
        active: bar.visible
        sourceComponent: ListView {
            id: list
            orientation: ListView.Horizontal
            spacing: 2
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: BookmarkModel {}
            delegate: Chip {
                required iconSource
                required property string title
                required property string url
                y: 3
                text: title
                host: Urls.prettyHost(url)
                onClicked: bar.browser.navigate(url)
                TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: bar.browser.openTab(parent.url, { background: true }) }
            }
            footer: Row {
                Repeater {
                    model: { Bookmarks.revision; return Bookmarks.folders() }
                    Chip {
                        required property string modelData
                        y: 3; text: modelData; symbol: "folder"
                        onClicked: { folderMenu.folder = modelData; folderMenu.parent = this; folderMenu.open() }
                    }
                }
            }
            Label { visible: list.count === 0 && Bookmarks.folders().length === 0; x: 6; height: parent.height; color: Theme.textDim; font.pixelSize: Theme.fontS; text: "Los marcadores que guardes con Ctrl+D aparecen acá." }
        }
    }
    Panel {
        id: folderMenu
        property string folder
        panelWidth: 280
        y: 32
        Repeater {
            model: BookmarkModel { folder: folderMenu.folder }
            MenuEntry { required property string title; required property string url; width: parent ? parent.width : 0; text: title; onChosen: bar.browser.navigate(url) }
        }
    }
}
