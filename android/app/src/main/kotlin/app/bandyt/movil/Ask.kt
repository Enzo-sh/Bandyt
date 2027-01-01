package app.bandyt.movil

import android.app.Activity
import android.content.Context
import android.graphics.Typeface
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.BackgroundColorSpan
import android.text.style.ClickableSpan
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.text.style.TypefaceSpan
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import org.json.JSONArray
import org.json.JSONObject
import java.net.HttpURLConnection

/** La conversación con Quickzap. El modelo corre en la PC; el teléfono solo pregunta. Vive mientras viva la aplicación. */
object Talk {
    class Page(val title: String, val url: String, val text: String)
    class Row(val mine: Boolean, var text: String, var failed: Boolean = false, var sources: List<Entry> = emptyList())
    const val READ = "(()=>{const m=document.querySelector('article,main,[role=main]'),t=m?m.innerText:'';return (t.length>400?t:document.body?document.body.innerText:'').slice(0,20000)})()"

    var pages: List<Page> = emptyList() // las que se pueden leer ahora
    var current: Page? = null
    val rows = ArrayList<Row>()
    var busy = false; private set
    var changed: (() -> Unit)? = null
    private var conversation: Long? = null
    private var turn = 0
    @Volatile private var wire: HttpURLConnection? = null
    private val main = Handler(Looper.getMainLooper())

    fun ask(context: Context, text: String, about: List<Page>) {
        if (busy || text.isBlank()) return
        val c = context.applicationContext
        val mine = ++turn
        val row = Row(false, "")
        rows.add(Row(true, text.trim())); rows.add(row)
        busy = true
        changed?.invoke()
        val q = JSONObject().put("message", text.trim())
        conversation?.let { q.put("conversation_id", it) }
        if (about.size == 1) q.put("page", JSONObject().put("title", about[0].title).put("text", about[0].text))
        else if (about.size > 1) q.put("pages", JSONArray().also { a -> about.forEach { a.put(JSONObject().put("title", it.title).put("url", it.url).put("text", it.text)) } })
        fun end(error: String?) = main.post {
            if (mine != turn) return@post
            busy = false
            if (error != null) { row.failed = true; row.text = (row.text + "\n\n" + error).trim() } else if (row.text.isBlank()) row.text = "Sin respuesta."
            changed?.invoke()
        }
        Thread {
            var error: String? = null
            try {
                Sync.ask(c, q, { wire = it; if (mine != turn) it.disconnect() }) { p ->
                    main.post {
                        if (mine != turn) return@post
                        when (p.optString("type")) {
                            "meta" -> {
                                conversation = p.optLong("conversation_id")
                                val a = p.optJSONArray("used") ?: JSONArray()
                                row.sources = List(a.length()) { i -> a.getJSONObject(i).let { Entry(it.optString("url"), it.optString("title")) } }
                            }
                            "token" -> { row.text += p.optString("text"); changed?.invoke() }
                            "error" -> { row.failed = true; row.text = (row.text + "\n\n" + p.optString("message")).trim() }
                        }
                    }
                }
            } catch (e: Link.Refused) { error = "La PC no reconoce este teléfono. Volvé a vincularlo en Ajustes." }
            catch (e: Exception) { error = "No se pudo hablar con ${Sync.name(c)}. Tiene que estar prendida, con Bandyt abierto, y los dos en la misma red." }
            wire = null
            end(error)
        }.start()
    }

    fun stop() {
        if (!busy) return
        turn++
        busy = false
        wire?.let { w -> Thread { w.disconnect() }.start() }
        rows.lastOrNull()?.let { if (!it.mine && it.text.isBlank()) it.text = "Detenida." }
        changed?.invoke()
    }

    fun clear() { stop(); rows.clear(); conversation = null; changed?.invoke() }
}

