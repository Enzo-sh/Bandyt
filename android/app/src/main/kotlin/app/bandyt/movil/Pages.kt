package app.bandyt.movil

import android.app.Activity
import android.app.role.RoleManager
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.text.Editable
import android.text.TextWatcher
import android.view.View
import android.view.ViewGroup
import android.webkit.CookieManager
import android.webkit.WebStorage
import android.webkit.WebView
import android.widget.BaseAdapter
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.ScrollView
import android.widget.Switch
import java.text.DateFormat
import java.util.Date

private fun Activity.header(title: String, look: Look, vararg actions: View): LinearLayout {
    val bar = row(icon(R.drawable.ic_back, look, "Volver") { finish() }.also { it.layoutParams = box(dp(50), dp(56)) },
        label(title, look, 20f, look.text, true).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(6)) })
    actions.forEach { bar.addView(it, box(dp(50), dp(56))) }
    bar.setBackgroundColor(look.frame)
    return bar
}

/** Marcadores e historial. */
class LibraryActivity : Activity() {
    private var rows: List<Entry> = emptyList()
    private lateinit var look: Look
    private val history get() = intent.getStringExtra(KIND) == HISTORY

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        look = Look(this)
        paintBars(look)
        val store = Store.get(this)
        val list = ListView(this).apply { divider = null; setBackgroundColor(look.page) }
        val none = label(if (history) "Todavía no hay historial." else "Todavía no guardaste marcadores.", look, 15f, look.soft, lines = 3).apply { setPadding(dp(24), dp(28), dp(24), dp(24)) }
        val search = EditText(this).apply { hint = "Buscar"; isSingleLine = true; setTextColor(look.text); setHintTextColor(look.soft); textSize = 15f; background = rounded(look.field, dp(24), look.line, dp(1)); setPadding(dp(20), 0, dp(20), 0) }
        val adapter = object : BaseAdapter() {
            override fun getCount() = rows.size
            override fun getItem(i: Int) = rows[i]
            override fun getItemId(i: Int) = i.toLong()
            override fun getView(i: Int, old: View?, parent: ViewGroup): View {
                val e = rows[i]
                val time = if (history) DateFormat.getDateTimeInstance(DateFormat.SHORT, DateFormat.SHORT).format(Date(e.at)) + "  ·  " else ""
                val texts = column(label(e.title.ifEmpty { Address.pretty(e.url) }, look, 15.5f), label(time + Address.pretty(e.url), look, 12.5f, look.soft)).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(14)) }
                return row(badge(e.url, look, 40, 13), texts, icon(R.drawable.ic_close, look, "Quitar", look.soft) { if (history) store.removeHistory(e.url) else store.removeBookmark(e.url); refresh(store, search.text.toString()); notifyDataSetChanged() }).apply {
                    setPadding(dp(18), dp(8), dp(8), dp(8))
                    background = pressable(look, null, 0)
                    setOnClickListener { startActivity(Intent(context, MainActivity::class.java).putExtra(BrowserActivity.OPEN, e.url).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP)); finish() }
                }
            }
        }
        search.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
            override fun onTextChanged(s: CharSequence?, a: Int, b: Int, c: Int) {}
            override fun afterTextChanged(s: Editable?) { refresh(store, s.toString()); adapter.notifyDataSetChanged() }
        })
        val clear = icon(R.drawable.ic_trash, look, "Borrar historial", look.soft) { ask("¿Borrar el historial?", "No se puede deshacer.", "Borrar") { store.clearHistory(); refresh(store, ""); adapter.notifyDataSetChanged() } }
        val head = if (history) header("Historial", look, clear) else header("Marcadores", look)
        refresh(store, "")
        list.adapter = adapter
        val body = android.widget.FrameLayout(this).apply { addView(list, FILL, FILL); addView(none, FILL, WRAP) }
        list.emptyView = none
        setContentView(column(head, search.also { it.layoutParams = box(FILL, dp(48)).gaps(dp(16), dp(6), dp(16), dp(10)) }, body.also { it.layoutParams = box(FILL, 0, 1f) }).apply { setBackgroundColor(look.frame) })
    }

    private fun refresh(store: Store, q: String) { rows = if (history) store.history(q) else store.bookmarks(q) }

    companion object {
        const val KIND = "lista"
        const val HISTORY = "historial"
        const val BOOKMARKS = "marcadores"
    }
}

class SettingsActivity : Activity() {
    override fun onCreate(saved: Bundle?) { super.onCreate(saved); draw() }

