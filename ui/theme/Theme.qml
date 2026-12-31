pragma Singleton
import QtQuick
import Bandyt.Core

// Colores, medidas y tiempos de toda la interfaz.
QtObject {
    id: theme
    readonly property bool dark: Settings.theme === "system"
        ? Qt.styleHints.colorScheme !== Qt.ColorScheme.Light : Settings.theme === "dark"

    // De atrás hacia adelante: marco, panel (pestaña activa y barra), superficie, elevado.
    readonly property color frame:    dark ? "#0B0D16" : "#DDE3EF"
    readonly property color panel:    dark ? "#1A1D2A" : "#F4F6FB"
    readonly property color page:     dark ? "#11131D" : "#FBFCFE"
    readonly property color field:    dark ? "#0F111A" : "#E6EBF4"
    readonly property color raised:   dark ? "#222638" : "#FFFFFF"
    readonly property color hover:    dark ? "#14FFFFFF" : "#0F0B1A3A"
    readonly property color pressed:  dark ? "#22FFFFFF" : "#1C0B1A3A"
    readonly property color line:     dark ? "#1CFFFFFF" : "#1C0B1A3A"

    readonly property color text:     dark ? "#F1F3FA" : "#10131F"
    readonly property color textSoft: dark ? "#A9AEC4" : "#4D5570"
    readonly property color textDim:  dark ? "#7E849C" : "#69718B"
    readonly property color accent:   Settings.accent
    readonly property color accentText: contrastOn(accent)
    // Acento legible como texto sobre el panel.
    readonly property color accentInk: dark ? Qt.lighter(accent, 1.25) : Qt.darker(accent, 1.25)
    readonly property color danger:   dark ? "#FF6B6B" : "#C62F3B"
    readonly property color warn:     dark ? "#FFC857" : "#8A5A00"
    readonly property color good:     dark ? "#4CCB7A" : "#17803D"

    readonly property color privateFrame: dark ? "#140F26" : "#D9D3EC"
    readonly property color privatePanel: dark ? "#231C3D" : "#F1EEFA"

    readonly property int radiusS: 7
    readonly property int radiusM: 10
    readonly property int radiusL: 14
    readonly property int fontS: 12
    readonly property int fontM: 13
    readonly property int fontL: 15
    readonly property int fontXL: 24

    readonly property int fast: Settings.reduceMotion ? 0 : 90
    readonly property int normal: Settings.reduceMotion ? 0 : 150

    readonly property var accents: [
        { value: "#1F7DFF", name: "Azul Bandyt" }, { value: "#19A7CE", name: "Cian" },
        { value: "#16A37B", name: "Verde" }, { value: "#8B6CF6", name: "Violeta" },
        { value: "#E5568C", name: "Rosa" }, { value: "#E0A21B", name: "Ámbar" }, { value: "#8C93A8", name: "Grafito" }
    ]

    function contrastOn(c) {
        const f = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        const l = 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
        return l > 0.32 ? "#0B0D16" : "#FFFFFF"
    }
    // Color estable para la inicial de un sitio sin icono.
    function tint(text) {
        let h = 0
        for (let i = 0; i < text.length; ++i) h = (h * 31 + text.charCodeAt(i)) % 360
        return Qt.hsla(h / 360, dark ? 0.38 : 0.45, dark ? 0.42 : 0.46, 1)
    }
}