/** Pantalla de Quickzap. */
class AskActivity : Activity() {
    private lateinit var look: Look
    private lateinit var list: LinearLayout
    private lateinit var scroll: ScrollView
    private lateinit var input: EditText
    private lateinit var send: ImageView
    private lateinit var source: TextView
    private var about: List<Talk.Page> = emptyList()
    private val views = ArrayList<Pair<Talk.Row, TextView>>()
    private var waiting = false

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        look = Look(this)
        paintBars(look)
        about = listOfNotNull(Talk.current)
        list = column().apply { setPadding(dp(16), dp(14), dp(16), dp(16)) }
        scroll = ScrollView(this).apply { setBackgroundColor(look.page); isFillViewport = true; addView(list, ViewGroup.LayoutParams(FILL, WRAP)) }
        input = EditText(this).apply {
            hint = "Preguntale a Quickzap"; setHintTextColor(look.soft); setTextColor(look.text); textSize = 16f; background = null; maxLines = 5
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
            setPadding(dp(18), dp(12), dp(6), dp(12))
        }
        send = icon(R.drawable.ic_forward, look, "Enviar", look.accentInk) { if (Talk.busy) Talk.stop() else submit(input.text.toString()) }
        source = label("", look, 13.5f, look.accentInk).apply { setPadding(dp(20), dp(10), dp(20), dp(4)); setOnClickListener { chooseSource() } }
        val pill = row(input.also { it.layoutParams = box(0, WRAP, 1f) }, send.also { it.layoutParams = box(dp(50), dp(50)) }).apply { background = rounded(look.field, dp(25), look.line, dp(1)) }
        val notice = label("Está en desarrollo y puede cometer errores. Verificá lo importante.", look, 11.5f, look.soft, lines = 2).apply { gravity = Gravity.CENTER; setPadding(dp(16), dp(6), dp(16), dp(8)) }
        val head = row(icon(R.drawable.ic_back, look, "Volver") { finish() }.also { it.layoutParams = box(dp(50), dp(56)) },
            column(label("Quickzap", look, 19f, look.text, true), label("En ${Sync.name(this)}", look, 12.5f, look.soft)).also { it.layoutParams = box(0, WRAP, 1f).gaps(l = dp(6)) },
            icon(R.drawable.ic_plus, look, "Conversación nueva") { Talk.clear() }.also { it.layoutParams = box(dp(50), dp(56)) }).apply { setBackgroundColor(look.frame) }
        setContentView(column(head, scroll.also { it.layoutParams = box(FILL, 0, 1f) }, source, pill.also { it.layoutParams = box(FILL, WRAP).gaps(dp(12), dp(4), dp(12), 0) }, notice).apply { setBackgroundColor(look.frame) })
        showSource()
        rebuild()
    }

    override fun onStart() { super.onStart(); Talk.changed = { refresh() }; rebuild() }
    override fun onStop() { super.onStop(); Talk.changed = null }

    private fun submit(text: String) {
        if (text.isBlank()) return
        Talk.ask(this, text, about)
        input.setText("")
    }

    private fun showSource() {
        source.text = when { about.isEmpty() -> "Sin usar páginas  ▾"; about.size == 1 -> "Sobre: ${about[0].title}  ▾"; else -> "Sobre ${about.size} pestañas  ▾" }
        source.visibility = if (Talk.pages.isEmpty()) View.GONE else View.VISIBLE
    }

    private fun chooseSource() {
        val options = ArrayList<Item>()
        fun set(p: List<Talk.Page>) { about = p; showSource(); if (Talk.rows.isEmpty()) rebuild() }
        Talk.current?.let { c -> options.add(Item(R.drawable.ic_file, "Esta página", c.title, about.size == 1 && about[0] === c) { set(listOf(c)) }) }
        if (Talk.pages.size > 1) options.add(Item(R.drawable.ic_tab, "Comparar ${Talk.pages.size} pestañas", Talk.pages.joinToString(" · ") { it.title }, about.size > 1) { set(Talk.pages) })
        options.add(Item(R.drawable.ic_close, "Ninguna", "Una pregunta general", about.isEmpty()) { set(emptyList()) })
        sheet(look, "De qué hablar", options)
    }

    /** Solo cambia la última respuesta: no hace falta rehacer la lista con cada palabra. */
    private fun refresh() {
        if (views.size != Talk.rows.size) return rebuild()
        if (waiting) return
        waiting = true
        list.postDelayed({
            waiting = false
            if (views.size != Talk.rows.size) return@postDelayed rebuild()
            if (!Talk.busy) return@postDelayed rebuild()
            val end = scroll.scrollY + scroll.height >= list.height - dp(60)
            views.lastOrNull()?.let { (r, v) -> v.text = if (r.text.isEmpty()) "Pensando…" else styled(r.text, r.sources) }
            if (end) scroll.post { scroll.scrollTo(0, list.height) }
        }, 90)
    }

    private fun rebuild() {
        list.removeAllViews()
        views.clear()
        send.setImageResource(if (Talk.busy) R.drawable.ic_stop else R.drawable.ic_forward)
        send.contentDescription = if (Talk.busy) "Detener" else "Enviar"
        if (Talk.rows.isEmpty()) {
            list.addView(tinted(R.drawable.ic_zap, look.accentInk), box(dp(40), dp(40)).gaps(t = dp(36)).apply { gravity = Gravity.CENTER_HORIZONTAL })
            list.addView(label("Responde el modelo de tu PC, por la red de tu casa. Nada pasa por internet.", look, 15f, look.soft, lines = 4).apply { gravity = Gravity.CENTER }, box(FILL, WRAP).gaps(dp(24), dp(12), dp(24), dp(20)))
            val ideas = when { about.size > 1 -> listOf("Compará estas pestañas", "¿Cuál me conviene y por qué?", "Resumí cada una"); about.size == 1 -> listOf("Resumí esta página", "¿Cuáles son los puntos clave?", "Explicalo en palabras simples"); else -> emptyList() }
            ideas.forEach { t -> list.addView(button(t, look) { submit(t) }, box(WRAP, WRAP).gaps(t = dp(8)).apply { gravity = Gravity.CENTER_HORIZONTAL }) }
            return
        }
        Talk.rows.forEach { r ->
            val v = label(if (r.mine) r.text else if (r.text.isEmpty()) "Pensando…" else styled(r.text, r.sources), look, 16f, if (r.failed) look.warn else look.text, lines = 0).apply { ellipsize = null; setLineSpacing(0f, 1.15f); setTextIsSelectable(!Talk.busy) }
            if (r.mine) {
                v.background = rounded(look.chosen, dp(18)); v.setPadding(dp(16), dp(10), dp(16), dp(10)); v.maxWidth = (resources.displayMetrics.widthPixels * 0.82f).toInt()
                list.addView(v, box(WRAP, WRAP).gaps(t = dp(16)).apply { gravity = Gravity.END })
            } else {
                if (!Talk.busy) v.movementMethod = android.text.method.LinkMovementMethod.getInstance()
                list.addView(v, box(FILL, WRAP).gaps(dp(2), dp(14), dp(2), 0))
            }
            views.add(r to v)
        }
        scroll.post { scroll.scrollTo(0, list.height) }
    }

    /** Lo básico de Markdown: negrita, código, títulos, listas y citas que llevan a su página. */
    private fun styled(text: String, sources: List<Entry>): CharSequence {
        val out = SpannableStringBuilder()
        var code = false
        text.trim().split("\n").forEach { raw ->
            if (raw.trimStart().startsWith("```")) { code = !code; return@forEach }
            if (out.isNotEmpty()) out.append('\n')
            val start = out.length
            if (code) { out.append(raw); mark(out, start, TypefaceSpan("monospace"), BackgroundColorSpan(look.tile)); return@forEach }
            val title = Regex("^#{1,6}\\s+").find(raw)
            val bullet = Regex("^(\\s*)[-*•]\\s+").find(raw)
            val line = when { title != null -> raw.substring(title.value.length); bullet != null -> bullet.groupValues[1] + "•  " + raw.substring(bullet.value.length); else -> raw }
            var at = 0
            Regex("\\*\\*(.+?)\\*\\*|`([^`]+)`|\\[(\\d{1,2})\\]").findAll(line).forEach { m ->
                out.append(line, at, m.range.first)
                val from = out.length
                when {
                    m.groupValues[1].isNotEmpty() -> { out.append(m.groupValues[1]); mark(out, from, StyleSpan(Typeface.BOLD)) }
                    m.groupValues[2].isNotEmpty() -> { out.append(m.groupValues[2]); mark(out, from, TypefaceSpan("monospace"), BackgroundColorSpan(look.tile)) }
                    else -> {
                        out.append(m.value)
                        val url = sources.getOrNull(m.groupValues[3].toInt() - 1)?.url ?: ""
                        if (url.startsWith("http")) mark(out, from, object : ClickableSpan() { override fun onClick(v: View) = visit(url) }, ForegroundColorSpan(look.accentInk))
                    }
                }
                at = m.range.last + 1
            }
            out.append(line, at, line.length)
            if (title != null) mark(out, start, StyleSpan(Typeface.BOLD))
        }
        return out
    }

    private fun mark(s: SpannableStringBuilder, from: Int, vararg spans: Any) = spans.forEach { s.setSpan(it, from, s.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE) }

    private fun visit(url: String) {
        startActivity(android.content.Intent(this, MainActivity::class.java).putExtra(BrowserActivity.OPEN, url).addFlags(android.content.Intent.FLAG_ACTIVITY_CLEAR_TOP))
        finish()
    }
}
