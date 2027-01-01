package app.bandyt.movil

import org.json.JSONArray
import org.json.JSONObject
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.SocketTimeoutException
import java.net.URL
import java.security.GeneralSecurityException
import java.security.SecureRandom
import java.util.Base64
import javax.crypto.Cipher
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec

class Mark(val url: String, val title: String, val folder: String, val at: Long, val gone: Boolean = false)

/**
 * Conversación con Bandyt en la PC, por la red local. Todo va cifrado con AES-256-GCM y atado
 * a su propósito: una respuesta vieja no sirve para otro pedido. Sin Android, para poder probarlo.
 */
object Link {
    private const val PORT = 47821
    private val random = SecureRandom()
    private val encoder = Base64.getUrlEncoder().withoutPadding()
    class Refused : IOException("rechazado")

    fun newId(): String = encoder.encodeToString(ByteArray(12).also { random.nextBytes(it) })

    private fun cipher(mode: Int, key: String, nonce: ByteArray, bound: String) = Cipher.getInstance("AES/GCM/NoPadding").apply {
        init(mode, SecretKeySpec(Base64.getUrlDecoder().decode(key), "AES"), GCMParameterSpec(128, nonce))
        updateAAD(bound.toByteArray())
    }
    fun seal(key: String, text: String, bound: String): String {
        val nonce = ByteArray(12).also { random.nextBytes(it) }
        return encoder.encodeToString(nonce + cipher(Cipher.ENCRYPT_MODE, key, nonce, bound).doFinal(text.toByteArray()))
    }
    fun open(key: String, sealed: String, bound: String): String {
        val b = Base64.getUrlDecoder().decode(sealed)
        if (b.size < 28) throw GeneralSecurityException("corto")
        return String(cipher(Cipher.DECRYPT_MODE, key, b.copyOf(12), bound).doFinal(b, 12, b.size - 12))
    }

    private fun post(address: String, path: String, body: JSONObject, wait: Int): JSONObject {
        val http = URL("http://$address$path").openConnection(java.net.Proxy.NO_PROXY) as HttpURLConnection
        try {
            http.connectTimeout = 2500
            http.readTimeout = wait
            http.instanceFollowRedirects = false
            http.requestMethod = "POST"
            http.doOutput = true
            val data = body.toString().toByteArray()
            http.setFixedLengthStreamingMode(data.size)
            http.outputStream.use { it.write(data) }
            if (http.responseCode == 403) throw Refused()
            if (http.responseCode != 200) throw IOException("respuesta ${http.responseCode}")
            return JSONObject(http.inputStream.bufferedReader().readText())
        } finally { http.disconnect() }
    }

    /** "bandyt://vincular?d=192.168.1.5:47821&k=…" -> dirección y clave. Solo redes locales. */
    fun parse(link: String): Pair<String, String>? {
        val m = Regex("^bandyt://vincular/?\\?d=([0-9.]{7,15}):(\\d{2,5})&k=([A-Za-z0-9_-]{43})$").find(link.trim())
            ?: Regex("^http://([0-9.]{7,15}):(\\d{2,5})/#([A-Za-z0-9_-]{43})$").find(link.trim()) ?: return null
        val (ip, port, key) = m.destructured
        return if (Address.isLocal(ip) && port.toInt() in 1024..65535) "$ip:$port" to key else null
    }

    /** Pide vincularse y espera a que alguien acepte en la PC. Devuelve {clave, id, nombre}. */
    fun pair(address: String, once: String, id: String, name: String): JSONObject {
        val answer = post(address, "/vincular", JSONObject().put("c", seal(once, JSONObject().put("id", id).put("nombre", name).toString(), "bandyt-vincular-1")), 85000)
        return JSONObject(open(once, answer.getString("c"), "bandyt-vinculado-1"))
    }

