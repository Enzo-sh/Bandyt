import QtQuick
import Bandyt.Core
import Bandyt.Ui

Item {
    id: keys
    required property var browser
    required property var navBar
    readonly property var tabs: browser.tabs
    readonly property var web: browser.web
    component Key: Shortcut { context: Qt.WindowShortcut; onActivatedAmbiguously: activated() }

    Key { sequences: ["Ctrl+T"]; onActivated: keys.browser.newTab() }
    Key { sequences: ["Ctrl+W", "Ctrl+F4"]; onActivated: keys.browser.closeTab(keys.tabs.currentId) }
    Key { sequences: ["Ctrl+Shift+T"]; onActivated: keys.tabs.reopenClosed() }
    Key { sequences: ["Ctrl+Tab", "Ctrl+PgDown"]; onActivated: keys.tabs.step(1) }
    Key { sequences: ["Ctrl+Shift+Tab", "Ctrl+Shift+Backtab", "Ctrl+PgUp"]; onActivated: keys.tabs.step(-1) }
    Key { sequences: ["Ctrl+Shift+PgDown"]; onActivated: keys.tabs.move(keys.tabs.currentIndex, keys.tabs.currentIndex + 1) }
    Key { sequences: ["Ctrl+Shift+PgUp"]; onActivated: keys.tabs.move(keys.tabs.currentIndex, keys.tabs.currentIndex - 1) }
    Key { sequences: ["F9"]; enabled: !!keys.web; onActivated: keys.browser.toggleReader() }
    Key { sequences: ["Ctrl+Shift+S"]; onActivated: keys.browser.toggleSplit() }
    Key { sequences: ["Ctrl+Shift+G"]; onActivated: keys.browser.newGroup(keys.tabs.currentId) }
    Repeater {
        model: 9
        Item { required property int index; Key { sequences: ["Ctrl+" + (index + 1), "Alt+" + (index + 1)]; onActivated: keys.tabs.activateIndex(index === 8 ? keys.tabs.count - 1 : index) } }
    }
    Key { sequences: ["Ctrl+N"]; onActivated: keys.browser.app.openNormal() }
    Key { sequences: ["Ctrl+Shift+N", "Ctrl+Shift+P"]; onActivated: keys.browser.app.openPrivate() }
    Key { sequences: ["Ctrl+Shift+W", "Alt+F4"]; onActivated: keys.browser.close() }
    Key { sequences: ["Ctrl+Shift+Q"]; onActivated: keys.browser.app.quit() }

    Key { sequences: ["Ctrl+Shift+L"]; enabled: !!keys.web; onActivated: keys.browser.openTranslate() }
    Key { sequences: ["Ctrl+L", "Alt+D", "F6"]; onActivated: keys.browser.focusAddress() }
    Key { sequences: ["Alt+Left"]; enabled: keys.web ? keys.web.canGoBack : false; onActivated: keys.web.goBack() }
    Key { sequences: ["Alt+Right"]; enabled: keys.web ? keys.web.canGoForward : false; onActivated: keys.web.goForward() }
    Key { sequences: ["Ctrl+R", "F5"]; enabled: !!keys.web; onActivated: keys.web.failure ? keys.web.retry() : keys.web.reload() }
    Key { sequences: ["Ctrl+Shift+R", "Ctrl+F5"]; enabled: !!keys.web; onActivated: keys.web.reloadAndBypassCache() }
    Key { sequences: ["Alt+Home"]; onActivated: keys.browser.goHome() }
    Key { sequences: ["Escape"]; enabled: keys.browser.visibility === 5 || (keys.browser.content ? keys.browser.content.loading : false)
          onActivated: keys.browser.visibility === 5 ? keys.browser.toggleFullscreen() : keys.web.stop() }

    Key { sequences: ["Alt+Q"]; onActivated: keys.browser.toggleAssistant() }
    Key { sequences: ["Ctrl+F"]; onActivated: keys.browser.openFind() }
    Key { sequences: ["Ctrl++", "Ctrl+=", "Ctrl+Shift+="]; onActivated: keys.browser.zoom(1) }
    Key { sequences: ["Ctrl+-"]; onActivated: keys.browser.zoom(-1) }
    Key { sequences: ["Ctrl+0"]; onActivated: keys.browser.zoom(0) }
    Key { sequences: ["Ctrl+P"]; onActivated: keys.browser.printPage() }
    Key { sequences: ["F11"]; onActivated: keys.browser.toggleFullscreen() }
    Key { sequences: ["F12", "Ctrl+Shift+I"]; onActivated: keys.browser.openDevTools() }
    Key { sequences: ["Ctrl+M"]; onActivated: keys.browser.muteTab(keys.tabs.currentId, !keys.tabs.get(keys.tabs.currentId, "muted")) }

    Key { sequences: ["Ctrl+D"]; onActivated: keys.browser.toggleBookmark() }
    Key { sequences: ["Ctrl+Shift+B"]; onActivated: Settings.showBookmarksBar = !Settings.showBookmarksBar }
    Key { sequences: ["Ctrl+Shift+O"]; onActivated: keys.browser.openInternal("bandyt:marcadores") }
    Key { sequences: ["Ctrl+H"]; onActivated: keys.browser.openInternal("bandyt:historial") }
    Key { sequences: ["Ctrl+J"]; onActivated: keys.browser.openInternal("bandyt:descargas") }
    Key { sequences: ["Ctrl+,"]; onActivated: keys.browser.openInternal("bandyt:ajustes") }
    Key { sequences: ["Shift+Escape"]; onActivated: keys.browser.openInternal("bandyt:rendimiento") }
    Key { sequences: ["Alt+F"]; onActivated: keys.browser.showMainMenu() }
}
