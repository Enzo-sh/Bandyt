import QtQuick
import Bandyt.Core
import Bandyt.Ui

// Lista de pestañas, arriba o al costado: arrastre, grupos y animaciones.
ListView {
    id: list
    required property var browser
    readonly property var tabs: browser.tabs
    readonly property bool upright: orientation === ListView.Vertical
    boundsBehavior: Flickable.StopAtBounds
    interactive: upright
    model: tabs
    currentIndex: tabs.currentIndex
    highlightFollowsCurrentItem: false
    onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
    component Slide: Transition { NumberAnimation { properties: "x,y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
    moveDisplaced: Slide {}
    move: Slide {}
    removeDisplaced: Slide {}

    // Las pestañas no miden todas lo mismo (fijadas, rótulos de grupo): se cambia de lugar
    // recién cuando, al hacerlo, la arrastrada queda debajo del puntero.
    function dragTo(index, position) {
        const over = upright ? itemAt(width / 2, position) : itemAt(position, height / 2)
        const me = itemAtIndex(index)
        if (!over || !me || over === me) return
        let target = over.index
        const start = upright ? over.y : over.x, size = upright ? over.height : over.width, mine = me.bodySize
        if (target > index ? position < start + size - mine : position > start + mine) return
        // Un grupo plegado se salta entero.
        if (over.groupCollapsed && target > index) target += over.groupSize - 1
        tabs.move(index, target)
    }
}
