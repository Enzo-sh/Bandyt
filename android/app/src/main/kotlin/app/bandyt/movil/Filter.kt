package app.bandyt.movil

import android.content.Context
import android.webkit.WebResourceResponse
import java.io.ByteArrayInputStream

/** Corta pedidos de terceros a dominios de publicidad y rastreo. Se llama desde hilos del motor. */
class Filter(c: Context) {
    private val hosts: Set<String> = c.assets.open("rastreadores.txt").bufferedReader().useLines { lines ->
        lines.map { it.trim() }.filter { it.isNotEmpty() && !it.startsWith("#") }.toHashSet()
    }

    fun blocks(host: String, page: String) = page.isNotEmpty() && Address.covers(hosts, host) && !Address.sameSite(host, page)
    fun empty() = WebResourceResponse("text/plain", "utf-8", 403, "Bloqueado", emptyMap(), ByteArrayInputStream(ByteArray(0)))
}
