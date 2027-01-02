import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: page
    property var browser: null
    property string section: ""
    readonly property string shown: section || "apariencia"
    readonly property var sections: [
        { id: "apariencia", name: "Apariencia", icon: "palette" }, { id: "inicio", name: "Inicio", icon: "home" },
        { id: "busqueda", name: "Búsqueda", icon: "search" }, { id: "rendimiento", name: "Rendimiento", icon: "gauge" },
        { id: "seguridad", name: "Seguridad", icon: "lock" }, { id: "anuncios", name: "Anuncios", icon: "shield" }, { id: "traduccion", name: "Traducción", icon: "translate" }, { id: "privacidad", name: "Privacidad y permisos", icon: "eye" }, { id: "descargas", name: "Descargas", icon: "download" },
        { id: "atajos", name: "Atajos de teclado", icon: "keyboard" }, { id: "acerca", name: "Acerca de Bandyt", icon: "raccoon" }
    ]
    readonly property bool wide: width > 760
    color: Theme.page
    focus: true
    property bool needsRestart: false
    function go(id) { browser.tabs.set(browser.tabs.currentId, "url", "bandyt:ajustes/" + id) }
    onShownChanged: view.contentY = 0

    component Option: Item {
        property string label
        property string note
        default property alias control: slot.data
        width: parent ? parent.width : 0
        height: Math.max(56, texts.implicitHeight + 22)
        Column {
            id: texts
            anchors { left: parent.left; right: slot.left; rightMargin: 20; verticalCenter: parent.verticalCenter }
            spacing: 3
            Label { width: parent.width; text: label; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Label { width: parent.width; visible: note !== ""; text: note; color: Theme.textSoft; font.pixelSize: Theme.fontS; wrapMode: Text.Wrap; maximumLineCount: 5; lineHeight: 1.2 }
        }
        Item { id: slot; width: childrenRect.width; height: childrenRect.height; anchors { right: parent.right; verticalCenter: parent.verticalCenter } }
        Rectangle { width: parent.width; height: 1; anchors.bottom: parent.bottom; color: Theme.line }
    }
    component Check: Option {
        id: check
        property string key
        property bool restart: false
        signal changed()
        Toggle { checked: Settings[check.key]; text: check.label; onToggled: { Settings[check.key] = checked; if (check.restart) page.needsRestart = true; check.changed() } }
    }
    component Heading: Label { font.pixelSize: Theme.fontL; font.weight: Font.DemiBold; height: 50; topPadding: 18 }

    Column {
        id: nav
        x: 24; y: 28; width: page.wide ? 216 : 44; spacing: 2
        Label { visible: page.wide; text: "Ajustes"; font.pixelSize: Theme.fontXL; font.weight: Font.DemiBold; bottomPadding: 16; leftPadding: 8 }
        Repeater {
            model: page.sections
            MenuEntry {
                required property var modelData
                width: nav.width; implicitHeight: 36
                text: page.wide ? modelData.name : ""
                iconName: modelData.icon
                highlighted: page.shown === modelData.id
                Accessible.name: modelData.name
                onChosen: page.go(modelData.id)
            }
        }
    }
    Flickable {
        id: view
        anchors { left: nav.right; leftMargin: 32; right: parent.right; top: parent.top; bottom: parent.bottom }
        contentHeight: body.item ? body.item.implicitHeight + 90 : 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        T.ScrollBar.vertical: Scroller {}
        Loader {
            id: body
            y: 34
            width: Math.min(view.width - 40, 660)
            sourceComponent: ({ apariencia: looks, inicio: start, busqueda: search, rendimiento: performance, seguridad: security, anuncios: ads, traduccion: translation, privacidad: privacy, descargas: downloads, atajos: shortcuts, acerca: about })[page.shown] || looks
        }
    }
    Rectangle {
        visible: page.needsRestart
        anchors { bottom: parent.bottom; horizontalCenter: view.horizontalCenter; bottomMargin: 18 }
        width: restartText.implicitWidth + 36; height: 40; radius: 12; color: Theme.raised; border.color: Theme.line
        Label { id: restartText; anchors.centerIn: parent; text: "El cambio se aplica la próxima vez que abras Bandyt." }
    }

    Component { id: looks; Column {
        Option { label: "Tema"; Segmented { options: [{ value: "system", text: "Del sistema" }, { value: "dark", text: "Oscuro" }, { value: "light", text: "Claro" }]; value: Settings.theme; onPicked: v => Settings.theme = v } }
        Option { label: "Color de acento"
            Row { spacing: 8
                Repeater { model: Theme.accents
                    T.AbstractButton {
                        id: swatch
                        required property var modelData
                        readonly property bool on: Settings.accent === modelData.value
                        width: 28; height: 28; hoverEnabled: true
                        Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.checked: on
                        onClicked: Settings.accent = modelData.value
                        background: Rectangle { radius: 14; color: "transparent"; border.width: swatch.on || swatch.visualFocus ? 2 : 0; border.color: Theme.text; Rectangle { anchors.centerIn: parent; width: 20; height: 20; radius: 10; color: swatch.modelData.value } }
                        Hint { text: swatch.modelData.name; visible: swatch.hovered }
                    }
                }
            } }
        Option { label: "Pestañas"; Segmented { options: [{ value: "top", text: "Arriba" }, { value: "side", text: "Al costado" }]; value: Settings.tabLayout; onPicked: v => Settings.tabLayout = v } }
        Option { label: "Botones de la ventana"; enabled: !Settings.systemFrame; opacity: enabled ? 1 : 0.4; Segmented { options: [{ value: "left", text: "Izquierda" }, { value: "right", text: "Derecha" }]; value: Settings.windowButtons; onPicked: v => Settings.windowButtons = v } }
        Check { key: "macButtons"; label: "Botones de ventana circulares"; note: "Amarillo, verde y rojo" }
        Check { key: "translucentTabs"; label: "Barra de pestañas translúcida"; note: "Toma los colores de tu fondo de pantalla, difuminados. No muestra las ventanas que haya detrás" }
        Check { key: "showBookmarksBar"; label: "Mostrar la barra de marcadores"; note: "También con Ctrl+Mayús+B" }
        Check { key: "showHomeButton"; label: "Mostrar el botón de inicio" }
        Check { key: "compact"; label: "Barras más bajas"; note: "Deja más lugar para las páginas" }
        Check { key: "systemFrame"; label: "Usar los bordes de ventana del sistema"; note: "Útil si tu escritorio no permite mover o redimensionar la ventana de Bandyt" }
        Check { key: "reduceMotion"; label: "Reducir animaciones" }
    } }
    Component { id: start; Column {
        Option { label: "Al abrir Bandyt"; DropDown { width: 230; options: [{ value: "restore", text: "Seguir donde quedé" }, { value: "start", text: "Página de inicio" }, { value: "custom", text: "Una página propia" }]; value: Settings.startup; onPicked: v => Settings.startup = v } }
        Option { visible: Settings.startup === "custom"; height: visible ? 56 : 0; label: "Página al abrir"; Field { width: 260; text: Settings.startupPage; placeholderText: "ejemplo.com"; invalid: text !== "" && String(Urls.asAddress(text)) === ""; onEditingFinished: if (!invalid) Settings.startupPage = text } }
        Option { label: "Botón de inicio"; note: "Vacío: la página de inicio de Bandyt"; Field { width: 260; text: Settings.homePage === "bandyt:inicio" ? "" : Settings.homePage; placeholderText: "Página de inicio de Bandyt"; invalid: text !== "" && String(Urls.asAddress(text)) === ""; onEditingFinished: if (!invalid) Settings.homePage = text || "bandyt:inicio" } }
        Heading { text: "Página de inicio" }
        Option { label: "Fondo"; Segmented { options: [{ value: "brand", text: "Bandyt" }, { value: "plain", text: "Liso" }, { value: "image", text: "Imagen" }]; value: Settings.startBackground; onPicked: v => { if (v === "image" && !Settings.startImage) photo.open(); else Settings.startBackground = v } } }
        Option { visible: Settings.startBackground === "image"; height: visible ? 56 : 0; label: "Imagen de fondo"; note: decodeURIComponent(Settings.startImage.split("/").pop()); PushButton { text: "Elegir imagen"; onClicked: photo.open() } }
        Check { key: "startTiles"; label: "Mostrar accesos"; note: "Los que fijes y los sitios que más visitás" }
        Check { key: "startClock"; label: "Mostrar la hora" }
        FileDialog { id: photo; title: "Imagen de fondo"; nameFilters: ["Imágenes (*.jpg *.jpeg *.png *.webp)"]; onAccepted: { Settings.startImage = String(selectedFile); Settings.startBackground = "image" } }
    } }
    Component { id: search; Column {
        Option { label: "Buscador"; note: "Se usa cuando lo que escribís no es una dirección"; DropDown { options: Urls.engines(); value: Settings.searchEngine; onPicked: v => Settings.searchEngine = v } }
        Option { visible: Settings.searchEngine === "custom"; height: visible ? Math.max(56, 70) : 0; label: "Dirección del buscador"; note: "Poné %s donde va el texto buscado"
            Field { width: 340; text: Settings.customSearch; placeholderText: "https://ejemplo.com/buscar?q=%s"; invalid: text !== "" && !Urls.isValidTemplate(text); onEditingFinished: if (Urls.isValidTemplate(text)) Settings.customSearch = text } }
        Check { visible: Assistant.available; height: visible ? 70 : 0; key: "assistant"; label: "Quickzap, tu IA local"; note: "En la barra de direcciones, en un panel (Alt+Q) y al seleccionar texto. Se enciende al usarla y se apaga tras 10 minutos sin uso" }
        Option { visible: Assistant.available && Settings.assistant; height: visible ? 70 : 0; label: "Respuesta al buscar"; note: "Quickzap lee los resultados en tu equipo. Automática enciende el modelo en cada búsqueda y ocupa memoria"
            DropDown { width: 170; options: [{ value: "auto", text: "Automática" }, { value: "click", text: "Al tocar el botón" }, { value: "off", text: "Desactivada" }]; value: Settings.searchAnswers; onPicked: v => Settings.searchAnswers = v } }
        Option { visible: Assistant.available && Settings.assistant; height: visible ? 56 : 0; label: "Modelo y opciones"; note: Assistant.model ? "Ahora usa " + Assistant.model : "Se eligen en la interfaz de Quickzap"
            PushButton { text: "Modelo y memoria"; iconName: "book"; onClicked: page.browser.openInternal("bandyt:memoria") } }
        Label { width: parent.width; topPadding: 16; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.3; color: Theme.textSoft; font.pixelSize: Theme.fontS
            text: "Las sugerencias salen de tus pestañas, marcadores e historial, en tu equipo. Bandyt no envía lo que escribís hasta que apretás Enter." }
    } }
    Component { id: performance; Column {
        Check { key: "suspendTabs"; label: "Suspender pestañas inactivas"; note: "No se suspenden las que tienen audio, llamadas, descargas o formularios a medio escribir" }
        Option { label: "Cuando usás otro programa"; note: "Bandyt baja su prioridad y detiene lo que no ves. Si el equipo está exigido o hay un juego, también pausa la página que quedó a la vista y libera memoria. Lo que suena o una llamada siguen"
            DropDown { width: 190; options: [{ value: "auto", text: "Ceder si hace falta" }, { value: "always", text: "Ceder siempre" }, { value: "never", text: "No cambiar nada" }]; value: Settings.yieldMode; onPicked: v => Settings.yieldMode = v } }
        Option { label: "Congelar después de"; note: "La página queda en memoria pero deja de usar el procesador"; enabled: Settings.suspendTabs; opacity: enabled ? 1 : 0.4; DropDown { width: 150; options: [{ value: 20, text: "20 segundos" }, { value: 60, text: "1 minuto" }, { value: 300, text: "5 minutos" }]; value: Settings.freezeAfterSec; onPicked: v => Settings.freezeAfterSec = v } }
        Option { label: "Liberar la memoria después de"; note: "Se recarga al volver. Las pestañas fijadas solo se congelan"; enabled: Settings.suspendTabs; opacity: enabled ? 1 : 0.4; DropDown { width: 150; options: [{ value: 5, text: "5 minutos" }, { value: 10, text: "10 minutos" }, { value: 30, text: "30 minutos" }, { value: 120, text: "2 horas" }]; value: Settings.discardAfterMin; onPicked: v => Settings.discardAfterMin = v } }
        Option { visible: Settings.suspendExceptions.length > 0; height: visible ? Math.max(56, chips.height + 24) : 0; label: "Sitios que no se suspenden"
            Flow { id: chips; width: 330; spacing: 6; Repeater { model: Settings.suspendExceptions; PushButton { required property string modelData; implicitHeight: 28; text: modelData; iconName: "close"; onClicked: { const m = modelData; Settings.suspendExceptions = Settings.suspendExceptions.filter(s => s !== m) } } } } }
        Check { key: "sharedProcesses"; restart: true; label: "Un proceso por sitio"; note: "Las pestañas del mismo sitio comparten proceso y ocupan menos memoria. Si una falla, fallan las de ese sitio" }
        Heading { text: "Placa de video" }
        Option { label: Graphics.card; note: ({ performance: "En uso al máximo: dibujo en la placa y más memoria de video, que ahorra RAM", balanced: "En uso, con ajustes para ahorrar energía", compatible: "En modo compatible", software: "Sin usar: dibuja el procesador" })[Graphics.mode] || ""
            PushButton { text: "Diagnóstico"; onClicked: page.browser.openTab("chrome://gpu") } }
        Check { key: "hardwareAcceleration"; restart: true; label: "Aceleración por hardware"; note: "Desactivala solo si ves fallas gráficas" }
        Option { label: "Modo gráfico"; note: "Automático usa el máximo si hay una placa dedicada"; enabled: Settings.hardwareAcceleration; opacity: enabled ? 1 : 0.4; DropDown { width: 170; options: [{ value: "auto", text: "Automático" }, { value: "performance", text: "Máximo rendimiento" }, { value: "compatible", text: "Compatible" }]; value: Settings.graphicsMode; onPicked: v => { Settings.graphicsMode = v; page.needsRestart = true } } }
        Heading { text: "Páginas" }
        Option { readonly property string from: System.protectedVideo(); height: 70; label: "Netflix, Disney+ y similares"; note: from ? "Disponible: se usa el Widevine de " + from + ". Puede limitar la calidad" : "Falta Widevine. Instalá Google Chrome, o activá el contenido con DRM en Firefox, y volvé a abrir Bandyt" }
        Check { key: "preloadLinks"; label: "Adelantar lo que estás por abrir"; note: "Al apoyar el puntero, pide la página de un enlace del mismo sitio y despierta la pestaña suspendida" }
        Check { key: "smoothScrolling"; label: "Desplazamiento suave" }
        Option { label: "Caché en disco"; DropDown { width: 150; options: [{ value: 50, text: "50 MB" }, { value: 150, text: "150 MB" }, { value: 500, text: "500 MB" }, { value: 1000, text: "1 GB" }]; value: Settings.cacheLimitMb; onPicked: v => Settings.cacheLimitMb = v } }
        Item { width: 1; height: 16 }
        PushButton { text: "Ver consumo actual"; iconName: "gauge"; onClicked: page.browser.openInternal("bandyt:rendimiento") }
    } }
    Component { id: security; Column {
        id: safe
        property var passwords: null
        Heading { text: "Revisión"; topPadding: 0; height: 32 }
        Option { label: "Motor web"; note: Updater.status; PushButton { visible: Updater.supported; text: "Buscar"; enabled: !Updater.busy && !Updater.ready; onClicked: Updater.check() } }
        Option { label: "Lista de sitios peligrosos"; note: Engine.threats.status; PushButton { text: "Actualizar"; enabled: Settings.safeBrowsing; onClicked: Engine.threats.update() } }
        Option { label: "Contraseñas"
            note: !safe.passwords ? "Busca repetidas y débiles, sin que salgan de tu equipo" : safe.passwords.total === undefined ? Vault.error : safe.passwords.total === 0 ? "No hay contraseñas guardadas"
                : safe.passwords.reused + safe.passwords.weak === 0 ? "Las " + safe.passwords.total + " están bien" : safe.passwords.reused + " repetidas y " + safe.passwords.weak + " débiles, de " + safe.passwords.total
            PushButton { text: "Revisar"; onClicked: Vault.unlock() || !Vault.master ? safe.passwords = Vault.review() : page.browser.dialogs.master(() => safe.passwords = Vault.review()) } }
        Heading { text: "Protección" }
        Check { key: "safeBrowsing"; label: "Avisar ante sitios peligrosos"; note: "Compara con listas de phishing y malware en tu equipo. No envía las direcciones que visitás" }
        Check { key: "httpsFirst"; label: "Usar siempre conexiones seguras"; note: "Entra por HTTPS y pide permiso antes de abrir un sitio que no lo admite" }
        Option { visible: Settings.httpExceptions.length > 0; height: visible ? Math.max(56, exceptions.height + 24) : 0; label: "Sitios que aceptaste sin cifrar"
            Flow { id: exceptions; width: 330; spacing: 6; Repeater { model: Settings.httpExceptions; PushButton { required property string modelData; implicitHeight: 28; text: modelData; iconName: "close"; onClicked: { const m = modelData; Settings.httpExceptions = Settings.httpExceptions.filter(s => s !== m) } } } } }
        Check { key: "warnDownloads"; label: "Retener descargas que pueden dañar el equipo"; note: "Programas e instaladores quedan sin abrir hasta que los confirmes" }
        Check { key: "siteIsolation"; restart: true; label: "Aislar cada sitio en su proceso"; note: "Impide que una página lea datos de otra. Usa algo más de memoria en páginas con contenido incrustado" }
        Option { label: "DNS seguro"; note: "Cifra la consulta de cada dirección. El servicio que elijas ve qué dominios visitás, en lugar de tu proveedor"; DropDown { width: 170; options: [{ value: "system", text: "El del sistema" }, { value: "quad9", text: "Quad9" }, { value: "cloudflare", text: "Cloudflare" }, { value: "google", text: "Google" }]; value: Settings.secureDns; onPicked: v => Settings.secureDns = v } }
    } }
    Component { id: ads; Column {
        id: adSet
        function lists(name, on) { Settings.blockLists = on ? Settings.blockLists.concat([name]) : Settings.blockLists.filter(l => l !== name) }
        function addSite() {
            const host = Urls.prettyHost(Urls.resolve(site.text.trim()))
            if (site.text.trim() === "" || host.indexOf(".") < 0) return
            if (!Engine.isExcepted(host)) Settings.filterExceptions = Settings.filterExceptions.concat([host])
            site.text = ""
        }
        component List: Option {
            id: entry
            property string name
            enabled: Settings.blockTrackers; opacity: enabled ? 1 : 0.4
            Toggle { text: entry.label; checked: Settings.blockLists.indexOf(entry.name) >= 0; onToggled: adSet.lists(entry.name, checked) }
        }
        Check { key: "blockTrackers"; label: "Bloquear anuncios y rastreadores"; note: Engine.filter.blocked + " pedidos bloqueados desde que abriste Bandyt. Lo bloqueado no se descarga" }
        Check { key: "hideAds"; enabled: Settings.blockTrackers; opacity: enabled ? 1 : 0.4; label: "Ocultar los espacios que dejan"; note: "También los anuncios que vienen dentro de la propia página" }
        Heading { text: "Sitios donde no se bloquea" }
        Option { label: "Agregar un sitio"; note: "También podés hacerlo desde el candado, al lado de la dirección"
            Row { spacing: 8
                Field { id: site; width: 200; placeholderText: "ejemplo.com"; onAccepted: adSet.addSite() }
                PushButton { text: "Agregar"; enabled: site.text.trim() !== ""; onClicked: adSet.addSite() } } }
        Item { width: parent.width; height: sites.height + 22; visible: Settings.filterExceptions.length > 0
            Flow { id: sites; y: 11; width: parent.width; spacing: 6; Repeater { model: Settings.filterExceptions; PushButton { required property string modelData; implicitHeight: 28; text: modelData; iconName: "close"; Accessible.name: "Quitar " + modelData; onClicked: { const m = modelData; Settings.filterExceptions = Settings.filterExceptions.filter(s => s !== m) } } } } }
        Heading { text: "Listas" }
        List { name: "anuncios"; label: "Anuncios"; note: "EasyList" }
        List { name: "rastreo"; label: "Rastreadores"; note: "EasyPrivacy" }
        List { name: "espanol"; label: "Sitios en español"; note: "EasyList Spanish" }
        Option { label: "Estado"; note: Engine.ads.status; PushButton { text: "Actualizar"; enabled: Settings.blockTrackers; onClicked: Engine.ads.update() } }
        Heading { text: "Reglas propias" }
        Label { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; lineHeight: 1.25; color: Theme.textSoft; font.pixelSize: Theme.fontS; bottomPadding: 10
            text: "Una por línea, como en Adblock Plus. ||sitio.com^ bloquea un dominio, sitio.com##.banner oculta un elemento y @@||sitio.com^ lo permite. Con clic derecho en una página, “Ocultar este elemento” las escribe por vos." }
        Rectangle {
            width: parent.width; height: 150; radius: Theme.radiusS; color: Theme.field
            border.width: own.activeFocus ? 2 : 1; border.color: own.activeFocus ? Theme.accent : Theme.line
            Flickable {
                id: ownView
                anchors { fill: parent; margins: 4 }
                clip: true
                contentHeight: own.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: Scroller {}
                T.TextArea.flickable: T.TextArea {
                    id: own
                    padding: 8; wrapMode: TextEdit.NoWrap; selectByMouse: true
                    color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.accentText
                    font.family: "monospace"; font.pixelSize: Theme.fontS
                    text: Settings.ownFilters
                    Accessible.name: "Reglas propias"
                }
            }
        }
        Item { width: parent.width; height: 54
            PushButton { y: 12; text: "Guardar reglas"; primary: enabled; enabled: own.text !== Settings.ownFilters; onClicked: { Settings.ownFilters = own.text; page.browser.toast("Reglas guardadas. Valen desde la próxima página") } } }
    } }
    Component { id: translation; Column {
        id: trans
        property int revision: 0
        Option { label: "Traducir al"; DropDown { width: 200; options: [{ value: "", text: "Idioma del sistema" }].concat(Engine.translator.languages); value: Settings.translateTo; onPicked: v => Settings.translateTo = v } }
        Check { key: "translateOffer"; label: "Ofrecer traducir"; note: "Aparece un botón en la barra de direcciones cuando la página está en otro idioma" }
        Item { width: parent.width; height: langs.height + 52; visible: Settings.translateAlways.length > 0
            Label { y: 12; text: "Siempre se traduce" }
            Flow { id: langs; y: 40; width: parent.width; spacing: 6; Repeater { model: Settings.translateAlways; PushButton { required property string modelData; implicitHeight: 28; text: Engine.translator.name(modelData); iconName: "close"; onClicked: { const m = modelData; Settings.translateAlways = Settings.translateAlways.filter(s => s !== m) } } } } }
        Option { label: "Idiomas descargados"; readonly property real mb: { trans.revision; return Engine.translator.diskMb() }
            note: mb < 1 ? "Ninguno. Se descargan la primera vez que traducís, unos 25 MB por idioma" : Math.round(mb) + " MB en tu equipo"
            PushButton { visible: parent.parent.mb >= 1; text: "Borrar"; onClicked: { Engine.translator.removeModels(); trans.revision++ } } }
        Label { width: parent.width; topPadding: 16; wrapMode: Text.Wrap; maximumLineCount: 4; lineHeight: 1.3; color: Theme.textSoft; font.pixelSize: Theme.fontS
            text: "La traducción se hace en tu equipo con los modelos de Firefox. El texto de las páginas no sale de acá." }
    } }
    Component { id: privacy; Column {
        Option { label: "Traer datos de otro navegador"; note: "Marcadores, historial y contraseñas de Chrome, Firefox, Edge, Brave y otros"; PushButton { text: "Traer"; onClicked: page.browser.openImport() } }
        id: priv
        Check { key: "thirdPartyCookies"; label: "Permitir cookies de terceros"; note: "Sin ellas algunos inicios de sesión y contenidos incrustados fallan" }
        Check { key: "rememberHistory"; label: "Guardar el historial" }
        Check { key: "indexPages"; label: "Buscar también por el texto de las páginas"; note: "Guarda en tu equipo el texto de hasta 6.000 páginas. No lo hace en ventanas privadas ni en páginas con contraseña o tarjeta. Al apagarlo se borra"
            onChanged: if (!Settings.indexPages) History.forgetTexts() }
        Option { visible: Settings.indexExceptions.length > 0; height: visible ? Math.max(56, silent.height + 24) : 0; label: "Sitios cuyo texto no se guarda"
            Flow { id: silent; width: 330; spacing: 6; Repeater { model: Settings.indexExceptions; PushButton { required property string modelData; implicitHeight: 28; text: modelData; iconName: "close"; onClicked: { const m = modelData; Settings.indexExceptions = Settings.indexExceptions.filter(s => s !== m) } } } } }
        Option { label: "Contraseñas"; note: "Cifradas con una clave que guarda el llavero de tu sistema"; PushButton { text: "Administrar"; iconName: "key"; onClicked: page.browser.openInternal("bandyt:claves") } }
        Option { label: "Datos de navegación"; PushButton { text: "Borrar datos"; iconName: "trash"; onClicked: clear.open() } }
        Heading { text: "Cuando un sitio pide permiso" }
        Repeater {
            model: [["permCamera", "Cámara"], ["permMicrophone", "Micrófono"], ["permScreen", "Compartir pantalla"], ["permLocation", "Ubicación"], ["permNotifications", "Notificaciones"], ["permClipboard", "Leer el portapapeles"]]
            Option { required property var modelData; label: modelData[1]; Segmented { options: [{ value: "ask", text: "Preguntar" }, { value: "block", text: "Bloquear" }]; value: Settings[modelData[0]]; onPicked: v => Settings[modelData[0]] = v } }
        }
        Heading { text: "Permisos guardados" }
        Label { visible: Permissions.count === 0; text: "Todavía no guardaste decisiones para ningún sitio."; color: Theme.textSoft }
        Repeater {
            model: Permissions
            Option {
                id: saved
                required property string origin
                required property string type
                required property string label_
                required property bool allowed
                label: origin.replace(/^https?:\/\//, ""); note: label_
                Row { spacing: 6
                    Segmented { options: [{ value: true, text: "Permitir" }, { value: false, text: "Bloquear" }]; value: saved.allowed; onPicked: v => Permissions.remember(saved.origin, saved.type, v) }
                    IconButton { iconName: "trash"; hint: "Olvidar"; onClicked: Permissions.forget(saved.origin, saved.type) }
                }
            }
        }
        Item { width: 1; height: 14; visible: Permissions.count > 1 }
        PushButton { visible: Permissions.count > 1; text: "Olvidar todos"; danger: true; onClicked: Permissions.forgetAll() }
        ClearData { id: clear; browser: page.browser }
    } }
    Component { id: downloads; Column {
        Option { label: "Carpeta de descargas"; note: Downloads.directory; PushButton { text: "Cambiar"; onClicked: folder.open() } }
        Check { key: "askDownload"; label: "Preguntar dónde guardar cada archivo" }
        FolderDialog { id: folder; title: "Carpeta de descargas"; onAccepted: Settings.downloadDir = Urls.localPath(selectedFolder) }
    } }
    Component { id: shortcuts; Column {
        Repeater {
            model: [["Pestaña nueva", "Ctrl+T"], ["Cerrar pestaña", "Ctrl+W"], ["Reabrir pestaña cerrada", "Ctrl+Mayús+T"], ["Pestaña siguiente o anterior", "Ctrl+Tab, Ctrl+Mayús+Tab"], ["Ir a la pestaña 1 a 8, o a la última", "Ctrl+1 a Ctrl+8, Ctrl+9"], ["Mover la pestaña", "Ctrl+Mayús+Av Pág, Re Pág"],
                    ["Ventana nueva", "Ctrl+N"], ["Ventana privada", "Ctrl+Mayús+N"], ["Barra de direcciones", "Ctrl+L"], ["Abrir lo escrito en otra pestaña", "Alt+Enter"], ["Atrás y adelante", "Alt+←, Alt+→"], ["Recargar", "Ctrl+R"], ["Recargar sin caché", "Ctrl+Mayús+R"], ["Inicio", "Alt+Inicio"],
                    ["Quickzap", "Alt+Q"], ["Buscar en la página", "Ctrl+F"], ["Traducir la página", "Ctrl+Mayús+L"], ["Modo lectura", "F9"], ["Vista dividida", "Ctrl+Mayús+S"], ["Agrupar la pestaña", "Ctrl+Mayús+G"], ["Acercar, alejar, 100 %", "Ctrl++, Ctrl+-, Ctrl+0"], ["Guardar o imprimir en PDF", "Ctrl+P"], ["Silenciar pestaña", "Ctrl+M"], ["Pantalla completa", "F11"], ["Herramientas de desarrollo", "F12"],
                    ["Guardar marcador", "Ctrl+D"], ["Barra de marcadores", "Ctrl+Mayús+B"], ["Marcadores", "Ctrl+Mayús+O"], ["Historial", "Ctrl+H"], ["Descargas", "Ctrl+J"], ["Rendimiento", "Mayús+Esc"], ["Ajustes", "Ctrl+,"], ["Menú", "Alt+F"], ["Salir", "Ctrl+Mayús+Q"]]
            Item { required property var modelData; width: parent ? parent.width : 0; height: 36
                Label { text: parent.modelData[0]; height: 36 }
                Label { text: parent.modelData[1]; height: 36; anchors.right: parent.right; color: Theme.textSoft }
                Rectangle { width: parent.width; height: 1; anchors.bottom: parent.bottom; color: Theme.line } }
        }
    } }
    Component { id: about; Column {
        id: info
        spacing: 4
        Row { spacing: 18; bottomPadding: 18
            Image { source: "qrc:/bandyt/logo/app-icon.svg"; width: 84; height: 84; sourceSize: Qt.size(168, 168) }
            Column { spacing: 7; anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: -9
                Image { source: "image://icon/wordmark/" + Theme.text.toString().slice(-6); width: 130; height: 35; sourceSize: Qt.size(260, 70); fillMode: Image.PreserveAspectFit; horizontalAlignment: Image.AlignLeft }
                Label { text: "Versión " + Qt.application.version; color: Theme.textSoft } } }
        Option { label: "Motor web"; note: "Chromium " + Engine.chromiumVersion + ", mediante Qt WebEngine " + Engine.engineVersion }
        Option { visible: Updater.supported; height: visible ? 62 : 0; label: "Bandyt"; note: Updater.appStatus
            PushButton { visible: Updater.newVersion !== ""; primary: true; enabled: !Updater.busy || Updater.installed
                text: Updater.installed ? "Reiniciar" : Updater.installing ? "Instalando…" : "Actualizar a " + Updater.newVersion
                onClicked: Updater.installed ? Updater.restart() : Updater.install() } }
        Check { visible: Updater.supported; height: visible ? 70 : 0; key: "autoUpdate"; label: "Buscar versiones nuevas"; note: "Una vez por día. El motor se actualiza solo; Bandyt, cuando vos lo pedís. " + Updater.status }
        Item { visible: Updater.supported; width: parent.width; height: visible ? 50 : 0
            PushButton { y: 8; text: Updater.busy ? "Buscando…" : "Buscar actualizaciones"; iconName: "reload"; enabled: !Updater.busy && !Updater.ready; onClicked: Updater.check() } }
        Column { // qué abre Bandyt cuando lo pide otro programa
            id: defaults
            width: parent.width
            visible: System.canSetDefault
            property int looked: 0
            readonly property bool windows: Qt.platform.os === "windows"
            readonly property var kinds: [["web", "Páginas y enlaces", "HTML y enlaces de otros programas"], ["pdf", "Documentos PDF", ""], ["images", "Imágenes", "PNG, JPG, GIF, WebP, AVIF y SVG"], ["media", "Audio y video web", "WebM, OGG y FLAC"], ["mail", "Direcciones de correo", "Abre un mensaje nuevo en tu correo web"]]
            function take(list) {
                if (windows) { System.makeDefault("web"); return page.browser.toast("Elegí Bandyt en la ventana de Windows") }
                const failed = list.filter(k => !System.makeDefault(k))
                looked++
                page.browser.toast(failed.length ? "El sistema no aceptó el cambio" : list.length > 1 ? "Bandyt abre todo lo que sabe abrir" : "Bandyt quedó como predeterminado")
            }
            Connections { target: page.browser; function onActiveChanged() { if (page.browser.active) defaults.looked++ } }
            Option { label: "Bandyt como predeterminado"; note: defaults.windows ? "Windows pide que lo elijas vos, tipo por tipo" : "Para todo, o elegí para qué"
                PushButton { text: defaults.windows ? "Abrir en Windows" : "Usar para todo"; primary: true
                    visible: { defaults.looked; return defaults.kinds.some(k => !System.isDefault(k[0])) }
                    onClicked: defaults.take(defaults.kinds.map(k => k[0])) } }
            Repeater { model: defaults.kinds
                Option { id: kind; required property var modelData; label: modelData[1]; note: modelData[2]
                    readonly property bool mine: { defaults.looked; return System.isDefault(modelData[0]) }
                    Row {
                        Label { visible: kind.mine; text: "Lo abre Bandyt"; color: Theme.textSoft }
                        PushButton { visible: !kind.mine && !defaults.windows; text: "Usar Bandyt"; onClicked: defaults.take([kind.modelData[0]]) } } } }
            Option { label: "Correo web"; note: "Dónde se escribe al tocar una dirección de correo"
                DropDown { width: 150; options: [{ value: "gmail", text: "Gmail" }, { value: "outlook", text: "Outlook" }, { value: "yahoo", text: "Yahoo" }]; value: Settings.mailService; onPicked: v => Settings.mailService = v } }
        }
        Option { label: "Volver a los ajustes originales"; note: "No borra marcadores, historial ni permisos"; PushButton { text: "Restablecer"; danger: true; onClicked: reset.open() } }
        Card { id: reset; title: "¿Restablecer los ajustes?"; message: "Se pierden el tema, el buscador, la página de inicio y el resto de tus preferencias."; acceptText: "Restablecer"; dangerous: true; onAccepted: { Settings.resetAll(); page.browser.toast("Ajustes restablecidos") } }
    } }
}
