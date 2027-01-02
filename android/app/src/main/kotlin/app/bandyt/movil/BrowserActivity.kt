package app.bandyt.movil

import android.Manifest
import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.app.DownloadManager
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Color
import android.net.Uri
import android.net.http.SslError
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.os.Message
import android.print.PrintAttributes
import android.print.PrintManager
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.webkit.CookieManager
import android.webkit.GeolocationPermissions
import android.webkit.HttpAuthHandler
import android.webkit.MimeTypeMap
import android.webkit.PermissionRequest
import android.webkit.RenderProcessGoneDetail
import android.webkit.SslErrorHandler
import android.webkit.URLUtil
import android.webkit.ValueCallback
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** Ventana del navegador. La privada es la misma, en otro proceso y sin dejar rastros. */
abstract class BrowserActivity : Activity() {
    abstract val isPrivate: Boolean

    protected lateinit var prefs: Prefs
    protected lateinit var store: Store
    private lateinit var look: Look
    private lateinit var filter: Filter
    private val tabs = ArrayList<Tab>()
    private var index = -1
    private val tab: Tab? get() = tabs.getOrNull(index)
    private val trusted = HashSet<String>()   // certificados que aceptaste en esta sesión
    private val plain = HashSet<String>()     // sitios sin cifrar que aceptaste
    @Volatile private var blocking = true
    @Volatile private var exceptions: Set<String> = emptySet()
    private var fixedAgent = ""
    private var ownAgent = ""

    private lateinit var root: FrameLayout
    private lateinit var main: LinearLayout
    private lateinit var top: LinearLayout
    private lateinit var bottom: LinearLayout
    private lateinit var stage: FrameLayout
    private lateinit var address: EditText
    private lateinit var lock: ImageView
    private lateinit var reload: ImageView
    private lateinit var progress: ProgressBar
    private lateinit var suggestions: LinearLayout
    private lateinit var finder: LinearLayout
    private lateinit var findText: EditText
    private lateinit var findCount: TextView
    private lateinit var suggestionsHost: ScrollView
    private lateinit var voice: ImageView
    private lateinit var readButton: ImageView
    private lateinit var readerBar: LinearLayout
    private lateinit var playButton: ImageView
    private var speech: Reader.Voice? = null
    private lateinit var homeButton: NavButton
    private lateinit var searchButton: NavButton
    private lateinit var tabsButton: NavButton
    private var tabsPanel: View? = null
    private var overlay: View? = null

    private var fullscreen: View? = null
    private var fullscreenDone: WebChromeClient.CustomViewCallback? = null
    private var files: ValueCallback<Array<Uri>>? = null
    private var afterPermission: ((Boolean) -> Unit)? = null

