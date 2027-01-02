package app.bandyt.movil

import java.net.URLDecoder
import java.net.URLEncoder

/** Interpretación de lo que se escribe y formato de direcciones. Sin Android, para poder probarlo. */
object Address {
    class Engine(val id: String, val name: String, val url: String)

    val engines = listOf(
        Engine("duckduckgo", "DuckDuckGo", "https://duckduckgo.com/?q=%s"),
        Engine("google", "Google", "https://www.google.com/search?q=%s"),
        Engine("brave", "Brave Search", "https://search.brave.com/search?q=%s"),
        Engine("bing", "Bing", "https://www.bing.com/search?q=%s"),
        Engine("startpage", "Startpage", "https://www.startpage.com/sp/search?query=%s"),
        Engine("wikipedia", "Wikipedia", "https://es.wikipedia.org/w/index.php?search=%s"))

    fun engine(id: String) = engines.firstOrNull { it.id == id } ?: engines[0]

    fun search(text: String, engine: String) = engine(engine).url.replace("%s", URLEncoder.encode(text.trim(), "UTF-8"))

    private val scheme = Regex("^(https?|about):", RegexOption.IGNORE_CASE)
    private val domain = Regex("^([\\p{L}\\p{N}]([\\p{L}\\p{N}-]*[\\p{L}\\p{N}])?\\.)+[\\p{L}]{2,}\\.?$")
    private val ip = Regex("^\\d{1,3}(\\.\\d{1,3}){3}$")

    /** La dirección que corresponde a un texto, o null si es una búsqueda. */
    fun parse(text: String): String? {
        val t = text.trim()
        if (t.isEmpty() || t.any { it.isWhitespace() }) return null
        if (scheme.containsMatchIn(t)) return if (t.equals("about:blank", true) || host(t).isNotEmpty()) t else null
        val authority = t.substringBefore('/').substringBefore('?').substringBefore('#')
        if (authority.contains('@')) return null
        val name = authority.substringBefore(':')
        val port = authority.substringAfter(':', "")
        if (port.isNotEmpty() && port.toIntOrNull()?.let { it in 1..65535 } != true) return null
        if (authority.endsWith(":")) return null
        val known = domain.matches(name) || ip.matches(name) || name == "localhost"
        if (!known) return null
        return (if (isLocal(name)) "http://" else "https://") + t
    }

    fun resolve(text: String, engine: String) = parse(text) ?: search(text, engine)

    fun host(url: String): String {
        val rest = url.substringAfter("://", "")
        if (rest.isEmpty()) return ""
        val authority = rest.split('/', '?', '#', '\\')[0].substringAfterLast('@')
        return (if (authority.startsWith("[")) authority.substringBefore(']') + "]" else authority.substringBefore(':')).lowercase()
    }

    // Archivos abiertos desde otra aplicación (Opened.kt). «.invalid» no existe en internet, por norma.
    private const val LOCAL = ".archivo.invalid"
    fun localFile(id: String, name: String) = "https://$id$LOCAL/" + URLEncoder.encode(safeName(name), "UTF-8").replace("+", "%20")
    fun isLocalFile(url: String) = url.startsWith("https://") && host(url).endsWith(LOCAL)

    fun pretty(url: String) = if (isLocalFile(url)) decode(url.substringAfter("://").substringAfter('/').substringBefore('?').substringBefore('#')) else host(url).removePrefix("www.").removePrefix("m.").ifEmpty { url }

    /** Red local o el propio teléfono: no se les exige HTTPS. */
    fun isLocal(host: String): Boolean {
        if (host == "localhost" || !host.contains('.') || host.endsWith(".local") || host.endsWith(".lan") || host.endsWith(".home.arpa")) return true
        if (!ip.matches(host)) return false
        val p = host.split('.').map { it.toInt() }
        return p[0] == 10 || p[0] == 127 || (p[0] == 192 && p[1] == 168) || (p[0] == 172 && p[1] in 16..31) || (p[0] == 169 && p[1] == 254)
    }

    /** La misma página traducida por Google, o null si no se puede: red local, o ya es una traducción. */
    fun translated(url: String, to: String): String? {
        val host = host(url)
        if (!url.startsWith("http") || isLocal(host) || host.endsWith(".translate.goog") || host == "translate.google.com") return null
        return "https://translate.google.com/translate?sl=auto&tl=" + to + "&u=" + URLEncoder.encode(url, "UTF-8")
    }

    /** Google no deja iniciar sesión desde el componente web de Android. */
    fun isGoogleLogin(url: String) = host(url).let { it == "accounts.google.com" || it == "accounts.youtube.com" }

    fun covers(set: Set<String>, host: String): Boolean {
        var h = host
        while (true) {
            if (h in set) return true
            val dot = h.indexOf('.')
            if (dot < 0) return false
            h = h.substring(dot + 1)
        }
    }

    fun sameSite(a: String, b: String) = site(a) == site(b)
    private fun site(h: String): String {
        val p = h.split('.')
        val country = p.size > 2 && p.last().length == 2 && p[p.size - 2].length <= 3
        return p.takeLast(if (country) 3 else 2).joinToString(".")
    }

    /** Nombre de archivo sin rutas ni caracteres que confundan. */
    fun safeName(name: String): String {
        val clean = name.substringAfterLast('/').substringAfterLast('\\').replace(Regex("[\\x00-\\x1f:*?\"<>|\\u202a-\\u202e\\u2066-\\u2069]"), "_").trim().trimStart('.')
        return if (clean.isEmpty()) "descarga" else clean.takeLast(120)
    }

    fun decode(s: String): String = try { URLDecoder.decode(s, "UTF-8") } catch (e: Exception) { s }
}
