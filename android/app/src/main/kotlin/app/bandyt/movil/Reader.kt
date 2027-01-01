package app.bandyt.movil

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.speech.tts.TextToSpeech
import android.speech.tts.UtteranceProgressListener
import android.webkit.WebView
import org.json.JSONObject
import org.json.JSONTokener
import java.util.Locale

/** Modo lectura. El guion es el mismo que usa Bandyt en la PC. */
object Reader {
    private var code = ""
    val sizes = 15..32

    class Style(val size: Int, val tone: String, val serif: Boolean, val rate: Float) {
        fun json() = JSONObject().put("size", size).put("width", 720).put("tone", tone).put("font", if (serif) "serif" else "sans").toString()
    }

    private fun read(c: Context, name: String) = c.assets.open(name).bufferedReader().use { it.readText() }

    /** done: si se encontró un artículo. */
    fun open(w: WebView, s: Style, done: (Boolean) -> Unit) {
        if (code.isEmpty()) code = read(w.context, "readability.js") + "\n;" + read(w.context, "lectura.js")
        w.evaluateJavascript("(()=>{try{$code\nreturn !!__bandytLectura.abrir(${s.json()})}catch(e){return false}})()") { done(it == "true") }
    }
    fun style(w: WebView, s: Style) = w.evaluateJavascript("window.__bandytLectura&&__bandytLectura.estilo(${s.json()})", null)
    fun mark(w: WebView, i: Int) = w.evaluateJavascript("window.__bandytLectura&&__bandytLectura.marcar($i)", null)
    fun close(w: WebView) = w.evaluateJavascript("window.__bandytLectura&&__bandytLectura.cerrar()", null)

    /** ¿La página parece un artículo? Varios párrafos largos y visibles. */
    fun probe(w: WebView, done: (Boolean) -> Unit) = w.evaluateJavascript("(()=>{let s=0;for(const p of document.querySelectorAll('p,pre')){const n=p.textContent.trim().length;" +
        "if(n<140||p.closest('li,footer,nav,aside,form')||!p.offsetParent)continue;s+=Math.sqrt(n-140);if(s>20)return true}return false})()") { done(it == "true") }

    /** Lee en voz alta con la voz del teléfono, frase por frase. */
    class Voice(private val c: Context, private val changed: () -> Unit) {
        private val main = Handler(Looper.getMainLooper())
        private var tts: TextToSpeech? = null
        private var turn = 0
        var web: WebView? = null
            private set
        val speaking get() = web != null

        fun start(w: WebView, rate: Float, failed: (String) -> Unit) {
            stop()
            val mine = ++turn
            web = w
            changed()
            w.evaluateJavascript("JSON.stringify(window.__bandytLectura?__bandytLectura.frases():null)") { r ->
                val o = try { JSONObject(JSONTokener(r).nextValue() as String) } catch (e: Exception) { null }
                val all = o?.optJSONArray("texts")
                if (mine != turn) return@evaluateJavascript
                if (o == null || all == null || all.length() == 0) { stop(); return@evaluateJavascript failed("No hay texto para leer") }
                val engine = tts
                if (engine != null) speak(engine, mine, w, o, rate, failed)
                else tts = TextToSpeech(c) { status -> main.post {
                    if (mine != turn) return@post
                    val t = tts
                    if (status != TextToSpeech.SUCCESS || t == null) { tts = null; stop(); failed("Este teléfono no tiene una voz instalada") } else speak(t, mine, w, o, rate, failed)
                } }
            }
        }

        private fun speak(t: TextToSpeech, mine: Int, w: WebView, o: JSONObject, rate: Float, failed: (String) -> Unit) {
            val lang = o.optString("lang").ifEmpty { Locale.getDefault().language }
            val wanted = if (lang == Locale.getDefault().language) Locale.getDefault() else Locale(lang)
            if (t.setLanguage(wanted) < TextToSpeech.LANG_AVAILABLE) { stop(); return failed("Falta la voz para ese idioma. Instalala en Ajustes del teléfono, Texto a voz") }
            t.setSpeechRate(rate)
            val all = o.getJSONArray("texts")
            t.setOnUtteranceProgressListener(object : UtteranceProgressListener() {
                private fun on(id: String, act: (Int) -> Unit) { main.post { if (mine == turn && id.startsWith("$mine:")) act(id.substringAfter(':').toInt()) } }
                override fun onStart(id: String) = on(id) { mark(w, it) }
                override fun onDone(id: String) = on(id) { if (it == all.length() - 1) stop() }
                @Deprecated("Deprecated in Java") override fun onError(id: String) = on(id) { stop(); failed("La voz del teléfono no respondió") }
            })
            for (i in o.optInt("from") until all.length()) t.speak(all.getString(i).take(TextToSpeech.getMaxSpeechInputLength() - 1), TextToSpeech.QUEUE_ADD, null, "$mine:$i")
        }

        fun stop() {
            turn++
            val w = web ?: return
            web = null
            tts?.stop()
            mark(w, -1)
            changed()
        }

        fun end() { turn++; web = null; tts?.shutdown(); tts = null }
    }
}
