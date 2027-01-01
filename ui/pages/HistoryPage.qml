import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    title: "Historial"
    searchHint: Settings.indexPages ? "Buscar por lo que decía la página, el título o la dirección" : "Buscar por título o dirección"
    actions: PushButton { text: "Borrar datos"; iconName: "trash"; onClicked: clear.open() }
    ListView {
        id: list
        width: page.column
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        model: HistoryModel { id: history; Component.onCompleted: reload() }
        Timer { id: wait; interval: 150; onTriggered: history.query = page.query }
        Connections { target: page; function onQueryChanged() { wait.restart() } }
        T.ScrollBar.vertical: Scroller { parent: list.parent; height: list.height; anchors.right: parent.right }
        section.property: "day"
        section.delegate: Label { required property string section; text: section; height: 44; topPadding: 12; font.weight: Font.DemiBold }
        delegate: Item {
            id: row
            required property int index
            required property string title
            required property string url
            required property string host
            required property string iconSource
            required property string time
            required property string excerpt
            readonly property int line: 40
            width: page.column; height: excerpt ? 62 : line
            HoverHandler { id: hover }
            Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: hover.hovered ? Theme.hover : "transparent" }
            TapHandler { onTapped: page.browser.navigate(row.url) }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.browser.openTab(row.url, { background: true }) }
            Label { x: 10; width: 42; height: row.line; text: row.time; color: Theme.textDim; font.pixelSize: Theme.fontS }
            Favicon { x: 60; y: (row.line - height) / 2; source: row.iconSource; label: row.host }
            Label { id: name; x: 88; height: row.line; width: Math.min(implicitWidth, parent.width * 0.6); text: row.title }
            Label { visible: row.excerpt !== ""; x: 88; y: 33; width: parent.width - 134; height: 22; text: row.excerpt; textFormat: Text.StyledText; color: Theme.textSoft; font.pixelSize: Theme.fontS }
            Label { height: row.line; anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 46 } text: row.host; color: Theme.textDim }
            IconButton { visible: hover.hovered; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } width: 28; height: 28; iconSize: 15; iconName: "close"; hint: "Quitar del historial"; onClicked: history.remove(row.index) }
        }
        EmptyNote { visible: list.count === 0; iconName: "history"; text: page.query ? "Nada coincide con “" + page.query + "”." + (Settings.indexPages ? " El texto se guarda desde que usás la 1.8, en las páginas que mirás unos segundos." : "") : Settings.rememberHistory ? "Las páginas que visites van a aparecer acá." : "El historial está desactivado en Ajustes, Privacidad." }
    }
    ClearData { id: clear; browser: page.browser }
}
