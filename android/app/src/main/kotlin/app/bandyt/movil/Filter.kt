package app.bandyt.movil

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import org.json.JSONArray
import org.json.JSONObject
import org.json.JSONTokener
import java.io.ByteArrayInputStream
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

/** Bloqueador de anuncios: una sola copia por proceso. Las listas se bajan de sus autores y se guardan en el teléfono. */
class Filter private constructor(private val c: Context) {
    @Volatile private var rules: Rules? = null
    @Volatile var working = false
        private set
    private val dir = File(c.filesDir, "filtros")
    private val prefs = Prefs(c)
    val count get() = rules?.count ?: 0
    val updated get() = sources.keys.map { File(dir, it) }.let { f -> if (f.all { it.exists() }) f.minOf { it.lastModified() } else 0L }

    init { Thread { compile(); if (prefs.blockAds && System.currentTimeMillis() - updated > MAX_AGE) update() }.start() }

    /** Rearma las reglas con las listas guardadas y las propias. Fuera del hilo principal. */
    @Synchronized fun compile() {
        val own = c.assets.open("rastreadores.txt").bufferedReader().useLines { l -> l.map { it.trim() }.filter { it.isNotEmpty() && !it.startsWith("#") }.joinToString("\n") { "||$it^\$third-party" } }
        if (rules == null) rules = Rules(listOf(own)) // protege desde el primer segundo
        rules = Rules(listOf(own, prefs.ownRules) + sources.keys.map { File(dir, it) }.filter { it.exists() }.map { it.readText() })
    }

    /** Baja las listas. Una que falla conserva la anterior. */
    @Synchronized fun update(): Boolean {
        working = true
        var ok = true
        try {
            dir.mkdirs()
            for ((name, parts) in sources) try {
                val text = parts.joinToString("\n") { fetch(it) }
                val file = File(dir, name)
                if (text.length * 4L < file.length() || text.trimStart().startsWith("<")) throw IOException("lista no válida")
                val next = File(dir, "$name.nueva")
                next.writeText(text)
                if (!next.renameTo(file)) throw IOException("no se pudo guardar")
            } catch (e: Exception) { ok = false }
            compile()
        } finally { working = false }
        return ok
    }

    private fun fetch(url: String): String {
        val http = URL(url).openConnection() as HttpURLConnection
        http.connectTimeout = 15000
        http.readTimeout = 30000
        try {
            if (http.responseCode != 200) throw IOException("respuesta ${http.responseCode}")
            return http.inputStream.bufferedReader().readText()
        } finally { http.disconnect() }
    }

    fun excepted(host: String, list: Set<String> = prefs.exceptions) = list.isNotEmpty() && Address.covers(list, host)

    /** Se llama desde hilos del motor. */
    fun blocks(r: WebResourceRequest, page: String): Boolean {
        val url = r.url.toString().lowercase()
        return url.startsWith("http") && rules?.blocks(url, page, kind(url, r.requestHeaders?.get("Accept") ?: "")) == true
    }

    private fun kind(url: String, accept: String): Int {
        val name = url.substringBefore('?').substringBefore('#').substringAfterLast('/')
        return when {
            accept.startsWith("image/") -> Rules.IMAGE
            accept.startsWith("text/css") -> Rules.STYLE
            accept.contains("text/html") -> Rules.FRAME
            name.endsWith(".js") || name.endsWith(".mjs") -> Rules.SCRIPT
            name.contains(".woff") || name.endsWith(".ttf") -> Rules.FONT
            name.endsWith(".mp4") || name.endsWith(".webm") || name.endsWith(".m3u8") -> Rules.MEDIA
            else -> Rules.SCRIPT or Rules.XHR // el motor no dice cuál de los dos es
        }
    }

    fun empty() = WebResourceResponse("text/plain", "utf-8", 403, "Bloqueado", emptyMap(), ByteArrayInputStream(ByteArray(0)))

    /** Oculta los anuncios de la página y los huecos. Primero lo del sitio; después, según lo que la página use. */
    fun clean(w: WebView, url: String, first: Boolean) {
        val r = rules ?: return
        val address = url.lowercase()
        val host = Address.host(address)
        if (!url.startsWith("http") || excepted(host)) return
        w.evaluateJavascript(COLLECT) { answer ->
            val o = try { JSONObject(JSONTokener(answer).nextValue() as String) } catch (e: Exception) { return@evaluateJavascript }
            val page = r.page(address)
            val names = o.getJSONArray("n").let { a -> List(a.length()) { a.getString(it) } }
            val out = JSONArray()
            if (first) r.selectors(host, page).forEach { out.put(it) }
            r.present(names, host, page).forEach { out.put(it) }
            val frames = o.getJSONArray("f")
            val holes = JSONArray()
            if (!page.allow) for (i in 0 until frames.length()) frames.getString(i).let { if (r.blocks(it.lowercase(), host, Rules.FRAME)) holes.put(it) }
            if (out.length() > 0 || holes.length() > 0) w.evaluateJavascript("__bandytOcultar($out,$holes)", null)
        }
    }

    companion object {
        private const val MAX_AGE = 4 * 86400000L
        private const val MIRROR = "https://raw.githubusercontent.com/uBlockOrigin/uAssetsCDN/main/thirdparties/"
        private const val SPANISH = "https://raw.githubusercontent.com/easylist/easylistspanish/master/easylistspanish/easylistspanish_"
        private val sources = linkedMapOf("anuncios.txt" to listOf(MIRROR + "easylist.txt"), "rastreo.txt" to listOf(MIRROR + "easyprivacy.txt"),
            "espanol.txt" to listOf("adservers", "thirdparty", "general_block", "specific_block", "general_hide", "specific_hide", "allowlist", "allowlist_general_hide").map { "$SPANISH$it.txt" })
        private var one: Filter? = null
        @Synchronized fun get(c: Context) = one ?: Filter(c.applicationContext).also { one = it }
        fun later(ms: Long, run: () -> Unit) { Handler(Looper.getMainLooper()).postDelayed(run, ms) }

        /** Devuelve las clases, ids y marcos que aparecieron desde la última vez. */
        const val COLLECT = "(()=>{const g=window;if(!g.__bandytOcultar){const v=new Set(),m=new WeakSet();let h;" +
            "Object.defineProperty(g,'__bandytOcultar',{value:(l,f)=>{if(!h){h=new CSSStyleSheet();document.adoptedStyleSheets=[...document.adoptedStyleSheets,h]}" +
            "for(const s of l)try{h.insertRule(s+'{display:none!important}',h.cssRules.length)}catch(e){}" +
            "for(const x of document.querySelectorAll('iframe[src]'))if(f.includes(x.src))x.style.setProperty('display','none','important')}});" +
            "Object.defineProperty(g,'__bandytNombres',{value:()=>{const n=[],add=x=>{if(!v.has(x)){v.add(x);n.push(x)}};" +
            "for(const e of document.querySelectorAll('[id],[class]')){if(e.id)add('#'+e.id);for(const c of e.classList)add('.'+c)}" +
            "const f=[...document.querySelectorAll('iframe[src]')].filter(x=>!m.has(x)&&/^http/.test(x.src));f.forEach(x=>m.add(x));return JSON.stringify({n,f:f.map(x=>x.src)})}})}" +
            "return g.__bandytNombres()})()"
    }
}
