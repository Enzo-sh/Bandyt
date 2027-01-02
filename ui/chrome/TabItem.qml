import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

// Una pestaña, tanto en la barra superior como en la lateral.
Item {
    id: tab
    required property var browser
    required property int index
    required property int tabId
    required property string title
    required property string icon
    required property url url
    required property bool loading
    required property bool pinned
    required property bool audible
    required property bool muted
    required property int life
    required property bool current
    required property int groupId
    required property string groupName
    required property string groupColor
    required property bool groupFirst
    required property bool groupCollapsed
    required property int groupSize
    required property int partner
    property bool vertical: false
    property bool thin: false          // lateral plegada
    property real lead: 0              // lugar del rótulo del grupo: ancho arriba, alto al costado
    property real bodySize: vertical ? height - lead : width - lead
    readonly property bool hiddenByGroup: groupCollapsed
    readonly property bool paired: partner !== 0 && partner === browser.tabs.currentId
    readonly property bool slim: (pinned && !vertical) || thin
    readonly property bool narrow: body.width < 86 && !vertical
    readonly property bool asleep: life === 2 || life === 3 || (life === 0 && !String(url).startsWith("bandyt:"))
    signal dragMoved(real position)

    Accessible.role: Accessible.PageTab
    Accessible.name: title
    Accessible.selected: current
    Accessible.onPressAction: browser.tabs.activate(tabId)

    GroupChip {
        visible: tab.groupFirst
        browser: tab.browser
        group: tab.groupId; name: tab.groupName; tone: tab.groupColor; collapsed: tab.groupCollapsed; size: tab.groupSize
        vertical: tab.vertical; thin: tab.thin
        x: tab.vertical ? 2 : 3
        y: tab.vertical ? 3 : (tab.height - height) / 2 + 2
        width: tab.vertical ? tab.width - 4 : tab.lead - 6
        height: tab.vertical ? tab.lead - 5 : 22
    }
    Item {
        id: body
        visible: !tab.hiddenByGroup
        x: tab.vertical ? 0 : tab.lead
        y: tab.vertical ? tab.lead : 0
        width: tab.vertical ? tab.width : tab.bodySize
        height: tab.vertical ? tab.bodySize : tab.height

        Rectangle { // las de un grupo llevan su color
            visible: tab.groupId !== 0 && (tab.vertical || !tab.current)
            color: tab.groupColor || "transparent"
            radius: 1
            x: tab.vertical ? 0 : 0; y: tab.vertical ? 5 : body.height - 2
            width: tab.vertical ? 2 : body.width; height: tab.vertical ? body.height - 10 : 2
        }
        // Activa: se funde con la barra de abajo, como una solapa.
        Rectangle {
            visible: tab.current && !tab.vertical
            anchors { fill: parent; topMargin: 6; leftMargin: 1; rightMargin: 1 }
            topLeftRadius: 10
            topRightRadius: 10
            color: tab.browser.panelColor
        }
        Repeater {
            model: tab.current && !tab.vertical ? 2 : 0
            Item { // pie curvo a cada lado
                required property int index
                width: 8; height: 8; clip: true
                y: body.height - 8
                x: index === 0 ? -7 : body.width - 1
                Canvas {
                    anchors.fill: parent
                    property color tone: tab.browser.panelColor
                    onToneChanged: requestPaint()
                    onPaint: {
                        const c = getContext("2d")
                        c.reset()
                        c.fillStyle = tone
                        c.beginPath()
                        if (parent.index === 0) { c.moveTo(8, 0); c.arc(0, 0, 8, 0, Math.PI / 2, false); c.lineTo(8, 8) }
                        else { c.moveTo(0, 0); c.lineTo(0, 8); c.lineTo(8, 8); c.arc(8, 0, 8, Math.PI / 2, Math.PI, false) }
                        c.closePath()
                        c.fill()
                    }
                }
            }
        }
        Rectangle {
            visible: tab.vertical ? tab.current || tab.paired || mouse.containsMouse : !tab.current && (tab.paired || mouse.containsMouse)
            anchors { fill: parent; topMargin: tab.vertical ? 1 : 7; bottomMargin: tab.vertical ? 1 : 3; leftMargin: 2; rightMargin: 2 }
            radius: 8
            color: tab.vertical && tab.current ? tab.browser.panelColor : Theme.hover
        }
        Rectangle { // separador entre inactivas
            visible: !tab.vertical && !tab.current && !mouse.containsMouse && tab.browser.tabs.currentIndex !== tab.index + 1
            anchors { right: parent.right; verticalCenter: parent.verticalCenter; verticalCenterOffset: 2 }
            width: 1; height: 16; color: Theme.line
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true // si no, la zona que mueve la ventana se queda con el arrastre
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
            property real pressAt: 0
            property bool moved: false
            onPressed: e => {
                pressAt = tab.vertical ? e.y : e.x
                moved = false
                if (e.button === Qt.LeftButton) tab.browser.tabs.activate(tab.tabId)
            }
            onPositionChanged: e => {
                if (!(pressedButtons & Qt.LeftButton)) return
                if (!moved && Math.abs((tab.vertical ? e.y : e.x) - pressAt) < 8) return
                moved = true
                const p = mapToItem(tab.parent, e.x, e.y)
                tab.dragMoved(tab.vertical ? p.y : p.x)
            }
            onClicked: e => {
                if (e.button === Qt.MiddleButton) tab.browser.closeTab(tab.tabId)
                else if (e.button === Qt.RightButton) tab.browser.showTabMenu(tab.tabId, tab)
            }
        }

        Timer { interval: 110; running: mouse.containsMouse && !tab.current; onTriggered: if (tab.asleep) tab.browser.warmTab(tab.tabId) } // una vez por visita del puntero
        Item {
            id: iconBox
            width: 16; height: 16
            x: tab.slim || (tab.narrow && !closer.visible) ? (body.width - 16) / 2 : 12
            visible: !(tab.narrow && closer.visible)
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: tab.vertical ? 0 : 2
            opacity: tab.asleep && !tab.current ? 0.45 : 1
            Image {
                anchors.centerIn: parent
                visible: String(tab.url).startsWith("bandyt:") && !tab.loading
                source: visible ? "qrc:/bandyt/logo/mark" + (Theme.dark ? "-dark" : "") + ".svg" : ""
                width: 20; height: 16; sourceSize: Qt.size(60, 48); fillMode: Image.PreserveAspectFit; mipmap: true
            }
            Favicon { visible: !tab.loading && !String(tab.url).startsWith("bandyt:"); source: tab.icon; label: Urls.prettyHost(tab.url) || tab.title }
            Loader { // el giro solo existe mientras carga
                anchors.fill: parent
                active: tab.loading && tab.visible
                sourceComponent: Image {
                    source: "image://icon/reload/" + Theme.accentInk.toString().slice(-6)
                    sourceSize: Qt.size(32, 32)
                    RotationAnimator on rotation { from: 0; to: 360; duration: 900; loops: Animation.Infinite; running: !Settings.reduceMotion }
                }
            }
        }
        Label {
            visible: !tab.slim && !tab.narrow
            anchors { left: iconBox.right; leftMargin: 9; right: sound.visible ? sound.left : closer.visible ? closer.left : parent.right; rightMargin: 6; verticalCenter: iconBox.verticalCenter }
            text: tab.title || Urls.prettyHost(tab.url) || "Cargando"
            color: tab.current ? Theme.text : Theme.textSoft
            opacity: tab.asleep && !tab.current ? 0.7 : 1
            font.pixelSize: Theme.fontS + 0.5
        }
        IconButton {
            id: sound
            visible: (tab.audible || tab.muted) && !tab.slim && !tab.narrow
            width: 22; height: 22; iconSize: 15; corner: 6
            anchors { right: closer.visible ? closer.left : parent.right; rightMargin: closer.visible ? 0 : 8; verticalCenter: iconBox.verticalCenter }
            iconName: tab.muted ? "mute" : "speaker"
            hint: tab.muted ? "Activar sonido" : "Silenciar"
            onClicked: tab.browser.muteTab(tab.tabId, !tab.muted)
        }
        IconButton {
            id: closer
            visible: !tab.slim && (tab.narrow ? tab.current : tab.current || mouse.containsMouse || hovered)
            width: 22; height: 22; iconSize: 14; corner: 6
            focusPolicy: Qt.NoFocus
            anchors { right: parent.right; rightMargin: tab.narrow ? (body.width - 22) / 2 : 7; verticalCenter: iconBox.verticalCenter }
            iconName: "close"
            hint: ""
            Accessible.name: "Cerrar pestaña"
            onClicked: tab.browser.closeTab(tab.tabId)
        }
        Hint {
            visible: mouse.containsMouse && !mouse.pressed && (!tab.vertical || tab.thin)
            delay: 800
            text: tab.title + (Urls.prettyHost(tab.url) ? "\n" + Urls.prettyHost(tab.url) : "") + (tab.asleep ? "\nSuspendida para ahorrar memoria" : "")
        }
    }
}