    // ---------- Vida de la ventana ----------
    override fun onCreate(saved: Bundle?) {
        super.onCreate(null) // las pestañas se restauran de un archivo propio
        prefs = Prefs(this)
        store = Store.get(this)
        look = Look(this, isPrivate)
        filter = Filter.get(this)
        if (isPrivate) window.addFlags(WindowManager.LayoutParams.FLAG_SECURE)
        paintBars(look)
        build()
        if (!isPrivate && prefs.restoreTabs) restore()
        val asked = target(intent)
        if (asked != null && saved == null) { open(asked); tab?.outside = fromOutside(intent) }
        else if (tabs.isEmpty()) open("")
        else show(index.coerceIn(0, tabs.size - 1))
        offerCrashReport()
        linkFrom(intent)
        if (!isPrivate) Updates.daily(this) { f ->
            ask("Hay una versión nueva de Bandyt", "Podés pasar a la ${f.version}. Tus pestañas y marcadores se conservan.", "Actualizar", "Más tarde", look = look) { startActivity(Intent(this, UpdateActivity::class.java)) }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        linkFrom(intent)
        target(intent)?.let { closePanels(); open(it); tab?.outside = fromOutside(intent) }
    }

    private fun fromOutside(i: Intent?) = !isPrivate && (i?.action == Intent.ACTION_VIEW || i?.action == Intent.ACTION_PROCESS_TEXT)

    private fun target(i: Intent?): String? {
        if (i?.action == Intent.ACTION_VIEW && i.data?.scheme == "content") {
            val file = Opened.address(this, i.data!!, i.type)
            if (file == null) toast("Bandyt no sabe abrir ese archivo")
            return file
        }
        val text = when (i?.action) {
            Intent.ACTION_VIEW -> i.dataString
            Intent.ACTION_PROCESS_TEXT -> i.getCharSequenceExtra(Intent.EXTRA_PROCESS_TEXT)?.toString()
            Intent.ACTION_WEB_SEARCH -> i.getStringExtra("query")
            Intent.ACTION_SEND -> i.getStringExtra(Intent.EXTRA_TEXT)?.let { t -> Regex("https?://\\S+").find(t)?.value ?: t }
            else -> i?.getStringExtra(OPEN)
        } ?: return null
        val scheme = text.substringBefore(':', "").lowercase()
        if (i?.action == Intent.ACTION_VIEW && scheme != "http" && scheme != "https") return null
        return if (text.isBlank()) null else Address.resolve(text, prefs.engine)
    }

    override fun onResume() {
        super.onResume()
        blocking = prefs.blockAds
        exceptions = prefs.exceptions
        tab?.web?.let { it.onResume(); it.settings.textZoom = prefs.textZoom }
        tabs.firstOrNull { it.web != null }?.web?.resumeTimers() // vale para todo el proceso
        tabs.forEach { t -> t.web?.let { CookieManager.getInstance().setAcceptThirdPartyCookies(it, prefs.thirdPartyCookies) } }
        if (tab?.isStart == true) render()
        sync(false)
    }

    // ---------- Sincronizar con la PC ----------
    private fun openTabs() = tabs.filter { it.url.startsWith("http") && !Address.isLocalFile(it.url) }.map { Entry(it.url, it.title) }

    private fun sync(force: Boolean) {
        if (isPrivate) return
        Sync.run(this, openTabs(), force) { got ->
            if (isDestroyed) return@run
            if (got == null) { if (force) toast("No se encontró a ${Sync.name(this)}. Tiene que estar prendida, con Bandyt abierto y en la misma red."); return@run }
            got.forEach { e -> tabs.add(Tab(e.url, e.title)) }
            showAddress()
            if (got.isNotEmpty()) toast(if (got.size == 1) "Llegó una página desde ${Sync.name(this)}" else "Llegaron ${got.size} páginas desde ${Sync.name(this)}")
            else if (force) toast("Al día con ${Sync.name(this)}")
            if (tab?.isStart == true && !address.hasFocus()) render()
        }
    }

    private fun linkFrom(i: Intent?) { if (!isPrivate && i?.action == Intent.ACTION_VIEW && i.data?.scheme == "bandyt") link(i.dataString ?: "") }

    private fun link(text: String) {
        val (address, once) = Link.parse(text) ?: return toast("Ese enlace no sirve para vincular. Generá otro en la PC.")
        ask("¿Vincular con tu PC?", "Van a compartir marcadores y pestañas con la PC que está en $address. Hacelo solo si acabás de escanear el código en tu pantalla.", "Vincular", look = look) {
            toast("Ahora aceptá en la PC")
            Sync.pair(this, address, once) { error ->
                if (isDestroyed) return@pair
                if (error != null) toast(error) else { toast("Vinculado con ${Sync.name(this)}"); sync(true) }
            }
        }
    }

    private fun sendToPc(url: String, title: String) {
        Sync.send(this, url, title)
        toast("Se abre en ${Sync.name(this)} al sincronizar")
        sync(true)
    }

    private fun pcTabs() {
        val list = Sync.tabs(this)
        sheet(look, "Abierto en ${Sync.name(this)}", list.take(60).map { e -> Item(R.drawable.ic_window, e.title.ifEmpty { e.url }, Address.pretty(e.url)) { open(e.url) } } +
            Item(R.drawable.ic_reload, "Sincronizar ahora", if (Sync.last(this) == 0L) "Todavía no se sincronizó" else "Última vez: " + android.text.format.DateUtils.getRelativeTimeSpanString(Sync.last(this))) { sync(true) })
    }

    // ---------- Modo lectura ----------
    private fun readerStyle() = prefs.reader.let { if (it.tone.isEmpty()) Reader.Style(it.size, if (look.dark) "oscuro" else "claro", it.serif, it.rate) else it }
    private fun restyle(s: Reader.Style) { prefs.reader = s; tab?.web?.let { Reader.style(it, s) } }

    private fun openReader() {
        val t = tab ?: return
        val w = t.web ?: return
        Reader.open(w, readerStyle()) { ok -> if (t.web === w) { t.reading = ok; if (!ok) toast("No se encontró un artículo en esta página"); if (t === tab) showAddress() } }
    }

    private fun closeReader() {
        val t = tab ?: return
        speech?.stop()
        t.reading = false
        t.web?.let { Reader.close(it) }
        showAddress()
    }

    private fun speak() {
        val w = tab?.web ?: return
        val v = speech ?: Reader.Voice(this) { playButton.setImageResource(if (speech?.speaking == true) R.drawable.ic_stop else R.drawable.ic_play) }.also { speech = it }
        if (v.speaking) v.stop() else v.start(w, readerStyle().rate) { toast(it) }
    }

    private fun readerMenu() {
        val s = readerStyle()
        sheet(look, "Modo lectura", listOf("claro" to "Fondo claro", "sepia" to "Fondo sepia", "oscuro" to "Fondo oscuro").map { (id, name) -> Item(0, name, on = s.tone == id) { restyle(Reader.Style(s.size, id, s.serif, s.rate)) } } +
            Item(R.drawable.ic_letter, "Letra con remates", on = s.serif) { restyle(Reader.Style(s.size, s.tone, !s.serif, s.rate)) } +
            Item(R.drawable.ic_gauge, "Velocidad de la voz", "${s.rate}×") { choose(look, "Velocidad de la voz", listOf(0.8f, 1f, 1.25f, 1.5f, 2f).map { r -> "$r×" to { restyle(Reader.Style(s.size, s.tone, s.serif, r)); if (speech?.speaking == true) tab?.web?.let { speech?.start(it, r) { m -> toast(m) } } } }, "${s.rate}×") })
    }

    override fun onPause() {
        super.onPause()
        // Con la pantalla apagada sigue leyendo; al pasar a otra aplicación, se calla.
        if ((getSystemService(Context.POWER_SERVICE) as android.os.PowerManager).isInteractive) speech?.stop()
        tab?.web?.let { it.onPause(); it.pauseTimers() } // en segundo plano no gasta batería
        save()
        if (!isPrivate) CookieManager.getInstance().flush()
    }

    override fun onTrimMemory(level: Int) {
        super.onTrimMemory(level)
        if (level >= TRIM_MEMORY_RUNNING_LOW) sleepOthers(1)
    }

    override fun onDestroy() {
        speech?.end()
        tabs.forEach { it.web?.let { w -> (w.parent as? ViewGroup)?.removeView(w); w.destroy() }; it.web = null }
        super.onDestroy()
    }

    private fun session() = File(filesDir, "pestanas.json")

    private fun save() {
        if (isPrivate) return
        val list = JSONArray()
        tabs.filter { !Address.isLocalFile(it.url) }.forEach { list.put(JSONObject().put("url", it.url).put("title", it.title).put("desktop", it.desktop)) }
        try { session().writeText(JSONObject().put("index", index - tabs.take(maxOf(index, 0)).count { Address.isLocalFile(it.url) }).put("tabs", list).toString()) } catch (ignored: java.io.IOException) {}
    }

    private fun restore() = try {
        val o = JSONObject(session().readText())
        val list = o.getJSONArray("tabs")
        for (i in 0 until list.length()) list.getJSONObject(i).let { t -> tabs.add(Tab(t.getString("url"), t.optString("title")).apply { desktop = t.optBoolean("desktop") }) }
        index = o.getInt("index").coerceIn(-1, tabs.size - 1)
    } catch (e: Exception) { tabs.clear(); index = -1 }

    private fun offerCrashReport() {
        val f = App.crashFile(this)
        if (isPrivate || !f.exists()) return
        val text = try { f.readText() } catch (e: java.io.IOException) { "" }
        f.delete()
        if (text.isNotEmpty()) ask("Bandyt se cerró por un error", "Podés copiar el detalle para que se pueda corregir. No incluye qué páginas visitaste.", "Copiar detalle", "Cerrar") { copy(text) }
    }

    // ---------- Interfaz ----------
    @SuppressLint("ClickableViewAccessibility")
    private fun build() {
        lock = icon(R.drawable.ic_search, look, "Información del sitio", look.soft) { siteInfo() }
        address = EditText(this).apply {
            hint = "Buscá o escribí una dirección"
            setHintTextColor(look.soft); setTextColor(look.text); textSize = 15f
            background = null
            setPadding(0, 0, 0, 0)
            isSingleLine = true
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            imeOptions = EditorInfo.IME_ACTION_GO or if (isPrivate) EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING else 0
            setSelectAllOnFocus(true)
            setOnEditorActionListener { _, action, event ->
                if (action == EditorInfo.IME_ACTION_GO || event?.keyCode == KeyEvent.KEYCODE_ENTER) { go(text.toString()); true } else false
            }
            setOnFocusChangeListener { _, on ->
                if (on) { setText(tab?.url ?: ""); suggest(""); reload.visibility = View.GONE; readButton.visibility = View.GONE; voice.visibility = View.VISIBLE; post { selectAll() } }
                else { suggestionsHost.visibility = View.GONE; showAddress() }
            }
            addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun afterTextChanged(s: Editable?) { if (address.hasFocus()) suggest(s.toString()) }
            })
        }
        reload = icon(R.drawable.ic_reload, look, "Recargar", look.soft) { tab?.let { t -> if (t.progress < 100) t.web?.stopLoading() else reloadTab() } }
        voice = icon(R.drawable.ic_mic, look, "Buscar por voz", look.soft) { listen() }
        readButton = icon(R.drawable.ic_read, look, "Modo lectura", look.accentInk) { if (tab?.reading == true) closeReader() else openReader() }
        val pill = row(lock, address.also { it.layoutParams = box(0, dp(48), 1f) }, readButton, reload, voice).apply { background = rounded(look.field, dp(24), look.line, dp(1)) }
        val bar = FrameLayout(this).apply { setPadding(dp(12), dp(8), dp(12), dp(7)); addView(pill, FrameLayout.LayoutParams(FILL, dp(48))) }
        progress = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply {
            max = 100; progressTintList = android.content.res.ColorStateList.valueOf(look.accent); visibility = View.INVISIBLE
        }
        findText = EditText(this).apply {
            hint = "Buscar en la página"; setHintTextColor(look.soft); setTextColor(look.text); textSize = 15f; background = null; isSingleLine = true
            imeOptions = EditorInfo.IME_ACTION_SEARCH
            setOnEditorActionListener { _, _, _ -> tab?.web?.findNext(true); hideKeyboard(); true }
            addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
                override fun afterTextChanged(s: Editable?) { tab?.web?.findAllAsync(s.toString()) }
            })
        }
        findCount = label("", look, 13f, look.soft)
        finder = row(findText.also { it.layoutParams = box(0, dp(48), 1f).gaps(l = dp(16)) }, findCount,
            icon(R.drawable.ic_back, look, "Anterior") { tab?.web?.findNext(false) }, icon(R.drawable.ic_forward, look, "Siguiente") { tab?.web?.findNext(true) },
            icon(R.drawable.ic_close, look, "Cerrar") { closeFinder() }).apply { visibility = View.GONE }
        top = column(bar, finder, progress.also { it.layoutParams = box(FILL, dp(3)) }).apply { setBackgroundColor(look.frame) }

        stage = FrameLayout(this).apply { setBackgroundColor(look.page) }
        suggestions = column().apply { setPadding(0, dp(6), 0, dp(12)) }
        suggestionsHost = ScrollView(this).apply { setBackgroundColor(look.page); visibility = View.GONE; isClickable = true; addView(suggestions, ViewGroup.LayoutParams(FILL, WRAP)) }

        homeButton = NavButton(this, look, R.drawable.ic_home, "Inicio") { showHome() }
        searchButton = NavButton(this, look, R.drawable.ic_search, "Buscar") { startSearch() }
        tabsButton = NavButton(this, look, 0, "Pestañas", number = true) { showTabs() }
        tabsButton.setOnLongClickListener { open(""); true }
        bottom = row(homeButton, searchButton, tabsButton, NavButton(this, look, R.drawable.ic_menu, "Menú") { menu() }).apply { setBackgroundColor(look.frame) }
        for (i in 0 until bottom.childCount) bottom.getChildAt(i).layoutParams = box(0, dp(62), 1f)

        val middle = FrameLayout(this).apply { addView(stage, FrameLayout.LayoutParams(FILL, FILL)); addView(suggestionsHost, FrameLayout.LayoutParams(FILL, FILL)) }
        playButton = icon(R.drawable.ic_play, look, "Escuchar", look.accentInk) { speak() }
        readerBar = row(playButton, icon(R.drawable.ic_minus, look, "Letra más chica") { readerStyle().let { if (it.size > Reader.sizes.first) restyle(Reader.Style(it.size - 1, it.tone, it.serif, it.rate)) } },
            icon(R.drawable.ic_plus, look, "Letra más grande") { readerStyle().let { if (it.size < Reader.sizes.last) restyle(Reader.Style(it.size + 1, it.tone, it.serif, it.rate)) } },
            icon(R.drawable.ic_settings, look, "Opciones de lectura") { readerMenu() }, icon(R.drawable.ic_close, look, "Salir del modo lectura") { closeReader() }).apply { setBackgroundColor(look.raised); visibility = View.GONE }
        for (i in 0 until readerBar.childCount) readerBar.getChildAt(i).layoutParams = box(0, dp(50), 1f)
        main = column(top, middle.also { it.layoutParams = box(FILL, 0, 1f) }, readerBar, bottom).apply { setBackgroundColor(look.frame) }
        root = FrameLayout(this).apply { isFocusable = true; isFocusableInTouchMode = true; addView(main, FrameLayout.LayoutParams(FILL, FILL)) }
        // Con el teclado abierto, la barra de abajo deja su lugar.
        root.viewTreeObserver.addOnGlobalLayoutListener {
            val visible = android.graphics.Rect().also { root.getWindowVisibleDisplayFrame(it) }
            val typing = root.rootView.height - visible.bottom > dp(160)
            val wanted = if (typing || fullscreen != null) View.GONE else View.VISIBLE
            if (bottom.visibility != wanted) bottom.visibility = wanted
        }
        setContentView(root)
    }

    private fun showAddress() {
        val t = tab ?: return
        if (address.hasFocus()) return
        address.setText(if (t.isStart) "" else Address.pretty(t.url))
        val secure = t.url.startsWith("https://")
        lock.setImageResource(if (t.isStart) (if (isPrivate) R.drawable.ic_mask else R.drawable.ic_search) else if (secure) R.drawable.ic_lock else R.drawable.ic_unlock)
        lock.imageTintList = android.content.res.ColorStateList.valueOf(if (t.isStart || secure) look.soft else look.warn)
        top.visibility = if (t.isStart) View.GONE else View.VISIBLE
        reload.visibility = View.VISIBLE
        readButton.visibility = if (!t.isStart && t.problem == null && (t.article || t.reading)) View.VISIBLE else View.GONE
        readerBar.visibility = if (t.reading && t.problem == null && !t.isStart) View.VISIBLE else View.GONE
        voice.visibility = View.GONE
        reload.setImageResource(if (t.progress < 100) R.drawable.ic_close else R.drawable.ic_reload)
        progress.progress = t.progress
        progress.visibility = if (t.progress < 100) View.VISIBLE else View.INVISIBLE
        homeButton.active(t.isStart)
        searchButton.active(false)
        tabsButton.count.text = if (tabs.size > 99) ":D" else tabs.size.toString()
    }

    /** Quita el foco de la barra sin que Android se lo devuelva. */
    private fun dropFocus() { address.clearFocus(); root.requestFocus() }

    private fun startSearch() {
        closePanels()
        top.visibility = View.VISIBLE
        homeButton.active(false)
        searchButton.active(true)
        address.requestFocus()
        address.post { (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).showSoftInput(address, 0) }
    }

    /** Usa el reconocedor de voz que tenga el teléfono: Bandyt no escucha ni pide el micrófono. */
    private fun listen() {
        val ask = Intent(android.speech.RecognizerIntent.ACTION_RECOGNIZE_SPEECH)
            .putExtra(android.speech.RecognizerIntent.EXTRA_LANGUAGE_MODEL, android.speech.RecognizerIntent.LANGUAGE_MODEL_WEB_SEARCH)
            .putExtra(android.speech.RecognizerIntent.EXTRA_PROMPT, "¿Qué querés buscar?")
        try { @Suppress("DEPRECATION") startActivityForResult(ask, VOICE) } catch (e: ActivityNotFoundException) { toast("Este teléfono no tiene reconocimiento de voz") }
    }

    /** Pone en pantalla lo que corresponde a la pestaña elegida. */
    private fun render() {
        val t = tab ?: return
        val web = t.web
        if (web != null && !t.isStart) {
            if (web.parent !== stage) { (web.parent as? ViewGroup)?.removeView(web); stage.addView(web, 0, FrameLayout.LayoutParams(FILL, FILL)) }
        }
        for (i in stage.childCount - 1 downTo 0) stage.getChildAt(i).let { if (it !== web || t.isStart) stage.removeView(it) }
        overlay = null
        val p = t.problem
        if (t.isStart) overlay = startPage() else if (p != null) overlay = problemPage(p)
        overlay?.let { stage.addView(it, FrameLayout.LayoutParams(FILL, FILL)) }
        showAddress()
    }

    private fun startPage(): View {
        val inner = column().apply { gravity = Gravity.CENTER_HORIZONTAL; setPadding(dp(18), dp(8), dp(18), dp(28)) }
        val header = row(icon(R.drawable.ic_settings, look, "Ajustes", look.soft) { settings() }, View(this).also { it.layoutParams = box(0, 1, 1f) })
        if (isPrivate) header.addView(row(tinted(R.drawable.ic_mask, look.text).also { it.layoutParams = box(dp(18), dp(18)).gaps(r = dp(8)) }, label("Privada", look, 13.5f, look.text, true)).apply { background = rounded(look.raised, dp(17)); setPadding(dp(14), dp(7), dp(16), dp(7)) })
        else if (Build.VERSION.SDK_INT >= 28) header.addView(icon(R.drawable.ic_mask, look, "Ventana privada", look.soft) { openPrivate(null) })
        inner.addView(header, box(FILL, dp(48)))

        inner.addView(ImageView(this).apply { setImageResource(if (look.dark) R.drawable.logo_noche else R.drawable.logo_dia); adjustViewBounds = true; contentDescription = "Bandyt" }, box(dp(236), WRAP).gaps(t = dp(26)))

        val hint = label("Buscá o abrí un sitio", look, 16.5f, look.soft).also { it.layoutParams = box(0, WRAP, 1f) }
        val search = row(tinted(R.drawable.ic_search, look.text).also { it.layoutParams = box(dp(23), dp(23)).gaps(l = dp(22), r = dp(14)) }, hint, icon(R.drawable.ic_mic, look, "Buscar por voz") { listen() }).apply {
            background = pressable(look, rounded(look.field, dp(32), look.line, dp(1)), dp(32))
            setPadding(0, 0, dp(10), 0)
            elevation = dp(3).toFloat()
            contentDescription = "Buscá o escribí una dirección"
            setOnClickListener { startSearch() }
        }
        inner.addView(search, box(FILL, dp(64)).gaps(t = dp(30)))

        if (isPrivate) {
            inner.addView(column(label("Al cerrar esta ventana se borra todo", look, 16f, look.text, true, 2),
                label("El historial, las cookies y los datos de los sitios. Las descargas y los marcadores que guardes quedan. Tu proveedor de internet y los sitios que visites pueden ver tu actividad igual.", look, 14f, look.soft, lines = 8).also { it.layoutParams = box(FILL, WRAP).gaps(t = dp(6)) }).apply {
                background = rounded(look.tile, dp(20)); setPadding(dp(20), dp(18), dp(20), dp(20))
            }, box(FILL, WRAP).gaps(t = dp(22)))
        } else {
            val chips = row()
            fun chip(iconRes: Int, name: String, action: () -> Unit) = chips.addView(row(tinted(iconRes, look.accentInk).also { it.layoutParams = box(dp(19), dp(19)).gaps(r = dp(8)) }, label(name, look, 14f, look.text, true)).apply {
                gravity = Gravity.CENTER; background = pressable(look, rounded(look.tile, dp(22)), dp(22)); setOnClickListener { action() }
            }, box(0, dp(46), 1f).gaps(l = if (chips.childCount == 0) 0 else dp(8)))
            chip(R.drawable.ic_star, "Marcadores") { library(LibraryActivity.BOOKMARKS) }
            chip(R.drawable.ic_history, "Historial") { library(LibraryActivity.HISTORY) }
            inner.addView(chips, box(FILL, WRAP).gaps(t = dp(14)))
            if (Sync.linked(this)) inner.addView(row(tinted(R.drawable.ic_zap, look.accentInk).also { it.layoutParams = box(dp(19), dp(19)).gaps(r = dp(8)) }, label("Preguntarle a Quickzap", look, 14f, look.text, true)).apply {
                gravity = Gravity.CENTER; background = pressable(look, rounded(look.tile, dp(22)), dp(22)); setOnClickListener { askQuickzap() }
            }, box(FILL, dp(46)).gaps(t = dp(8)))

            val tiles = store.tiles()
            if (tiles.isNotEmpty()) {
                inner.addView(heading("Tus sitios"), box(FILL, WRAP).gaps(t = dp(28), b = dp(4)))
                val side = (resources.displayMetrics.widthPixels - dp(36)) / 4
                for (line in tiles.chunked(4)) {
                    val r = row().apply { gravity = Gravity.TOP }
                    line.forEach { e ->
                        val name = Address.pretty(e.url)
                        r.addView(column(badge(e.url, look, 54, 18), label(name.substringBefore('.').replaceFirstChar { it.uppercase() }, look, 12.5f, look.soft).also { it.layoutParams = box(WRAP, WRAP).gaps(t = dp(7)) }).apply {
                            gravity = Gravity.CENTER_HORIZONTAL
                            setPadding(dp(4), dp(10), dp(4), dp(8))
                            background = pressable(look, null, dp(18))
                            contentDescription = e.title.ifEmpty { name }
                            setOnClickListener { load(e.url) }
                            setOnLongClickListener {
                                sheet(look, name, listOf(Item(R.drawable.ic_plus, "Abrir en pestaña nueva") { open(e.url) }, Item(R.drawable.ic_trash, "Quitar de inicio") { store.removeBookmark(e.url); store.removeHistory(e.url); render() })); true
                            }
                        }, box(side, WRAP))
                    }
                    inner.addView(r, box(FILL, WRAP))
                }
            }
            val recent = if (prefs.rememberHistory) store.recent() else emptyList()
            if (recent.isNotEmpty()) {
                inner.addView(heading("Recientes"), box(FILL, WRAP).gaps(t = dp(22), b = dp(8)))
                val card = column().apply { background = rounded(look.tile, dp(20)); clipToOutline = true; setPadding(0, dp(6), 0, dp(6)) }
                recent.forEach { e -> card.addView(siteRow(e, "") { load(e.url) }, box(FILL, WRAP)) }
                inner.addView(card, box(FILL, WRAP))
            }
        }
        // Resplandor propio de Bandyt detrás de la búsqueda.
        val glow = View(this).apply { background = android.graphics.drawable.GradientDrawable(android.graphics.drawable.GradientDrawable.Orientation.TOP_BOTTOM, intArrayOf(look.frame, look.glow, look.page)) }
        val content = FrameLayout(this).apply { addView(glow, FrameLayout.LayoutParams(FILL, dp(330))); addView(inner, FrameLayout.LayoutParams(FILL, WRAP)) }
        return ScrollView(this).apply { isFillViewport = true; isVerticalScrollBarEnabled = false; setBackgroundColor(look.page); addView(content, ViewGroup.LayoutParams(FILL, WRAP)) }
    }

    private fun heading(text: String) = label(text, look, 15f, look.text, true)

    private fun siteRow(e: Entry, detail: String, action: () -> Unit) = row(badge(e.url, look, 38, 12), column(label(e.title.ifEmpty { Address.pretty(e.url) }, look, 15f), label(detail + Address.pretty(e.url), look, 12.5f, look.soft)).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(14)) }).apply {
        setPadding(dp(16), dp(9), dp(16), dp(9)); background = pressable(look, null, 0); setOnClickListener { action() }
    }

    private fun problemPage(p: Problem): View {
        val box = column(ImageView(this).apply { setImageResource(R.drawable.ic_warning); imageTintList = android.content.res.ColorStateList.valueOf(look.warn) }.also { it.layoutParams = box(dp(38), dp(38)) },
            label(p.title, look, 21f, look.text, true, 3).also { it.layoutParams = box(FILL, WRAP).gaps(t = dp(14)) },
            label(p.text, look, 15f, look.soft, lines = 9).also { it.layoutParams = box(FILL, WRAP).gaps(t = dp(8), b = dp(22)) },
            button("Reintentar", look, true) { reloadTab() }.also { it.layoutParams = box(FILL, WRAP) })
        if (p.action != null) box.addView(button(p.action, look) { p.run?.invoke() }, box(FILL, WRAP).gaps(t = dp(10)))
        box.setPadding(dp(28), dp(28), dp(28), dp(28))
        box.gravity = Gravity.CENTER_VERTICAL
        return ScrollView(this).apply { isFillViewport = true; setBackgroundColor(look.page); addView(box, ViewGroup.LayoutParams(FILL, WRAP)) }
    }

    private fun suggest(text: String) {
        suggestions.removeAllViews()
        suggestionsHost.visibility = View.VISIBLE
        val q = text.trim()
        val typed = q.isNotEmpty() && q != tab?.url
        fun add(iconRes: Int, title: String, detail: String, action: () -> Unit) {
            val face = FrameLayout(this).apply { background = rounded(look.tile, dp(12)); addView(tinted(iconRes, look.accentInk), FrameLayout.LayoutParams(dp(19), dp(19), Gravity.CENTER)) }
            val texts = column(label(title, look, 15f), label(detail, look, 12.5f, look.soft)).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(14)) }
            suggestions.addView(row(face.also { it.layoutParams = box(dp(38), dp(38)) }, texts).apply { setPadding(dp(16), dp(9), dp(16), dp(9)); background = pressable(look, null, 0); setOnClickListener { action() } }, box(FILL, WRAP))
        }
        if (typed) {
            Address.parse(q)?.let { direct -> add(R.drawable.ic_external, q, "Ir a la página") { load(direct) } }
            add(R.drawable.ic_search, q, "Buscar con ${Address.engine(prefs.engine).name}") { load(Address.search(q, prefs.engine)) }
        }
        if (isPrivate) return
        val known = if (typed) store.suggest(q) else store.recent()
        if (!typed && known.isNotEmpty()) suggestions.addView(heading("Recientes"), box(FILL, WRAP).gaps(dp(18), dp(12), dp(18), dp(4)))
        known.forEach { e -> suggestions.addView(siteRow(e, "") { load(e.url) }, box(FILL, WRAP)) }
    }

    // ---------- Pestañas ----------
    private fun open(url: String, background: Boolean = false) {
        val t = Tab(url)
        tabs.add(if (index < 0) 0 else index + 1, t)
        if (background) { showAddress(); toast("Se abrió en otra pestaña") } else show(tabs.indexOf(t))
    }

    private fun show(i: Int) {
        val next = tabs.getOrNull(i) ?: return
        val old = tab
        if (old !== next) speech?.stop()
        if (old !== next && old != null) { snapshot(old); old.web?.onPause() }
        closeFinder()
        index = i
        next.lastUsed = System.currentTimeMillis()
        if (!next.isStart && next.web == null) wake(next)
        next.web?.onResume()
        sleepOthers(if (lowMemory()) 1 else 3)
        dropFocus()
        render()
    }

    private fun lowMemory() = (getSystemService(Context.ACTIVITY_SERVICE) as android.app.ActivityManager).isLowRamDevice

    /** Deja vivas solo las últimas pestañas usadas: cada página es lo que más memoria ocupa. */
    private fun sleepOthers(keep: Int) {
        tabs.filter { it.web != null && it !== tab }.sortedByDescending { it.lastUsed }.drop(keep - 1).forEach { sleep(it) }
    }

    private fun sleep(t: Tab) {
        val w = t.web ?: return
        t.state = Bundle().also { w.saveState(it) }
        t.web = null
        t.reading = false
        t.progress = 100
        (w.parent as? ViewGroup)?.removeView(w)
        w.destroy()
    }

    private fun wake(t: Tab) {
        val w = create(t)
        t.web = w
        val s = t.state
        t.state = null
        if (s == null || w.restoreState(s) == null) navigate(t, t.url)
    }

    private fun close(t: Tab) {
        val i = tabs.indexOf(t)
        if (i < 0) return
        val current = tab === t
        tabs.removeAt(i)
        t.web?.let { (it.parent as? ViewGroup)?.removeView(it); it.destroy() }
        t.web = null
        if (tabs.isEmpty()) { index = -1; if (isPrivate) finishAndRemoveTask() else open(""); return }
        if (i < index || (current && index >= tabs.size)) index--
        if (current) show(index.coerceIn(0, tabs.size - 1)) else showAddress()
    }

    /** Miniatura chica (unos 100 KB) para reconocer la pestaña. */
    private fun snapshot(t: Tab) {
        val w = t.web ?: return
        if (w.width <= 0 || w.height <= 0 || t.problem != null) return
        try {
            val scale = 240f / w.width
            val height = (w.height * scale).toInt().coerceIn(1, 330)
            val b = Bitmap.createBitmap(240, height, Bitmap.Config.RGB_565)
            val c = android.graphics.Canvas(b)
            c.drawColor(Color.WHITE)
            c.scale(scale, scale)
            c.translate(-w.scrollX.toFloat(), -w.scrollY.toFloat())
            w.draw(c)
            t.preview = b
        } catch (ignored: RuntimeException) {
        } catch (ignored: OutOfMemoryError) {
        }
    }

    private fun tabCard(t: Tab): View {
        val on = t === tab
        val face = if (t.isStart) tinted(R.drawable.ic_home, look.soft) else if (t.icon != null) ImageView(this).apply { setImageBitmap(t.icon) } else tinted(R.drawable.ic_window, look.soft)
        val head = row(face.also { it.layoutParams = box(dp(18), dp(18)).gaps(l = dp(12)) },
            label(if (t.isStart) "Inicio" else t.title.ifEmpty { Address.pretty(t.url) }, look, 13f, look.text, on).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(8)) },
            icon(R.drawable.ic_close, look, "Cerrar pestaña", look.soft) { close(t); if (tabs.isNotEmpty() && !isFinishing) showTabs() }.also { it.layoutParams = box(dp(44), dp(42)) })
        val view = FrameLayout(this).apply { setBackgroundColor(look.page) }
        val shot = t.preview
        if (!t.isStart && shot != null) view.addView(ImageView(this).apply { setImageBitmap(shot); scaleType = ImageView.ScaleType.MATRIX
            addOnLayoutChangeListener { v, l, _, r, _, _, _, _, _ -> (v as ImageView).imageMatrix = android.graphics.Matrix().apply { val k = (r - l) / shot.width.toFloat(); setScale(k, k) } } }, FrameLayout.LayoutParams(FILL, FILL))
        else view.addView(if (t.isStart) ImageView(this).apply { setImageResource(if (look.dark) R.drawable.marca_noche else R.drawable.marca_dia) } else badge(t.url, look, 54, 18), FrameLayout.LayoutParams(dp(if (t.isStart) 76 else 54), dp(if (t.isStart) 64 else 54), Gravity.CENTER))
        return column(head, view.also { it.layoutParams = box(FILL, 0, 1f).gaps(dp(3), 0, dp(3), dp(3)) }).apply {
            background = rounded(look.raised, dp(18), if (on) look.accent else look.line, dp(if (on) 2 else 1))
            clipToOutline = true
            contentDescription = if (t.isStart) "Inicio" else t.title
            setOnClickListener { closePanels(); show(tabs.indexOf(t)) }
        }
    }

    private fun showTabs() {
        dropFocus()
        hideKeyboard()
        closePanels()
        tab?.let { snapshot(it) }
        val list = column().apply { setPadding(dp(8), dp(4), dp(8), dp(16)) }
        val columns = if (resources.displayMetrics.widthPixels > dp(560)) 3 else 2
        tabs.toList().chunked(columns).forEach { line ->
            val r = row()
            line.forEach { r.addView(tabCard(it), box(0, dp(216), 1f).gaps(dp(6), dp(6), dp(6), dp(6))) }
            repeat(columns - line.size) { r.addView(View(this), box(0, 1, 1f).gaps(dp(6), 0, dp(6), 0)) }
            list.addView(r, box(FILL, WRAP))
        }
        val head = row(icon(R.drawable.ic_back, look, "Volver") { closePanels() }, label(if (tabs.size == 1) "1 pestaña" else "${tabs.size} pestañas", look, 20f, look.text, true).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(6)) }).apply { setPadding(dp(6), dp(6), dp(6), dp(4)) }
        if (tabs.size > 1) head.addView(icon(R.drawable.ic_trash, look, "Cerrar todas", look.soft) {
            ask("¿Cerrar todas las pestañas?", "Se cierran ${tabs.size}.", "Cerrar todas", look = look) { tabs.toList().forEach { close(it) }; closePanels() }
        })
        val actions = row(button("Pestaña nueva", look, true) { closePanels(); open("") }.also { it.layoutParams = box(0, WRAP, 1f) })
        if (!isPrivate && Build.VERSION.SDK_INT >= 28) actions.addView(button("Privada", look) { closePanels(); openPrivate(null) }, box(0, WRAP, 1f).gaps(l = dp(10)))
        actions.setPadding(dp(14), dp(10), dp(14), dp(14))
        val scroll = ScrollView(this).apply { addView(list, ViewGroup.LayoutParams(FILL, WRAP)) }
        tabsPanel = column(head, scroll.also { it.layoutParams = box(FILL, 0, 1f) }, actions).apply { setBackgroundColor(look.frame); isClickable = true }
        root.addView(tabsPanel, FrameLayout.LayoutParams(FILL, FILL))
    }

    private fun openPrivate(url: String?) = startActivity(Intent(this, PrivateActivity::class.java).apply { if (url != null) putExtra(OPEN, url) })
    private fun settings() = if (isPrivate) toast("Los ajustes se cambian desde la ventana normal") else startActivity(Intent(this, SettingsActivity::class.java))

    private fun closePanels(): Boolean {
        val p = tabsPanel ?: return false
        root.removeView(p)
        tabsPanel = null
        return true
    }

    // ---------- Navegación ----------
    private fun go(text: String) { if (text.isNotBlank()) load(Address.resolve(text, prefs.engine)) }

    private fun load(url: String) {
        val t = tab ?: return
        hideKeyboard()
        dropFocus()
        suggestionsHost.visibility = View.GONE
        t.url = url
        t.title = ""
        if (t.web == null) t.web = create(t)
        navigate(t, url)
        render()
    }

    /** Toda carga pedida por la interfaz pasa por acá. */
    private fun navigate(t: Tab, url: String) {
        t.problem = null
        t.url = url
        val w = t.web ?: return
        w.onResume()
        w.loadUrl(secured(t, url))
    }

    /** Pasa http a https, salvo en la red local o donde ya aceptaste entrar sin cifrar. */
    private fun secured(t: Tab, url: String): String {
        val host = Address.host(url)
        if (!url.startsWith("http://") || !prefs.httpsFirst || Address.isLocal(host) || host in plain) return url
        t.upgrading = host
        return "https://" + url.substring(7)
    }

    private fun reloadTab() {
        val t = tab ?: return
        val p = t.problem
        t.problem = null
        if (t.web == null) { t.web = create(t); navigate(t, p?.url ?: t.url) } else if (p != null) navigate(t, p.url) else t.web?.reload()
        render()
    }

    /** Va al inicio sin perder la página que estabas viendo: queda en su pestaña. */
    private fun showHome() {
        dropFocus()
        hideKeyboard()
        if (tab?.isStart == true) return showAddress()
        val i = tabs.indexOfFirst { it.isStart }
        if (i >= 0) show(i) else open("")
    }

    private fun goHome() {
        val t = tab ?: return
        t.web?.let { (it.parent as? ViewGroup)?.removeView(it); it.destroy() }
        t.web = null; t.state = null; t.url = ""; t.title = ""; t.icon = null; t.progress = 100; t.problem = null
        hideKeyboard()
        dropFocus()
        render()
    }

    private fun goBack(): Boolean {
        val t = tab ?: return false
        val w = t.web
        if (t.problem != null) {
            t.problem = null
            if (w != null && w.canGoBack()) { w.goBack(); render() } else goHome()
            return true
        }
        if (w != null && w.canGoBack()) { w.goBack(); return true }
        if (t.outside) { close(t); moveTaskToBack(true); return true }
        if (!t.isStart) { if (tabs.size > 1) close(t) else goHome(); return true }
        return false
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        when {
            fullscreen != null -> leaveFullscreen()
            closePanels() -> {}
            address.hasFocus() -> { hideKeyboard(); dropFocus() }
            finder.visibility == View.VISIBLE -> closeFinder()
            tab?.reading == true -> closeReader()
            goBack() -> {}
            isPrivate -> finishAndRemoveTask()
            else -> moveTaskToBack(true)
        }
    }

    private fun hideKeyboard() { (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(root.windowToken, 0) }

    // ---------- Motor ----------
    @SuppressLint("SetJavaScriptEnabled")
    private fun create(t: Tab): WebView {
        val w = WebView(this)
        w.setBackgroundColor(Color.WHITE)
        val s = w.settings
        if (ownAgent.isEmpty()) {
            ownAgent = s.userAgentString
            fixedAgent = ownAgent.replace("; wv)", ")").replace(Regex(" Version/\\d+\\.\\d+"), "")
        }
        s.userAgentString = agent(t, t.url)
        s.javaScriptEnabled = true
        s.domStorageEnabled = true
        @Suppress("DEPRECATION") run { s.databaseEnabled = true }
        s.setSupportZoom(true); s.builtInZoomControls = true; s.displayZoomControls = false
        s.useWideViewPort = true; s.loadWithOverviewMode = true
        s.setSupportMultipleWindows(true)
        s.javaScriptCanOpenWindowsAutomatically = false
        s.allowFileAccess = false; s.allowContentAccess = false
        s.mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
        s.mediaPlaybackRequiresUserGesture = true
        s.safeBrowsingEnabled = true
        s.textZoom = prefs.textZoom
        if (Build.VERSION.SDK_INT >= 33) s.isAlgorithmicDarkeningAllowed = prefs.darkPages
        CookieManager.getInstance().setAcceptThirdPartyCookies(w, prefs.thirdPartyCookies)
        w.webViewClient = Client(t)
        w.webChromeClient = Chrome(t)
        w.setDownloadListener { url, _, disposition, type, size -> download(url, disposition, type, size, w.settings.userAgentString) }
        w.setFindListener { active, total, _ -> findCount.text = if (findText.text.isEmpty()) "" else if (total == 0) "0" else "${active + 1} de $total" }
        w.setOnLongClickListener { pressed(w) }
        return w
    }

    /** Google compara la identificación con otras señales: ahí va la del componente, sin retocar. */
    private fun agent(t: Tab, url: String) = when {
        Address.isGoogleLogin(url) -> ownAgent
        t.desktop -> fixedAgent.replace(Regex("\\(Linux; Android[^)]*\\)"), "(X11; Linux x86_64)").replace(" Mobile ", " ")
        else -> fixedAgent
    }

    private inner class Client(val t: Tab) : WebViewClient() {
        override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
            val url = request.url.toString()
            if (!request.isForMainFrame) return false
            when (request.url.scheme?.lowercase()) {
                "http", "https" -> {}
                "about", "blob", "data" -> return false
                "bandyt" -> { if (!isPrivate && request.hasGesture()) link(url); return true }
                else -> { external(url, request.hasGesture()); return true }
            }
            val host = Address.host(url)
            if (url.startsWith("http://") && t.upgrading == host && host !in plain) { fail(insecure(url, host)); return true } // el sitio devuelve a http
            val safe = secured(t, url)
            val wanted = agent(t, url)
            if (view.settings.userAgentString != wanted) { view.settings.userAgentString = wanted; view.loadUrl(safe); return true }
            if (safe != url) { view.loadUrl(safe); return true }
            return false
        }

        override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? {
            Opened.answer(this@BrowserActivity, request.url.toString())?.let { return it }
            if (!blocking || request.isForMainFrame || filter.excepted(t.pageHost, exceptions) || !filter.blocks(request, t.pageHost)) return null
            t.blocked.incrementAndGet()
            return filter.empty()
        }

        private fun clean(view: WebView, url: String, first: Boolean) {
            if (blocking && prefs.hideAds && t.web === view && t.problem == null) filter.clean(view, url, first)
        }

        override fun onPageCommitVisible(view: WebView, url: String) = clean(view, url, true)

        override fun onPageStarted(view: WebView, url: String, favicon: Bitmap?) {
            t.pageHost = Address.host(url)
            t.blocked.set(0)
            t.article = false
            if (t.reading) { t.reading = false; if (t === tab) speech?.stop() }
            t.icon = null
            t.progress = 5
            if (url != "about:blank") t.url = url
            if (t === tab) { if (t.problem == null && overlay != null) render(); showAddress() }
            if (Address.isGoogleLogin(url) && t === tab) toast("Google suele rechazar el inicio de sesión acá. Si pasa: Menú, Abrir en otro navegador.")
        }

        override fun onPageFinished(view: WebView, url: String) {
            t.progress = 100
            if (t.problem == null) t.upgrading = ""
            t.title = view.title ?: ""
            if (t === tab) showAddress()
            if (url.startsWith("http") && t.problem == null) Reader.probe(view) { yes -> if (t.web === view && view.url == url) { t.article = yes; if (t === tab) showAddress() } }
            // Muchos anuncios llegan después de la página: se revisa dos veces más y listo.
            clean(view, url, false)
            for (wait in longArrayOf(1500, 5000)) Filter.later(wait) { if (t.web === view && view.url == url) clean(view, url, false) }
        }

        override fun doUpdateVisitedHistory(view: WebView, url: String, isReload: Boolean) {
            if (url == "about:blank") return
            t.url = url
            t.pageHost = Address.host(url)
            if (t === tab) showAddress()
            if (!isPrivate && !isReload && prefs.rememberHistory && !Address.isLocalFile(t.url) && t.problem == null && url.startsWith("http")) store.visit(url, view.title?.takeIf { it != url } ?: "")
        }

        private fun fail(p: Problem) {
            t.problem = p
            t.url = p.url
            t.progress = 100
            if (t === tab) render()
        }

        private fun insecure(url: String, host: String) = Problem("Este sitio no cifra la conexión", "$host no admite HTTPS. Otras personas en tu red podrían ver o cambiar lo que envíes y recibas. No pongas contraseñas ni datos de pago.",
            url, "Entrar igual") { plain.add(host); navigate(t, "http://" + url.substringAfter("://")); render() }

        override fun onReceivedError(view: WebView, request: WebResourceRequest, error: WebResourceError) {
            if (!request.isForMainFrame) return
            val url = request.url.toString()
            val host = Address.host(url)
            val code = error.errorCode
            if (code == ERROR_UNSUPPORTED_SCHEME) return
            if (t.upgrading == host && code != ERROR_HOST_LOOKUP) { t.upgrading = ""; return fail(insecure("http://" + url.substringAfter("://"), host)) }
            t.upgrading = ""
            fail(when (code) {
                ERROR_HOST_LOOKUP -> Problem("No se encontró el sitio", "Revisá que ${Address.pretty(url)} esté bien escrito y que tengas conexión a internet.", url)
                ERROR_TIMEOUT -> Problem("El sitio tarda demasiado", "${Address.pretty(url)} no respondió a tiempo.", url)
                ERROR_CONNECT -> Problem("No se pudo conectar", "${Address.pretty(url)} rechazó la conexión o no tenés internet.", url)
                ERROR_UNSAFE_RESOURCE -> Problem("Sitio peligroso", "Google Safe Browsing marcó este sitio como engañoso o dañino.", url)
                else -> Problem("No se pudo cargar la página", error.description.toString(), url)
            })
        }

        @SuppressLint("WebViewClientOnReceivedSslError")
        override fun onReceivedSslError(view: WebView, handler: SslErrorHandler, error: SslError) {
            val host = Address.host(error.url ?: "")
            if (host in trusted) return handler.proceed()
            handler.cancel()
            if (host != Address.host(t.url) && host != t.pageHost) return
            fail(Problem("La conexión no es segura", "El certificado de $host no es válido. Alguien podría estar haciéndose pasar por el sitio, o el sitio está mal configurado.", error.url, "Entrar igual, con riesgo") {
                ask("¿Entrar igual?", "Lo que escribas en $host podría verlo otra persona.", "Entrar") { trusted.add(host); reloadTab() }
            })
        }

        override fun onReceivedHttpAuthRequest(view: WebView, handler: HttpAuthHandler, host: String, realm: String) {
            val user = EditText(this@BrowserActivity).apply { hint = "Usuario"; isSingleLine = true }
            val pass = EditText(this@BrowserActivity).apply { hint = "Contraseña"; inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD }
            val form = column(user, pass).apply { setPadding(dp(22), dp(6), dp(22), 0) }
            AlertDialog.Builder(this@BrowserActivity).setTitle("Iniciar sesión").setMessage("$host pide usuario y contraseña.").setView(form)
                .setPositiveButton("Entrar") { _, _ -> handler.proceed(user.text.toString(), pass.text.toString()) }
                .setNegativeButton("Cancelar") { _, _ -> handler.cancel() }.setOnCancelListener { handler.cancel() }.show().soften(look)
        }

        override fun onRenderProcessGone(view: WebView, detail: RenderProcessGoneDetail): Boolean {
            // Se cayó la página, no el navegador. Todas las que compartían proceso avisan por su lado.
            (view.parent as? ViewGroup)?.removeView(view)
            view.destroy()
            t.web = null
            t.progress = 100
            t.problem = Problem("La página dejó de funcionar", if (detail.didCrash()) "Tuvo un error." else "El teléfono necesitaba memoria.", t.url)
            if (t === tab) render()
            return true
        }
    }

    private inner class Chrome(val t: Tab) : WebChromeClient() {
        override fun onProgressChanged(view: WebView, value: Int) { t.progress = value; if (t === tab) showAddress() }
        override fun onReceivedTitle(view: WebView, title: String) {
            t.title = title
            if (!isPrivate && prefs.rememberHistory && !Address.isLocalFile(t.url) && t.problem == null && t.url.startsWith("http") && view.url == t.url) store.visit(t.url, title)
        }
        override fun onReceivedIcon(view: WebView, icon: Bitmap) { t.icon = icon }

        override fun onCreateWindow(view: WebView, dialog: Boolean, gesture: Boolean, result: Message): Boolean {
            if (!gesture) { toast("Se bloqueó una ventana emergente de ${Address.pretty(t.url)}"); return false }
            val n = Tab("about:blank")
            n.web = create(n)
            (result.obj as WebView.WebViewTransport).webView = n.web
            result.sendToTarget()
            tabs.add(index + 1, n)
            show(tabs.indexOf(n))
            return true
        }
        override fun onCloseWindow(window: WebView) { close(t) }

        override fun onShowCustomView(view: View, callback: CustomViewCallback) {
            if (fullscreen != null) return callback.onCustomViewHidden()
            fullscreen = view
            fullscreenDone = callback
            root.addView(view, FrameLayout.LayoutParams(FILL, FILL))
            main.visibility = View.INVISIBLE
            view.setBackgroundColor(Color.BLACK)
            requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_FULLSCREEN or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        }
        override fun onHideCustomView() = leaveFullscreen()

        override fun onShowFileChooser(view: WebView, callback: ValueCallback<Array<Uri>>, params: FileChooserParams): Boolean {
            files?.onReceiveValue(null)
            files = callback
            return try {
                val pick = params.createIntent()
                if (params.mode == FileChooserParams.MODE_OPEN_MULTIPLE) pick.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
                @Suppress("DEPRECATION") startActivityForResult(pick, FILES)
                true
            } catch (e: ActivityNotFoundException) { files = null; toast("No hay una aplicación para elegir archivos"); false }
        }

        override fun onPermissionRequest(request: PermissionRequest) {
            val wanted = request.resources.filter { it == PermissionRequest.RESOURCE_VIDEO_CAPTURE || it == PermissionRequest.RESOURCE_AUDIO_CAPTURE }
            if (wanted.isEmpty()) return request.deny()
            val names = wanted.joinToString(" y ") { if (it == PermissionRequest.RESOURCE_VIDEO_CAPTURE) "la cámara" else "el micrófono" }
            ask("¿Permitir $names?", "${Address.pretty(request.origin.toString())} quiere usar $names mientras tengas abierta esta página.", "Permitir", "No", onNo = { request.deny() }) {
                need(wanted.map { if (it == PermissionRequest.RESOURCE_VIDEO_CAPTURE) Manifest.permission.CAMERA else Manifest.permission.RECORD_AUDIO }) { ok -> if (ok) request.grant(wanted.toTypedArray()) else request.deny() }
            }
        }

        override fun onGeolocationPermissionsShowPrompt(origin: String, callback: GeolocationPermissions.Callback) {
            ask("¿Compartir tu ubicación?", "${Address.pretty(origin)} quiere saber dónde estás.", "Permitir", "No", onNo = { callback.invoke(origin, false, false) }) {
                need(listOf(Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION), any = true) { ok -> callback.invoke(origin, ok, false) }
            }
        }
    }

    private fun leaveFullscreen() {
        val v = fullscreen ?: return
        fullscreen = null
        root.removeView(v)
        main.visibility = View.VISIBLE
        fullscreenDone?.onCustomViewHidden()
        fullscreenDone = null
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        @Suppress("DEPRECATION") run { window.decorView.systemUiVisibility = 0 }
        paintBars(look)
    }

    // ---------- Permisos y archivos ----------
    private fun need(permissions: List<String>, any: Boolean = false, then: (Boolean) -> Unit) {
        val missing = permissions.filter { checkSelfPermission(it) != PackageManager.PERMISSION_GRANTED }
        if (missing.isEmpty() || (any && missing.size < permissions.size)) return then(true)
        afterPermission = { _ -> then(if (any) permissions.any { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED } else permissions.all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }) }
        requestPermissions(missing.toTypedArray(), PERMISSIONS)
    }

    override fun onRequestPermissionsResult(code: Int, permissions: Array<out String>, results: IntArray) {
        super.onRequestPermissionsResult(code, permissions, results)
        val then = afterPermission
        afterPermission = null
        then?.invoke(true)
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        @Suppress("DEPRECATION") super.onActivityResult(code, result, data)
        if (code == VOICE) { data?.getStringArrayListExtra(android.speech.RecognizerIntent.EXTRA_RESULTS)?.firstOrNull()?.let { go(it) }; return }
        if (code != FILES) return
        val many = data?.clipData
        val picked = if (result == RESULT_OK && many != null) Array(many.itemCount) { many.getItemAt(it).uri } else WebChromeClient.FileChooserParams.parseResult(result, data)
        files?.onReceiveValue(picked)
        files = null
    }

    private fun download(url: String, disposition: String?, type: String?, size: Long, agent: String) {
        if (!url.startsWith("http")) return toast("Bandyt todavía no puede guardar este tipo de archivo")
        val name = Address.safeName(URLUtil.guessFileName(url, disposition, type))
        val risky = name.substringAfterLast('.', "").lowercase() in setOf("apk", "apks", "xapk", "exe", "msi", "bat", "sh", "jar", "scr")
        val weight = if (size > 0) " (" + android.text.format.Formatter.formatShortFileSize(this, size) + ")" else ""
        ask(if (risky) "Este archivo puede dañar tu teléfono" else "¿Descargar?", name + weight + "\nDesde " + Address.pretty(url) + if (risky) "\n\nBajalo solo si confiás en el sitio." else "", if (risky) "Descargar igual" else "Descargar") {
            val save = { ok: Boolean ->
                if (!ok) toast("Sin permiso para guardar archivos")
                else try {
                    val r = DownloadManager.Request(Uri.parse(url))
                        .setTitle(name).setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED)
                        .setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS, name)
                        .addRequestHeader("User-Agent", agent)
                    val mime = type?.takeIf { it.isNotEmpty() && it != "application/octet-stream" } ?: MimeTypeMap.getSingleton().getMimeTypeFromExtension(name.substringAfterLast('.', "").lowercase())
                    if (mime != null) r.setMimeType(mime)
                    CookieManager.getInstance().getCookie(url)?.let { r.addRequestHeader("Cookie", it) }
                    tab?.url?.takeIf { it.startsWith("http") }?.let { r.addRequestHeader("Referer", it) }
                    (getSystemService(Context.DOWNLOAD_SERVICE) as DownloadManager).enqueue(r)
                    toast("Descargando $name")
                } catch (e: Exception) { toast("No se pudo iniciar la descarga") }
            }
            if (Build.VERSION.SDK_INT <= 28) need(listOf(Manifest.permission.WRITE_EXTERNAL_STORAGE), then = save) else save(true)
        }
        // La pestaña que se abrió solo para bajar un archivo queda vacía.
        tab?.let { if (it.url == "about:blank" && tabs.size > 1) close(it) }
    }

    /** Enlaces para otras aplicaciones: siempre con permiso, y sin dejar elegir un componente interno. */
    private fun external(url: String, gesture: Boolean) {
        val intent = try { if (url.startsWith("intent:")) Intent.parseUri(url, Intent.URI_INTENT_SCHEME) else Intent(Intent.ACTION_VIEW, Uri.parse(url)) } catch (e: Exception) { return }
        val scheme = intent.data?.scheme?.lowercase()
        val fallback = intent.getStringExtra("browser_fallback_url")?.takeIf { it.startsWith("https://") || it.startsWith("http://") }
        if (scheme in setOf("file", "content", "javascript", "data") || !gesture) { if (fallback != null && gesture) load(fallback); return }
        val clean = Intent(Intent.ACTION_VIEW, intent.data).addCategory(Intent.CATEGORY_BROWSABLE).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        intent.getPackage()?.takeIf { it != packageName }?.let { clean.setPackage(it) }
        ask("¿Salir de Bandyt?", "${Address.pretty(tab?.url ?: "")} quiere abrir otra aplicación.", "Abrir") {
            try { startActivity(clean) } catch (e: Exception) { if (fallback != null) load(fallback) else toast("No hay una aplicación para abrir ese enlace") }
        }
    }

    private fun openElsewhere(url: String) {
        // Se excluye a Bandyt: si es el predeterminado, el sistema lo volvería a abrir.
        val view = Intent(Intent.ACTION_VIEW, Uri.parse(url)).addCategory(Intent.CATEGORY_BROWSABLE)
        val pick = Intent.createChooser(view, "Abrir en").putExtra(Intent.EXTRA_EXCLUDE_COMPONENTS, arrayOf(android.content.ComponentName(this, MainActivity::class.java)))
        try { startActivity(pick) } catch (e: ActivityNotFoundException) { toast("No hay otro navegador instalado") }
    }

    // ---------- Menús ----------
    private fun menu() {
        dropFocus()
        hideKeyboard()
        val t = tab ?: return
        val items = ArrayList<Item>()
        val quick = ArrayList<Item>()
        if (!t.isStart) {
            val saved = store.isBookmarked(t.url)
            quick.add(Item(R.drawable.ic_forward, "Adelante") { t.web?.let { if (it.canGoForward()) it.goForward() else toast("No hay página siguiente") } })
            quick.add(Item(if (saved) R.drawable.ic_star_fill else R.drawable.ic_star, if (saved) "Guardada" else "Guardar", on = saved) { if (saved) store.removeBookmark(t.url) else store.bookmark(t.url, t.title.ifEmpty { Address.pretty(t.url) }); toast(if (saved) "Marcador quitado" else "Guardado en marcadores"); Filter.later(3000) { if (!isDestroyed) sync(false) } })
            quick.add(Item(R.drawable.ic_share, "Compartir") { share(t.url) })
            quick.add(Item(R.drawable.ic_reload, "Recargar") { reloadTab() })
        }
        items.add(Item(R.drawable.ic_plus, "Pestaña nueva") { open("") })
        if (!isPrivate && Build.VERSION.SDK_INT >= 28) items.add(Item(R.drawable.ic_mask, "Ventana privada") { openPrivate(null) })
        if (!isPrivate) {
            items.add(Item(R.drawable.ic_bookmark, "Marcadores") { library(LibraryActivity.BOOKMARKS) })
            items.add(Item(R.drawable.ic_history, "Historial") { library(LibraryActivity.HISTORY) })
            if (Sync.linked(this)) items.add(Item(R.drawable.ic_zap, "Preguntarle a Quickzap", if (t.isStart) "" else "Sobre esta página o tus pestañas") { askQuickzap() })
            if (Sync.linked(this)) items.add(Item(R.drawable.ic_laptop, "Abierto en ${Sync.name(this)}") { pcTabs() })
        }
        items.add(Item(R.drawable.ic_download, "Descargas") { try { startActivity(Intent(DownloadManager.ACTION_VIEW_DOWNLOADS)) } catch (e: ActivityNotFoundException) { toast("Abrí la aplicación Archivos") } })
        if (!t.isStart) {
            items.add(Item(R.drawable.ic_text, "Buscar en la página") { finder.visibility = View.VISIBLE; findText.requestFocus(); (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).showSoftInput(findText, 0) })
            items.add(Item(R.drawable.ic_read, "Modo lectura", on = t.reading) { if (t.reading) closeReader() else openReader() })
            if (!isPrivate && Sync.linked(this)) items.add(Item(R.drawable.ic_laptop, "Enviar a ${Sync.name(this)}") { sendToPc(t.url, t.title) })
            if (Address.translated(t.url, "es") != null) items.add(Item(R.drawable.ic_translate, "Traducir página") { translate(t) })
            items.add(Item(R.drawable.ic_screen, "Versión de escritorio", on = t.desktop) { t.desktop = !t.desktop; t.web?.let { it.settings.userAgentString = agent(t, t.url); it.reload() } })
            items.add(Item(R.drawable.ic_print, "Imprimir o guardar PDF") { t.web?.let { w -> (getSystemService(Context.PRINT_SERVICE) as PrintManager).print(t.title.ifEmpty { "Bandyt" }, w.createPrintDocumentAdapter(t.title.ifEmpty { "Bandyt" }), PrintAttributes.Builder().build()) } })
            items.add(Item(R.drawable.ic_external, "Abrir en otro navegador") { openElsewhere(t.url) })
        }
        items.add(if (isPrivate) Item(R.drawable.ic_close, "Cerrar ventana privada") { finishAndRemoveTask() } else Item(R.drawable.ic_settings, "Ajustes") { settings() })
        sheet(look, null, items, quick)
    }

    // ---------- Quickzap, con el modelo de la PC ----------
    /** Junta el texto de las pestañas vivas, la actual primero, y abre la conversación. */
    private fun askQuickzap() {
        val alive = (listOfNotNull(tab) + tabs.filter { it !== tab }).filter { it.web != null && !it.isStart && it.problem == null && it.url.startsWith("http") }
        val pages = arrayOfNulls<Talk.Page>(alive.size)
        var left = alive.size
        val open = { Talk.pages = pages.filterNotNull(); Talk.current = Talk.pages.firstOrNull { it.url == tab?.url }; startActivity(Intent(this, AskActivity::class.java)) }
        if (left == 0) return open()
        alive.forEachIndexed { i, t ->
            t.web!!.evaluateJavascript(Talk.READ) { r ->
                val text = try { org.json.JSONTokener(r).nextValue() as? String ?: "" } catch (e: org.json.JSONException) { "" }
                if (text.isNotBlank()) pages[i] = Talk.Page(t.title.ifEmpty { Address.pretty(t.url) }, t.url, text)
                if (--left == 0 && !isDestroyed) open()
            }
        }
    }

    @Suppress("DEPRECATION")
    private fun library(kind: String) = startActivity(Intent(this, LibraryActivity::class.java).putExtra(LibraryActivity.KIND, kind))

    /** El componente web de Android no trae traductor: se abre la página a través del de Google. */
    private fun translate(t: Tab) {
        val to = resources.configuration.locales[0].language.ifEmpty { "es" }
        val url = Address.translated(t.url, to) ?: return
        fun run() { prefs.translateKnown = true; load(url) }
        if (prefs.translateKnown) run()
        else ask("Traducir con Google", "La dirección y el texto de la página pasan por los servidores de Google. En páginas donde iniciaste sesión puede no funcionar. Para volver al original, tocá Atrás.", "Traducir", look = look) { run() }
    }

    private fun siteInfo() {
        val t = tab ?: return
        if (t.isStart || address.hasFocus()) return
        val host = Address.host(t.url)
        val secure = t.url.startsWith("https://")
        val state = if (secure && host !in trusted) "La conexión está cifrada" else if (secure) "Certificado no válido, aceptado en esta sesión" else "La conexión no está cifrada"
        val items = ArrayList<Item>()
        items.add(Item(if (secure) R.drawable.ic_lock else R.drawable.ic_unlock, state, t.url.take(200)) {})
        if (blocking) {
            val off = filter.excepted(host)
            val n = t.blocked.get()
            items.add(Item(R.drawable.ic_shield, "Bloquear anuncios en este sitio", if (off) "Desactivado acá" else if (n == 1) "1 pedido bloqueado en esta página" else "$n pedidos bloqueados en esta página", on = !off) {
                prefs.exceptions = if (off) prefs.exceptions.filter { host != it && !host.endsWith(".$it") }.toSet() else prefs.exceptions + host
                exceptions = prefs.exceptions
                reloadTab()
            })
        }
        items.addAll(listOf(
            Item(R.drawable.ic_copy, "Copiar dirección") { copy(t.url) },
            Item(R.drawable.ic_trash, "Borrar cookies de este sitio", "Se cierra tu sesión") { clearCookies(t.url); toast("Cookies de $host borradas"); reloadTab() }))
        sheet(look, Address.pretty(t.url), items)
    }

    private fun clearCookies(url: String) {
        val m = CookieManager.getInstance()
        val host = Address.host(url)
        m.getCookie(url)?.split(';')?.map { it.substringBefore('=').trim() }?.forEach { name ->
            m.setCookie(url, "$name=; Max-Age=0; Path=/")
            var h = host
            while (h.contains('.')) { m.setCookie(url, "$name=; Max-Age=0; Path=/; Domain=$h"); h = h.substringAfter('.') }
        }
        m.flush()
    }

    private fun closeFinder() {
        if (finder.visibility != View.VISIBLE) return
        finder.visibility = View.GONE
        tab?.web?.clearMatches()
        findText.setText("")
        findCount.text = ""
        hideKeyboard()
    }

    private fun pressed(w: WebView): Boolean {
        val hit = w.hitTestResult
        val link = when (hit.type) {
            WebView.HitTestResult.SRC_ANCHOR_TYPE, WebView.HitTestResult.SRC_IMAGE_ANCHOR_TYPE -> hit.extra
            else -> null
        }
        val image = if (hit.type == WebView.HitTestResult.IMAGE_TYPE || hit.type == WebView.HitTestResult.SRC_IMAGE_ANCHOR_TYPE) hit.extra else null
        if (hit.type == WebView.HitTestResult.SRC_IMAGE_ANCHOR_TYPE) {
            // En una imagen con enlace, el resultado trae la imagen: el enlace se pide aparte.
            val m = android.os.Handler(mainLooper) { msg -> linkMenu(msg.data?.getString("url"), image, w); true }.obtainMessage()
            w.requestFocusNodeHref(m)
            return true
        }
        if (link == null && image == null) return false
        linkMenu(link, image, w)
        return true
    }

    private fun linkMenu(link: String?, image: String?, w: WebView) {
        val options = ArrayList<Item>()
        if (link != null && link.startsWith("http")) {
            options.add(Item(R.drawable.ic_plus, "Abrir en pestaña nueva") { open(link, background = true) })
            if (!isPrivate && Build.VERSION.SDK_INT >= 28) options.add(Item(R.drawable.ic_mask, "Abrir en ventana privada") { openPrivate(link) })
            options.add(Item(R.drawable.ic_copy, "Copiar enlace") { copy(link) })
            options.add(Item(R.drawable.ic_share, "Compartir enlace") { share(link) })
            if (!isPrivate && Sync.linked(this)) options.add(Item(R.drawable.ic_laptop, "Enviar a ${Sync.name(this)}") { sendToPc(link, "") })
        }
        if (image != null && image.startsWith("http")) {
            options.add(Item(R.drawable.ic_image, "Abrir imagen") { open(image) })
            options.add(Item(R.drawable.ic_download, "Descargar imagen") { download(image, null, null, 0, w.settings.userAgentString) })
        }
        if (options.isNotEmpty()) sheet(look, (link ?: image)!!.removePrefix("https://").take(120), options)
    }

    private fun copy(text: String) {
        (getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager).setPrimaryClip(ClipData.newPlainText("Bandyt", text))
        toast("Copiado")
    }

    private fun share(url: String) = startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, url), "Compartir"))

    companion object {
        const val OPEN = "app.bandyt.movil.ABRIR"
        private const val FILES = 1
        private const val PERMISSIONS = 2
        private const val VOICE = 3
    }
}

// Al cambiar entre tema claro y oscuro la ventana se recrea: por eso uiMode no figura en configChanges.
class MainActivity : BrowserActivity() {
    override val isPrivate = false
}

class PrivateActivity : BrowserActivity() {
    override val isPrivate = true

    override fun onDestroy() {
        super.onDestroy()
        if (!isFinishing) return
        CookieManager.getInstance().removeAllCookies(null)
        android.webkit.WebStorage.getInstance().deleteAllData()
        App.wipePrivate(this)
        android.os.Process.killProcess(android.os.Process.myPid())
    }
}
