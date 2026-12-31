import QtQuick
import QtQuick.Window
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

Row {
    id: control
    required property var browser
    property bool lights: Settings.macButtons
    // El rojo queda del lado del borde y el verde en el medio: a la derecha se ve amarillo, verde, rojo.
    layoutDirection: lights && Settings.windowButtons === "right" ? Qt.RightToLeft : Qt.LeftToRight
    spacing: lights ? 8 : 0
    rightPadding: lights && Settings.windowButtons === "right" ? 12 : 0
    HoverHandler { id: hover }
    component Light: T.AbstractButton {
        id: light
        property color tone
        property string glyph
        width: 14; height: 14
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        Accessible.role: Accessible.Button
        Accessible.name: text
        background: Rectangle { radius: 7; color: !control.browser.active && !hover.hovered ? Theme.textDim : light.down ? Qt.darker(light.tone, 1.25) : light.tone; opacity: control.browser.active || hover.hovered ? 1 : 0.5 }
        contentItem: Item { Icon { anchors.centerIn: parent; size: 12; name: light.glyph; color: "#0B0D16"; visible: hover.hovered; opacity: 0.75 } }
    }
    Light { visible: control.lights; tone: "#FF605C"; glyph: "close"; text: "Cerrar"; onClicked: control.browser.close() }
    Light { visible: control.lights; tone: "#45C35C"; glyph: "plus"; text: "Maximizar"; onClicked: control.browser.toggleMaximized() }
    Light { visible: control.lights; tone: "#FFB02E"; glyph: "minimize"; text: "Minimizar"; onClicked: control.browser.showMinimized() }
    IconButton { visible: !control.lights; width: 40; height: 30; iconName: "minimize"; hint: "Minimizar"; onClicked: control.browser.showMinimized() }
    IconButton { visible: !control.lights; width: 40; height: 30; iconSize: 16; iconName: control.browser.visibility === Window.Maximized ? "restore" : "maximize"; hint: "Maximizar"; onClicked: control.browser.toggleMaximized() }
    IconButton { visible: !control.lights; width: 40; height: 30; iconName: "close"; hint: "Cerrar"; iconColor: hovered ? Theme.danger : Theme.textSoft; onClicked: control.browser.close() }
}