    /** order: mayor en cada pedido; la PC rechaza uno repetido. */
    fun sync(address: String, key: String, id: String, order: Long, name: String, marks: List<Mark>, tabs: JSONArray, send: JSONArray, now: Long = System.currentTimeMillis()): JSONObject {
        val list = JSONArray()
        marks.forEach { m ->
            val o = JSONObject().put("u", m.url).put("a", m.at)
            list.put(if (m.gone) o.put("d", true) else o.put("t", m.title).put("f", m.folder))
        }
        val body = JSONObject().put("ahora", now).put("orden", order).put("nombre", name).put("marcadores", list).put("pestanas", tabs).put("abrir", send)
        val sealed = seal(key, body.toString(), "bandyt-pedido-1:$id")
        val answer = post(address, "/sincronizar", JSONObject().put("d", id).put("c", sealed), 20000)
        return JSONObject(open(key, answer.getString("c"), "bandyt-respuesta-1:" + sealed.take(16)))
    }

    /**
     * Pregunta a Quickzap de la PC. Llama a part con cada parte y vuelve cuando terminó. Cada una viene atada a este pedido
     * y a su lugar: si falta, sobra o cambia una, no se abre. keep permite cortar desde otro hilo con disconnect().
     */
    fun ask(address: String, key: String, id: String, order: Long, question: JSONObject, keep: (HttpURLConnection) -> Unit = {}, part: (JSONObject) -> Unit) {
        val sealed = seal(key, question.put("orden", order).toString(), "bandyt-pregunta-1:$id")
        val http = URL("http://$address/preguntar").openConnection(java.net.Proxy.NO_PROXY) as HttpURLConnection
        try {
            http.connectTimeout = 2500
            http.readTimeout = 25000 // la PC da una señal cada 8 segundos mientras piensa
            http.instanceFollowRedirects = false
            http.requestMethod = "POST"
            http.doOutput = true
            val data = JSONObject().put("d", id).put("c", sealed).toString().toByteArray()
            http.setFixedLengthStreamingMode(data.size)
            keep(http)
            http.outputStream.use { it.write(data) }
            if (http.responseCode == 403) throw Refused()
            if (http.responseCode != 200) throw IOException("respuesta ${http.responseCode}")
            val lines = http.inputStream.bufferedReader()
            var n = 0
            while (true) {
                val line = lines.readLine() ?: throw IOException("se cortó")
                val p = JSONObject(open(key, JSONObject(line).getString("c"), "bandyt-parte-1:${sealed.take(16)}:${n++}"))
                part(p)
                if (p.optBoolean("fin")) return
            }
        } finally { http.disconnect() }
    }

    fun marks(answer: JSONObject): List<Mark> {
        val a = answer.getJSONArray("marcadores")
        return List(a.length()) { i -> a.getJSONObject(i).let { Mark(it.getString("u"), it.optString("t"), it.optString("f"), it.getDouble("a").toLong(), it.optBoolean("d")) } }
            .filter { it.url.startsWith("http://") || it.url.startsWith("https://") }
    }

    /** La PC cambió de dirección: se pregunta a toda la red. Que conteste cualquiera no importa: sin la clave no sirve. */
    fun find(id: String, target: String = "255.255.255.255"): String? = try {
        DatagramSocket().use { s ->
            s.broadcast = true
            s.soTimeout = 700
            val ask = "bandyt-busca:$id".toByteArray()
            var found: String? = null
            for (i in 0 until 3) {
                s.send(DatagramPacket(ask, ask.size, InetAddress.getByName(target), PORT))
                val p = DatagramPacket(ByteArray(100), 100)
                try { s.receive(p) } catch (e: SocketTimeoutException) { continue }
                val port = String(p.data, 0, p.length).takeIf { it.startsWith("bandyt-aca:") }?.substring(11)?.toIntOrNull() ?: continue
                found = p.address.hostAddress + ":" + port
                break
            }
            found
        }
    } catch (e: IOException) { null }
}