    private fun draw() {
        val look = Look(this)
        val prefs = Prefs(this)
        paintBars(look)
        val list = column().apply { setPadding(dp(16), dp(2), dp(16), dp(36)) }
        var card = column()

        fun section(t: String) {
            list.addView(label(t, look, 14f, look.accentInk, true), box(FILL, WRAP).gaps(dp(8), dp(22), dp(8), dp(9)))
            card = column().apply { background = rounded(look.tile, dp(22)); clipToOutline = true; setPadding(0, dp(6), 0, dp(6)) }
            list.addView(card, box(FILL, WRAP))
        }
        fun option(title: String, detail: String, end: View? = null, action: () -> Unit): View {
            val texts = column(label(title, look, 16f, lines = 2)).also { it.layoutParams = box(0, WRAP, 1f) }
            if (detail.isNotEmpty()) texts.addView(label(detail, look, 13f, look.soft, lines = 4), box(FILL, WRAP).gaps(t = dp(2)))
            val r = row(texts).apply { setPadding(dp(18), dp(12), dp(18), dp(12)); minimumHeight = dp(58); background = pressable(look, null, 0); setOnClickListener { action() } }
            if (end != null) r.addView(end, box(WRAP, WRAP).gaps(l = dp(12)))
            card.addView(r, box(FILL, WRAP))
            return r
        }
        fun check(key: String, title: String, detail: String) {
            val s = Switch(this).apply { isChecked = prefs.get(key); isClickable = false; isFocusable = false }
            option(title, detail, s) { s.isChecked = !s.isChecked; prefs.set(key, s.isChecked) }
        }

        section("General")
        option("Buscador", Address.engine(prefs.engine).name) { choose(look, "Buscador", Address.engines.map { e -> e.name to { prefs.engine = e.id; draw() } }, Address.engine(prefs.engine).name) }
        option("Navegador predeterminado", "Abre con Bandyt los enlaces de otras aplicaciones") { makeDefault() }
        option("Tamaño del texto", "${prefs.textZoom} %") { choose(look, "Tamaño del texto", listOf(85, 100, 115, 130, 150, 175).map { z -> "$z %" to { prefs.textZoom = z; draw() } }, "${prefs.textZoom} %") }
        if (Build.VERSION.SDK_INT >= 33) check(Prefs.DARK, "Páginas oscuras", "Oscurece los sitios que no tienen tema propio, con el teléfono en modo oscuro. Vale para las pestañas que abras después")
        check(Prefs.RESTORE, "Seguir donde quedé", "Recupera las pestañas al abrir")

        section("Anuncios")
        val filter = Filter.get(this)
        check(Prefs.BLOCK, "Bloquear anuncios y rastreadores", "Lo bloqueado no se descarga: ahorra datos y batería")
        check(Prefs.HIDE, "Ocultar los espacios que dejan", "También los anuncios que vienen dentro de la página")
        val sites = prefs.exceptions.sorted()
        option("Sitios donde no se bloquea", if (sites.isEmpty()) "Ninguno" else sites.joinToString(", ")) {
            sheet(look, "Sitios donde no se bloquea", sites.map { s -> Item(R.drawable.ic_close, s, "Tocá para quitarlo") { prefs.exceptions = prefs.exceptions - s; draw() } } +
                Item(R.drawable.ic_plus, "Agregar un sitio") { write(look, "Agregar un sitio", "ejemplo.com", "", false) { t ->
                    val host = Address.pretty(Address.parse(t) ?: "")
                    if (host.contains('.')) { prefs.exceptions = prefs.exceptions + host; draw() } else toast("Escribí la dirección del sitio")
                } })
        }
        option("Reglas propias", prefs.ownRules.lines().count { it.isNotBlank() }.let { if (it == 0) "Ninguna" else if (it == 1) "1 regla" else "$it reglas" }) {
            write(look, "Reglas propias", "Una por línea:\n||sitio.com^\nsitio.com##.banner\n@@||sitio.com^", prefs.ownRules, true) { t -> prefs.ownRules = t; Thread { filter.compile() }.start(); draw() }
        }
        val at = filter.updated
        option("Actualizar las listas", if (at == 0L) "${filter.count} reglas. Las listas completas se descargan solas" else "${filter.count} reglas, del ${DateFormat.getDateInstance(DateFormat.SHORT).format(Date(at))}") {
            if (!filter.working) {
                toast("Actualizando…")
                Thread { val ok = filter.update(); runOnUiThread { if (!isDestroyed) { toast(if (ok) "Listas al día" else "No se pudieron descargar todas"); draw() } } }.start()
            }
        }

        section("Sincronizar con la PC")
        if (!Sync.linked(this)) option("Vincular con Bandyt en tu PC", "Los mismos marcadores en los dos, las pestañas del otro y mandarse páginas. Va directo por tu red, cifrado y sin cuentas") {
            ask("Vincular con tu PC", "En la PC abrí Bandyt, Menú, Dispositivos, Vincular un teléfono. Escaneá el código con la cámara y abrí el enlace.", "Pegar un enlace", "Cerrar", look = look) {
                write(look, "Pegar el enlace", "http://192.168…", "", false) { t ->
                    val ok = Link.parse(t)
                    if (ok == null) toast("Ese enlace no sirve para vincular") else {
                        toast("Ahora aceptá en la PC")
                        Sync.pair(this, ok.first, ok.second) { error -> if (!isDestroyed) { toast(error ?: "Vinculado con ${Sync.name(this)}"); draw() } }
                    }
                }
            }
        } else {
            option(Sync.name(this), if (Sync.last(this) == 0L) "Vinculada. Se sincroniza al volver al navegador" else "Sincronizada " + android.text.format.DateUtils.getRelativeTimeSpanString(Sync.last(this))) {}
            val s = Switch(this).apply { isChecked = Sync.shares(this@SettingsActivity); isClickable = false; isFocusable = false }
            option("Mostrar mis pestañas en la PC", "Las privadas no se comparten nunca", s) { s.isChecked = !s.isChecked; Sync.setShares(this, s.isChecked) }
            option("Desvincular", "Los marcadores que ya están acá se quedan") { ask("¿Desvincular ${Sync.name(this)}?", "Desvinculá también este teléfono en la PC.", "Desvincular", look = look) { Sync.forget(this); draw() } }
        }

        section("Privacidad y seguridad")
        check(Prefs.HTTPS, "Usar siempre conexiones seguras", "Avisa antes de entrar a un sitio sin cifrar")
        check(Prefs.THIRD, "Cookies de terceros", "Permitirlas ayuda si un inicio de sesión falla, pero facilita que te sigan entre sitios")
        check(Prefs.HISTORY, "Guardar historial", "")
        option("Borrar datos de navegación", "Historial, cookies y datos de los sitios. Se cierran tus sesiones") {
            ask("¿Borrar los datos de navegación?", "Se cierran tus sesiones en los sitios. Los marcadores quedan.", "Borrar") {
                Store.get(this).clearHistory()
                CookieManager.getInstance().removeAllCookies(null)
                WebStorage.getInstance().deleteAllData()
                WebView(this).apply { clearCache(true); destroy() }
                toast("Datos borrados")
            }
        }

        section("Acerca de")
        val engine = WebView.getCurrentWebViewPackage()
        option("Bandyt ${App.version(this)}", "Buscar una versión nueva") { startActivity(Intent(this, UpdateActivity::class.java)) }
        check(Prefs.UPDATES, "Avisar cuando haya una versión nueva", "Consulta GitHub una vez por día")
        option("Motor web", "Versión ${engine?.versionName ?: "no encontrado"}. Es Chromium y se actualiza solo desde Play Store") {
            try { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse("market://details?id=" + (engine?.packageName ?: "com.google.android.webview")))) } catch (e: Exception) { toast("No se encontró Play Store") }
        }
        val scroll = ScrollView(this).apply { addView(list, ViewGroup.LayoutParams(FILL, WRAP)); setBackgroundColor(look.page) }
        setContentView(column(header("Ajustes", look), scroll.also { it.layoutParams = box(FILL, 0, 1f) }).apply { setBackgroundColor(look.frame) })
    }

    private fun write(look: Look, title: String, example: String, text: String, long: Boolean, done: (String) -> Unit) {
        val field = EditText(this).apply {
            hint = example; setText(text); textSize = 15f; setTextColor(look.text); setHintTextColor(look.soft)
            inputType = android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS or if (long) android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE else android.text.InputType.TYPE_TEXT_VARIATION_URI
            if (long) { minLines = 5; maxLines = 10; gravity = android.view.Gravity.TOP }
        }
        val box = column(field).apply { setPadding(dp(22), dp(8), dp(22), 0) }
        android.app.AlertDialog.Builder(this).setTitle(title).setView(box).setPositiveButton("Guardar") { _, _ -> done(field.text.toString().trim()) }
            .setNegativeButton("Cancelar", null).show().soften(look)
    }

    @Suppress("DEPRECATION")
    private fun makeDefault() = try {
        val roles = if (Build.VERSION.SDK_INT >= 29) getSystemService(RoleManager::class.java) else null
        if (Build.VERSION.SDK_INT >= 29 && roles != null && roles.isRoleAvailable(RoleManager.ROLE_BROWSER) && !roles.isRoleHeld(RoleManager.ROLE_BROWSER))
            startActivityForResult(roles.createRequestRoleIntent(RoleManager.ROLE_BROWSER), 1)
        else startActivity(Intent(Settings.ACTION_MANAGE_DEFAULT_APPS_SETTINGS))
    } catch (e: Exception) { toast("Elegilo en Ajustes del teléfono, Aplicaciones predeterminadas") }
}
