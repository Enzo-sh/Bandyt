pragma Singleton
import QtQuick

// Menú abierto en este momento; elegir una opción lo cierra.
QtObject {
    property var open: null
    function closeAll() { if (open) open.close() }
}
