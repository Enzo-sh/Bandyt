import QtQuick

// Zona vacía del marco: mueve la ventana, y con doble clic la maximiza.
Item {
    id: zone
    required property var browser
    DragHandler { target: null; enabled: !zone.browser.framed; onActiveChanged: if (active) zone.browser.startSystemMove() }
    TapHandler { gesturePolicy: TapHandler.DragThreshold; onDoubleTapped: if (!zone.browser.framed) zone.browser.toggleMaximized() }
}
