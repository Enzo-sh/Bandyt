import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Nombre, color y acciones de un grupo de pestañas.
Panel {
    id: menu
    required property var browser
    readonly property var tabs: browser.tabs
    property int group: 0
    property string tone
    panelWidth: 250
    function openFor(id, item) {
        const g = tabs.groups().find(x => x.id === id)
        if (!g) return
        group = id; tone = g.color; field.text = g.name
        parent = item; x = 0; y = item.height + 6
        open()
        field.forceActiveFocus(); field.selectAll()
    }
    function save() { tabs.setGroup(group, field.text, tone) }
    Field { id: field; width: parent.width; placeholderText: "Nombre del grupo"; onTextEdited: menu.save(); onAccepted: menu.close() }
    Row {
        spacing: 8; topPadding: 6; bottomPadding: 6; leftPadding: 4
        Repeater {
            model: ["#1F7DFF", "#16A37B", "#E0A21B", "#E5568C", "#8B6CF6", "#19A7CE", "#8C93A8"]
            Rectangle {
                required property string modelData
                width: 24; height: 24; radius: 12; color: modelData
                border { width: menu.tone === modelData ? 2 : 0; color: Theme.text }
                Accessible.role: Accessible.RadioButton
                Accessible.name: "Color " + modelData
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { menu.tone = parent.modelData; menu.save() } }
            }
        }
    }
    MenuLine {}
    MenuEntry { width: parent.width; iconName: "plus"; text: "Pestaña nueva en el grupo"; onChosen: { const id = menu.browser.openTab("bandyt:inicio"); menu.tabs.addToGroup(id, menu.group) } }
    MenuEntry { width: parent.width; visible: Settings.assistant && Assistant.available; iconName: "zap"; text: "Preguntarle a Quickzap por estas"
        onChosen: { const ids = menu.browser.webTabs().filter(id => menu.tabs.get(id, "groupId") === menu.group); ids.length ? menu.browser.askAboutTabs(ids, "") : menu.browser.toast("El grupo no tiene páginas abiertas") } }
    MenuEntry { width: parent.width; iconName: "layers"; text: "Deshacer el grupo"; onChosen: menu.tabs.dissolveGroup(menu.group) }
    MenuEntry { width: parent.width; iconName: "close"; text: "Cerrar sus pestañas"; onChosen: menu.tabs.closeGroup(menu.group) }
}
