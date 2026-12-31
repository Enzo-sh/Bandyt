import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

PageShell {
    id: page
    readonly property var tabs: browser ? browser.tabs : null
    title: "Rendimiento"
    actions: [
        PushButton { text: "Suspender pestañas de fondo"; iconName: "moon"
            onClicked: { let n = 0; for (let i = 0; i < page.tabs.count; ++i) { const id = page.tabs.idAt(i); const life = page.tabs.get(id, "life"); if ((life === 1 || life === 2) && id !== page.tabs.currentId) { page.browser.contents[id].applyLife(3); ++n } } page.browser.toast(n ? "Suspendiendo " + n : "No hay pestañas de fondo para suspender") } }
    ]
    Timer { interval: 2000; repeat: true; triggeredOnStart: true; running: page.visible; onTriggered: Stats.refresh() }
    component Figure: Rectangle {
        property string value
        property string label
        width: (page.column - 24) / 3; height: 92
        radius: Theme.radiusL; color: Theme.panel; border.color: Theme.line
        Label { x: 18; y: 16; text: parent.value; font.pixelSize: 26; font.weight: Font.DemiBold; font.features: ({ "tnum": 1 }) }
        Label { x: 18; y: 54; text: parent.label; color: Theme.textSoft }
    }
    // En Linux las páginas nacen de un proceso auxiliar y conservan su nombre.
    function kindOf(p) {
        for (let i = 0; i < tabs.count; ++i)
            if (tabs.get(tabs.idAt(i), "pid") === p.pid) return "Página"
        return p.kind
    }
    function mb(v) { return v >= 1024 ? (v / 1024).toFixed(1) + " GB" : Math.round(v) + " MB" }
    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        Column {
            id: column
            width: page.column
            anchors.horizontalCenter: parent.horizontalCenter
            Row {
                spacing: 12
                Figure { value: page.mb(Stats.totalMb); label: "Memoria de Bandyt" }
                Figure { value: Stats.cpuPercent.toFixed(1) + " %"; label: "Procesador (100 % = un núcleo)" }
                Figure { value: page.mb(Stats.systemFreeMb); label: "Memoria libre de " + page.mb(Stats.systemTotalMb) }
            }
            Label { text: "Pestañas"; height: 54; topPadding: 16; font.weight: Font.DemiBold }
            Repeater {
                model: page.tabs
                Item {
                    id: row
                    required property int index
                    required property int tabId
                    required property string title
                    required property string icon
                    required property url url
                    required property int life
                    required property var pid
                    required property bool current
                    readonly property bool builtIn: String(url).startsWith("bandyt:")
                    width: column.width; height: 42
                    HoverHandler { id: hover }
                    Rectangle { anchors.fill: parent; radius: Theme.radiusS; color: hover.hovered ? Theme.hover : "transparent" }
                    TapHandler { onTapped: page.tabs.activate(row.tabId) }
                    Favicon { x: 12; anchors.verticalCenter: parent.verticalCenter; source: row.icon; symbol: row.builtIn ? "raccoon" : ""; label: Urls.prettyHost(row.url) }
                    Label { x: 42; height: parent.height; width: parent.width - 42 - 300; text: row.title || Urls.prettyHost(row.url) }
                    Label { anchors { right: parent.right; rightMargin: 170 } width: 120; height: parent.height
                        text: row.builtIn ? "Sin proceso" : ["Sin cargar", "Activa", "Congelada", "Suspendida"][row.life]
                        color: row.life === 1 ? Theme.good : Theme.textSoft }
                    Label { anchors { right: parent.right; rightMargin: 86 } width: 76; height: parent.height; horizontalAlignment: Text.AlignRight; font.features: ({ "tnum": 1 })
                        text: { Stats.totalMb; const m = row.life === 1 || row.life === 2 ? Stats.memoryOf(row.pid) : 0; return m ? page.mb(m) : "0 MB" } }
                    IconButton { anchors { right: parent.right; rightMargin: 42; verticalCenter: parent.verticalCenter } iconName: "moon"; hint: "Suspender"; enabled: !row.current && (row.life === 1 || row.life === 2); onClicked: page.browser.contents[row.tabId].applyLife(3) }
                    IconButton { anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } iconName: "close"; hint: "Cerrar pestaña"; onClicked: page.browser.closeTab(row.tabId) }
                }
            }
            Label { text: "Procesos"; height: 54; topPadding: 16; font.weight: Font.DemiBold }
            Repeater {
                model: Stats.processes
                Item {
                    id: proc
                    required property var modelData
                    width: column.width; height: 30
                    Label { x: 12; height: parent.height; text: page.kindOf(proc.modelData); color: Theme.textSoft }
                    Label { x: 160; height: parent.height; text: proc.modelData.pid; color: Theme.textDim; font.features: ({ "tnum": 1 }) }
                    Label { anchors { right: parent.right; rightMargin: 170 } height: parent.height; text: proc.modelData.cpu.toFixed(1) + " %"; color: Theme.textSoft; font.features: ({ "tnum": 1 }) }
                    Label { anchors { right: parent.right; rightMargin: 86 } height: parent.height; text: page.mb(proc.modelData.mb); font.features: ({ "tnum": 1 }) }
                }
            }
            Label { width: parent.width; topPadding: 14; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.25; color: Theme.textDim; font.pixelSize: Theme.fontS
                text: "Se cuenta la memoria privada de cada proceso, sin las bibliotecas compartidas. Las pestañas de un mismo sitio pueden usar un solo proceso; en ese caso muestran el mismo valor." }
        }
    }
}
