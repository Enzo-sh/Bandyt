import QtQuick
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: page
    property var browser: null
    readonly property bool secret: browser !== null && browser.isPrivate
    readonly property string backdrop: secret ? "plain" : Settings.startBackground
    readonly property bool photo: backdrop === "image" && picture.status === Image.Ready
    readonly property color ink: photo ? "#FFFFFF" : Theme.text
    color: secret ? browser.frameColor : Theme.page
    focus: true
    onVisibleChanged: if (visible) Tiles.refresh()

    Image {
        id: picture
        anchors.fill: parent
        source: page.backdrop === "brand" ? "qrc:/bandyt/art/" + (Theme.dark ? "noche" : "dia") + ".svg"
              : page.backdrop === "image" ? Settings.startImage : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        sourceSize: page.backdrop === "image" ? Qt.size(1920, 0) : Qt.size(1600, 900)
        cache: false
    }
    Rectangle { anchors.fill: parent; visible: page.photo; color: "#73080A12" }
    MouseArea { anchors.fill: parent; onClicked: page.forceActiveFocus() }

    Column {
        id: center
        width: Math.min(parent.width - 48, 640)
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(28, page.height * 0.17)
        spacing: 26

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 18
            Image {
                source: "qrc:/bandyt/logo/mark" + (Theme.dark || page.photo ? "-dark" : "") + ".svg"
                width: 128; height: 106; sourceSize: Qt.size(256, 212); fillMode: Image.PreserveAspectFit
                anchors.verticalCenter: parent.verticalCenter
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                Image { source: "image://icon/wordmark/" + page.ink.toString().slice(-6); width: 212; height: 57; sourceSize: Qt.size(424, 114); fillMode: Image.PreserveAspectFit; horizontalAlignment: Image.AlignLeft; Accessible.name: "Bandyt" }
                Image { visible: !page.secret; source: "image://icon/tagline/" + (page.photo ? "D7DBEA" : Theme.textSoft.toString().slice(-6)); width: 172; height: 12; sourceSize: Qt.size(344, 24); fillMode: Image.PreserveAspectFit; horizontalAlignment: Image.AlignLeft; Accessible.name: "Navega más, con menos" }
                Label { visible: page.secret; text: "Ventana privada"; color: page.photo ? "#FFFFFF" : Theme.textSoft }
            }
        }
        // Abre la barra de direcciones: hay un solo lugar donde se escribe.
        T.AbstractButton {
            id: search
            width: parent.width; height: 50
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.Button
            Accessible.name: "Buscar o escribir una dirección"
            onClicked: page.browser.focusAddress()
            background: Rectangle { radius: 14; color: search.hovered ? Qt.tint(Theme.raised, Theme.hover) : Theme.raised; border.width: search.visualFocus ? 2 : 1; border.color: search.visualFocus ? Theme.accent : Theme.line }
            contentItem: Item {
                Icon { x: 17; name: "search"; size: 19; anchors.verticalCenter: parent.verticalCenter; color: Theme.accentInk }
                Label { x: 48; height: parent.height; text: "Buscá con " + (Settings.searchEngine, Settings.customSearch, Urls.engineName()) + " o escribí una dirección"; color: Theme.textSoft; font.pixelSize: Theme.fontL }
            }
        }
        Label {
            visible: page.secret
            width: parent.width
            wrapMode: Text.Wrap; maximumLineCount: 6; lineHeight: 1.3; horizontalAlignment: Text.AlignHCenter
            color: page.photo ? "#FFFFFF" : Theme.textSoft
            text: "Al cerrar esta ventana se borran las cookies y los datos de los sitios, y nada queda en el historial. Los archivos que descargues sí se conservan. Tu proveedor de internet y los sitios todavía pueden ver tu actividad."
        }
        Grid {
            id: grid
            visible: Settings.startTiles && !page.secret
            anchors.horizontalCenter: parent.horizontalCenter
            columns: Math.min(4, Math.floor((center.width + 12) / 142))
            spacing: 12
            Repeater {
                model: grid.visible ? Tiles : null
                T.AbstractButton {
                    id: tile
                    required property var tileId
                    required property string title
                    required property string url
                    required property string iconSource
                    required property bool pinned
                    width: 142; height: 88
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    Accessible.role: Accessible.Link
                    Accessible.name: title
                    onClicked: page.browser.navigate(url)
                    background: Rectangle { radius: Theme.radiusL; color: tile.hovered ? Theme.raised : Qt.rgba(Theme.raised.r, Theme.raised.g, Theme.raised.b, 0.62); border.width: tile.visualFocus ? 2 : 1; border.color: tile.visualFocus ? Theme.accent : Theme.line }
                    contentItem: Item {
                        Favicon { size: 26; y: 18; anchors.horizontalCenter: parent.horizontalCenter; source: tile.iconSource; label: Urls.prettyHost(tile.url) || tile.title }
                        Label { x: 8; width: parent.width - 16; y: 54; text: tile.title; horizontalAlignment: Text.AlignHCenter; font.pixelSize: Theme.fontS }
                        IconButton {
                            visible: tile.hovered || hovered
                            anchors { right: parent.right; top: parent.top; margins: 4 }
                            width: 24; height: 24; iconSize: 14
                            iconName: tile.pinned ? "edit" : "pin"
                            hint: tile.pinned ? "Editar" : "Fijar acá"
                            onClicked: tile.pinned ? editor.openFor(tile.tileId, tile.title, tile.url) : Tiles.add(tile.title, tile.url)
                        }
                    }
                    TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.browser.openTab(tile.url, { background: true }) }
                }
            }
        }
        Row {
            visible: grid.visible
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8
            PushButton { text: "Agregar acceso"; iconName: "plus"; onClicked: editor.openFor(0, "", "") }
            PushButton { text: "Personalizar"; iconName: "palette"; onClicked: page.browser.openInternal("bandyt:ajustes/inicio") }
        }
    }
    Label {
        id: clock
        visible: Settings.startClock
        anchors { right: parent.right; bottom: parent.bottom; margins: 22 }
        color: page.photo ? "#FFFFFF" : Theme.textSoft
        font.pixelSize: 30
        font.weight: Font.Medium
        function tick() {
            const now = new Date()
            text = Qt.formatTime(now, "HH:mm")
            minute.interval = 60000 - now.getSeconds() * 1000 - now.getMilliseconds() + 50
            minute.restart()
        }
        Timer { id: minute; onTriggered: clock.tick() } // un despertar por minuto
        Component.onCompleted: tick()
    }
    Card {
        id: editor
        property var tileId: 0
        function openFor(id, title, url) { tileId = id; name.text = title; address.text = url; address.invalid = false; open(); (url ? name : address).forceActiveFocus() }
        title: tileId ? "Editar acceso" : "Agregar acceso"
        acceptText: "Guardar"
        acceptEnabled: String(Urls.asAddress(address.text)) !== ""
        onAccepted: tileId ? Tiles.edit(tileId, name.text, address.text) : Tiles.add(name.text, address.text)
        Field { id: address; width: parent.width; placeholderText: "Dirección, por ejemplo wikipedia.org"; onAccepted: editor.accept() }
        Field { id: name; width: parent.width; placeholderText: "Nombre (opcional)"; onAccepted: editor.accept() }
        PushButton { visible: editor.tileId > 0; text: "Quitar de inicio"; danger: true; onClicked: { Tiles.remove(editor.tileId); editor.close() } }
    }
}
