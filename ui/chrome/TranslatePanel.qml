import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Traducción de la página: idiomas, progreso y la vuelta al original.
Panel {
    id: panel
    required property var browser
    readonly property var web: browser.web
    readonly property var now: web ? web.translation : null
    property string from: ""
    property string to: ""
    property int revision: 0
    readonly property bool ready: { revision; return from !== "" && to !== "" && Engine.translator.installed(from, to) }
    panelWidth: 320
    padding: 14
    spacingItems: 10
    onAboutToShow: {
        from = now ? now.from : web && Engine.translator.name(web.language) ? web.language : "en"
        to = now ? now.to : web ? web.translateTo : "es"
        if (from === to) to = from === "es" ? "en" : "es"
        revision++
    }
    component Language: Item {
        property string label
        property alias value: box.value
        signal picked(string value)
        width: parent ? parent.width : 0; height: 36
        Label { text: parent.label; anchors.verticalCenter: parent.verticalCenter }
        DropDown { id: box; width: 200; anchors { right: parent.right; verticalCenter: parent.verticalCenter } options: Engine.translator.languages; onPicked: v => parent.picked(v) }
    }
    Language { label: "Del"; value: panel.from; onPicked: v => panel.from = v }
    Language { label: "Al"; value: panel.to; onPicked: v => panel.to = v }
    Rectangle { // descarga del idioma
        visible: Engine.translator.progress >= 0
        width: parent.width; height: 4; radius: 2; color: Theme.hover
        Rectangle { height: 4; radius: 2; color: Theme.accent; width: parent.width * Math.max(0.03, Engine.translator.progress / 100) }
    }
    Label {
        width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 3; color: Theme.textSoft; font.pixelSize: Theme.fontS; lineHeight: 1.2
        text: Engine.translator.progress >= 0 ? "Descargando el idioma, " + Engine.translator.progress + " %. Es una sola vez."
            : panel.now ? panel.web.translating ? "Traduciendo…" : "Traducida del " + Engine.translator.name(panel.now.from).toLowerCase() + ". Lo que falta se traduce al desplazarte."
            : panel.ready ? "Se traduce en tu equipo, sin enviar el texto a nadie."
            : "Se traduce en tu equipo. La primera vez se descarga el idioma: unos " + (panel.from === "en" || panel.to === "en" ? 25 : 50) + " MB."
    }
    Row {
        spacing: 8
        PushButton {
            readonly property bool same: !!panel.now && panel.now.from === panel.from && panel.now.to === panel.to
            primary: true; visible: !same; enabled: panel.from !== panel.to && !!panel.web; text: "Traducir"
            onClicked: panel.web.translatePage(panel.from, panel.to)
        }
        PushButton { visible: !!panel.now; text: "Ver original"; onClicked: { panel.web.showOriginal(); panel.close() } }
    }
    Item {
        width: parent.width; height: 36
        visible: panel.from !== ""
        Label { text: "Siempre del " + Engine.translator.name(panel.from).toLowerCase(); anchors.verticalCenter: parent.verticalCenter }
        Toggle {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            text: "Traducir siempre este idioma"
            checked: Settings.translateAlways.indexOf(panel.from) >= 0
            onToggled: Settings.translateAlways = checked ? Settings.translateAlways.concat([panel.from]) : Settings.translateAlways.filter(l => l !== panel.from)
        }
    }
    MenuLine {}
    MenuEntry {
        width: parent.width; iconName: "external"; text: "Abrir en Google Traductor"
        visible: !!panel.web && /^https?:/.test(String(panel.web.url)) && !panel.browser.isPrivate
        onChosen: panel.browser.openTab("https://translate.google.com/translate?sl=auto&tl=" + panel.to + "&u=" + encodeURIComponent(String(panel.web.url)))
    }
    Label { visible: !panel.browser.isPrivate; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2; color: Theme.textDim; font.pixelSize: Theme.fontS; text: "Con Google, la dirección y el texto de la página pasan por sus servidores." }
}
