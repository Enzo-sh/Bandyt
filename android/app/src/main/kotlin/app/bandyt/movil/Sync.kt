package app.bandyt.movil

import android.content.Context
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.os.Build
import android.os.Handler
import android.os.Looper
import org.json.JSONArray
import org.json.JSONObject
import java.util.concurrent.Executors

/** Vínculo con la PC: marcadores en común, pestañas del otro equipo y páginas enviadas. */
object Sync {
    private val worker = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    @Volatile private var busy = false
    private fun store(c: Context) = c.getSharedPreferences("sincronizar", Context.MODE_PRIVATE)

    fun linked(c: Context) = store(c).contains("clave")
    fun name(c: Context) = store(c).getString("pc", "PC")!!
    fun last(c: Context) = store(c).getLong("ultima", 0)
    fun shares(c: Context) = store(c).getBoolean("compartir", true)
    fun setShares(c: Context, on: Boolean) = store(c).edit().putBoolean("compartir", on).apply()
    fun tabs(c: Context): List<Entry> = try { JSONArray(store(c).getString("pestanas", "[]")).let { a -> List(a.length()) { i -> a.getJSONObject(i).let { Entry(it.getString("u"), it.optString("t")) } } } } catch (e: org.json.JSONException) { emptyList() }
    fun forget(c: Context) = store(c).edit().clear().apply()
    private fun own() = (Build.MODEL ?: "").ifBlank { "Teléfono" }.take(40)

    /** La página queda en espera si la PC no está; sale en la próxima sincronización. */
    @Synchronized fun send(c: Context, url: String, title: String) {
        val a = JSONArray(store(c).getString("enviar", "[]"))
        if (a.length() < 20) a.put(JSONObject().put("u", url).put("t", title))
        store(c).edit().putString("enviar", a.toString()).apply()
    }

    fun pair(context: Context, address: String, once: String, done: (String?) -> Unit) {
        val c = context.applicationContext
        Thread {
            val error = try {
                val id = Link.newId()
                val pc = Link.pair(address, once, id, own())
                store(c).edit().clear().putString("yo", id).putString("clave", pc.getString("clave")).putString("pc", pc.getString("nombre").take(40)).putString("direccion", address).apply()
                null
            } catch (e: Link.Refused) { "La PC no aceptó, o el código venció. Generá otro." }
            catch (e: Exception) { "No se pudo llegar a la PC. Revisá que los dos estén en la misma red." }
            main.post { done(error) }
        }.start()
    }

    /** tabs: las de este teléfono. done recibe las páginas que mandó la PC, o null si no se pudo. */
    fun run(context: Context, tabs: List<Entry>, force: Boolean, done: (List<Entry>?) -> Unit) {
        val c = context.applicationContext
        val p = store(c)
        if (!linked(c) || busy || (!force && System.currentTimeMillis() - p.getLong("intento", 0) < 20000) || !atHome(c)) { if (force) main.post { done(null) }; return }
        busy = true
        p.edit().putLong("intento", System.currentTimeMillis()).apply()
        worker.execute {
            val got = try { exchange(c, tabs) } catch (e: Exception) { null }
            busy = false
            main.post { done(got) }
        }
    }

    private fun exchange(c: Context, tabs: List<Entry>): List<Entry> {
        val p = store(c)
        val id = p.getString("yo", "")!!
        val key = p.getString("clave", "")!!
        val db = Store.get(c)
        val list = JSONArray()
        if (shares(c)) tabs.forEach { list.put(JSONObject().put("u", it.url).put("t", it.title)) }
        val queue = p.getString("enviar", "[]")!!
        // Sale del reloj, pero nunca retrocede aunque el reloj lo haga. Se guarda antes de usarlo.
        fun order() = maxOf(p.getLong("orden", 0) + 1, System.currentTimeMillis()).also { p.edit().putLong("orden", it).commit() }
        fun ask(address: String) = Link.sync(address, key, id, order(), own(), db.syncMarks(), list, JSONArray(queue))
        var address = p.getString("direccion", "")!!
        val answer = try { ask(address) } catch (e: Link.Refused) { throw e } catch (e: java.io.IOException) {
            address = Link.find(id) ?: throw e
            ask(address)
        }
        db.syncApply(Link.marks(answer))
        if (p.getString("yo", "") != id) return emptyList() // se desvinculó mientras tanto
        val e = p.edit().putString("direccion", address).putLong("ultima", System.currentTimeMillis()).putString("pc", answer.optString("nombre", name(c)).take(40)).putString("pestanas", answer.getJSONArray("pestanas").toString())
        synchronized(this) { if (p.getString("enviar", "[]") == queue) e.remove("enviar"); e.apply() }
        val open = answer.optJSONArray("abrir") ?: JSONArray()
        return List(open.length()) { i -> open.getJSONObject(i).let { Entry(it.getString("u"), it.optString("t")) } }.filter { it.url.startsWith("http://") || it.url.startsWith("https://") }
    }

    /** Pregunta a Quickzap en la PC, desde el hilo que la llama. Si la PC cambió de dirección, la busca. */
    fun ask(context: Context, question: JSONObject, keep: (java.net.HttpURLConnection) -> Unit, part: (JSONObject) -> Unit) {
        val c = context.applicationContext
        val p = store(c)
        val id = p.getString("yo", "")!!
        val key = p.getString("clave", "")!!
        if (!atHome(c)) throw java.io.IOException("sin red de la casa")
        var heard = false
        fun go(address: String) {
            val order = synchronized(this) { maxOf(p.getLong("ordenq", 0) + 1, System.currentTimeMillis()).also { p.edit().putLong("ordenq", it).commit() } }
            Link.ask(address, key, id, order, question, keep) { heard = true; part(it) }
        }
        try { go(p.getString("direccion", "")!!) } catch (e: Link.Refused) { throw e } catch (e: java.io.IOException) {
            if (heard) throw e
            val found = Link.find(id) ?: throw e
            p.edit().putString("direccion", found).apply()
            go(found)
        }
    }

    /** Con datos móviles no se intenta: la PC está en la red de la casa. */
    private fun atHome(c: Context): Boolean {
        val m = c.getSystemService(ConnectivityManager::class.java)
        val n = m.getNetworkCapabilities(m.activeNetwork ?: return false) ?: return false
        return n.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) || n.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)
    }
}
