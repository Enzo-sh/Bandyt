package app.bandyt.movil

/**
 * Reglas de bloqueo con la sintaxis de EasyList y Adblock Plus, compiladas a tablas ordenadas.
 * Después de armarse no cambia: se consulta desde varios hilos del motor. Sin Android, para poder probarlo.
 */
class Rules(lists: List<String>) {
    class Page(val allow: Boolean, val keepElements: Boolean, val keepGeneric: Boolean)
    private class Rule(val text: String, val flags: Int, val types: Int, val domains: List<String>, val scope: Int)
    private class Hide(val selector: String, val domains: List<String>)
    private class Index(val rules: List<Rule>) {
        val tokens: LongArray
        val loose = ArrayList<Rule>()
        init {
            val uses = HashMap<Int, Int>()
            val all = rules.map { candidates(it) }
            all.forEach { c -> c.forEach { uses[it] = (uses[it] ?: 0) + 1 } }
            val out = ArrayList<Long>(rules.size)
            rules.forEachIndexed { i, r ->
                val best = all[i].minByOrNull { (uses[it] ?: 0) + if (it in common) 100000 else 0 }
                if (best == null) loose.add(r) else out.add(best.toLong() shl 32 or i.toLong())
            }
            tokens = out.toLongArray().also { it.sort() }
        }
    }

    private val hosts: LongArray
    private val thirdHosts: LongArray
    private val generic: LongArray
    private val block: Index
    private val allow: Index
    private val pages = ArrayList<Rule>()
    private val hide = HashMap<String, MutableList<Hide>>()
    private val keep = HashMap<String, MutableList<String>>()
    private val complex = ArrayList<String>()
    var count = 0
        private set

    init {
        val h = ArrayList<Long>()
        val t = ArrayList<Long>()
        val g = ArrayList<Long>()
        val b = ArrayList<Rule>()
        val a = ArrayList<Rule>()
        for (list in lists) for (raw in list.lineSequence()) {
            val line = raw.trim()
            if (line.length < 3 || line.length > 2000 || line[0] == '!' || line[0] == '[') continue
            val hash = line.indexOf('#')
            if (hash >= 0 && hash + 2 < line.length) {
                if (line[hash + 1] == '#') { element(line, hash, false, g); continue }
                if (line.startsWith("#@#", hash)) { element(line, hash, true, g); continue }
                if (line.startsWith("#?#", hash) || line.startsWith("#$#", hash) || line.startsWith("#@", hash)) continue
            }
            network(line, h, t, b, a)
        }
        hosts = h.toLongArray().also { it.sort() }
        thirdHosts = t.toLongArray().also { it.sort() }
        generic = g.toLongArray().also { it.sort() }
        block = Index(b)
        allow = Index(a)
    }

    private fun element(line: String, mark: Int, exception: Boolean, g: MutableList<Long>) {
        val s = line.substring(mark + if (exception) 3 else 2).trim()
        if (s.isEmpty() || s[0] == '+' || s[0] == '^' || s.length > 900 || unsupported.any { it in s }) return
        val domains = line.substring(0, mark).lowercase().split(',').map { it.trim() }.filter { it.isNotEmpty() }
        count++
        if (exception) { (domains.ifEmpty { listOf("") }).forEach { keep.getOrPut(it) { ArrayList(1) }.add(s) }; return }
        val inside = domains.filter { it[0] != '~' }
        if (inside.isEmpty()) {
            if (domains.isNotEmpty()) hide.getOrPut("") { ArrayList() }.add(Hide(s, domains))
            else if ((s[0] == '.' || s[0] == '#') && s.length > 1 && (1 until s.length).all { s[it].let { c -> c in 'a'..'z' || c in 'A'..'Z' || c in '0'..'9' || c == '_' || c == '-' } }) g.add(digest(s, 0, s.length))
            else complex.add(s)
            return
        }
        val rule = Hide(s, if (inside.size == domains.size) emptyList() else domains)
        inside.forEach { hide.getOrPut(it) { ArrayList(1) }.add(rule) }
    }

    private fun network(raw: String, hosts: MutableList<Long>, third: MutableList<Long>, block: MutableList<Rule>, allow: MutableList<Rule>) {
        val exception = raw.startsWith("@@")
        var line = if (exception) raw.substring(2) else raw
        var flags = 0
        var only = 0
        var except = 0
        var scope = REQUEST
        var domains = emptyList<String>()
        val dollar = line.lastIndexOf('$')
        if (dollar > 0 && dollar + 1 < line.length && (line[dollar + 1] == '~' || line[dollar + 1] in 'a'..'z') && line.indexOf('/', dollar) < 0) {
            for (o in line.substring(dollar + 1).lowercase().split(',')) {
                val no = o.startsWith("~")
                val name = if (no) o.substring(1) else o
                val type = typeNames[name]
                when {
                    type != null -> if (no) except = except or type else only = only or type
                    name == "third-party" || name == "3p" -> flags = flags or if (no) FIRST else THIRD
                    name == "first-party" || name == "1p" -> flags = flags or if (no) THIRD else FIRST
                    name.startsWith("domain=") || name.startsWith("from=") -> domains = name.substringAfter('=').split('|').map { it.trim() }.filter { it.isNotEmpty() }
                    name == "document" || name == "doc" -> { if (no) continue; if (!exception) return; scope = ALLOW }
                    (name == "elemhide" || name == "ehide") && exception -> scope = ELEMENTS
                    (name == "generichide" || name == "ghide") && exception -> scope = GENERIC
                    name == "important" || name == "match-case" || name == "all" || name == "genericblock" -> {}
                    else -> return
                }
            }
            line = line.substring(0, dollar)
        }
        if (line.length > 1 && line.startsWith("/") && line.endsWith("/")) return
        if (line.startsWith("||")) { flags = flags or HOST; line = line.substring(2) }
        else if (line.startsWith("|")) { flags = flags or START; line = line.substring(1) }
        if (line.endsWith("|")) { flags = flags or END; line = line.dropLast(1) }
        if (flags and (HOST or START) == 0) line = line.trimStart('*')
        if (flags and END == 0) line = line.trimEnd('*')
        if (line.length < 3 && domains.isEmpty() && scope == REQUEST) return
        count++
        line = line.lowercase()
        val types = if (only != 0) only else ANY and except.inv()
        if (!exception && flags and HOST != 0 && flags and (FIRST or END) == 0 && types == ANY && domains.isEmpty() && line.endsWith("^")) {
            val n = line.length - 1
            if (line.indexOf('.') in 0 until n && (0 until n).all { !separator(line[it]) && line[it] != '%' }) {
                (if (flags and THIRD != 0) third else hosts).add(digest(line, 0, n))
                return
            }
        }
        val rule = Rule(line, flags, types, domains, scope)
        if (scope != REQUEST) pages.add(rule) else (if (exception) allow else block).add(rule)
    }

    private fun matches(r: Rule, url: String, host: String, page: String): Boolean {
        if (r.domains.isNotEmpty() && !allowedOn(r.domains, page)) return false
        val end = r.flags and END != 0
        if (r.flags and START != 0) return glob(r.text, url, 0, end)
        if (r.flags and HOST != 0) {
            val at = url.indexOf(host, url.indexOf("://") + 3)
            if (at < 0) return false
            for (i in host.indices) if ((i == 0 || host[i - 1] == '.') && glob(r.text, url, at + i, end)) return true
            return false
        }
        if (r.text.isEmpty()) return true
        val first = r.text[0]
        for (i in url.indices) if ((first == url[i] || first == '^' || first == '*') && glob(r.text, url, i, end)) return true
        return false
    }

    private fun search(x: Index, url: String, host: String, page: String, type: Int, third: Boolean): Boolean {
        fun fits(r: Rule) = r.types and type != 0 && !(r.flags and THIRD != 0 && !third) && !(r.flags and FIRST != 0 && third) && matches(r, url, host, page)
        for (r in x.loose) if (fits(r)) return true
        var i = 0
        while (i < url.length) {
            if (!word(url[i])) { i++; continue }
            var e = i
            while (e < url.length && word(url[e])) e++
            val token = digest(url, i, e).toInt().toLong() shl 32
            var k = x.tokens.binarySearch(token).let { if (it < 0) -it - 1 else it }
            while (k < x.tokens.size && x.tokens[k] shr 32 == token shr 32) { if (fits(x.rules[x.tokens[k].toInt()])) return true; k++ }
            i = e
        }
        return false
    }

    /** Dirección completa en minúsculas. type: una o varias clases de pedido. */
    fun blocks(url: String, page: String, type: Int): Boolean {
        val host = Address.host(url)
        if (host.isEmpty() || page.isEmpty()) return false
        val third = !Address.sameSite(host, page)
        val hit = parents(host).any { from -> digest(host, from, host.length).let { d -> hosts.binarySearch(d) >= 0 || (third && thirdHosts.binarySearch(d) >= 0) } }
        return (hit || search(block, url, host, page, type, third)) && !search(allow, url, host, page, type, third)
    }

    fun page(url: String): Page {
        val host = Address.host(url)
        fun on(scope: Int) = pages.any { it.scope == scope && matches(it, url, host, host) }
        return Page(on(ALLOW), on(ELEMENTS), on(GENERIC))
    }

    private fun excepted(host: String) = (listOf("") + parents(host).map { host.substring(it) }).flatMap { keep[it] ?: emptyList<String>() }.toHashSet()

    /** Lo que se oculta en un sitio, sin mirar la página. */
    fun selectors(host: String, p: Page): List<String> {
        if (p.allow || p.keepElements) return emptyList()
        val out = ArrayList<String>()
        if (!p.keepGeneric) { out.addAll(complex); hide[""]?.forEach { if (allowedOn(it.domains, host)) out.add(it.selector) } }
        parents(host).forEach { from -> hide[host.substring(from)]?.forEach { if (it.domains.isEmpty() || allowedOn(it.domains, host)) out.add(it.selector) } }
        val no = excepted(host)
        return if (no.isEmpty()) out else out.filter { it !in no }
    }

    /** De las clases e ids que usa la página, las que son de anuncios. */
    fun present(names: List<String>, host: String, p: Page): List<String> {
        if (p.allow || p.keepElements || p.keepGeneric) return emptyList()
        val out = names.filter { generic.binarySearch(digest(it, 0, it.length)) >= 0 }
        return if (out.isEmpty()) out else excepted(host).let { no -> out.filter { it !in no } }
    }

    companion object {
        const val SCRIPT = 1; const val IMAGE = 2; const val STYLE = 4; const val XHR = 8; const val FRAME = 16; const val FONT = 32; const val MEDIA = 64
        private const val ANY = 2047
        private const val THIRD = 1; private const val FIRST = 2; private const val HOST = 4; private const val START = 8; private const val END = 16
        private const val REQUEST = 0; private const val ALLOW = 1; private const val ELEMENTS = 2; private const val GENERIC = 3
        private val typeNames = mapOf("script" to SCRIPT, "image" to IMAGE, "stylesheet" to STYLE, "css" to STYLE, "xmlhttprequest" to XHR, "xhr" to XHR, "subdocument" to FRAME, "frame" to FRAME,
            "font" to FONT, "media" to MEDIA, "websocket" to 128, "ping" to 256, "beacon" to 256, "object" to 512, "other" to 1024)
        private val unsupported = listOf("{", "}", "/*", ":-abp-", ":has-text", ":matches-", ":remove", ":style(", ":upward", ":xpath")
        private val common = listOf("http", "https", "www", "com", "net", "js", "html", "css", "php", "gif", "png", "jpg").map { digest(it, 0, it.length).toInt() }.toHashSet()

        private fun word(c: Char) = c in 'a'..'z' || c in '0'..'9' || c == '%'
        private fun separator(c: Char) = !word(c) && c != '_' && c != '-' && c != '.'
        private fun digest(s: String, from: Int, to: Int): Long {
            var h = -3750763034362895579L
            for (i in from until to) h = (h xor s[i].code.toLong()) * 1099511628211L
            return h xor (h ushr 29)
        }
        private fun parents(host: String): List<Int> {
            val out = ArrayList<Int>(4)
            var i = 0
            while (true) { out.add(i); i = host.indexOf('.', i); if (i < 0) return out; i++ }
        }
        private fun under(host: String, d: String) = host.endsWith(d) && (host.length == d.length || host[host.length - d.length - 1] == '.')
        private fun allowedOn(list: List<String>, page: String): Boolean {
            var wants = false
            var inside = false
            for (d in list) if (d[0] == '~') { if (under(page, d.substring(1))) return false } else { wants = true; inside = inside || under(page, d) }
            return !wants || inside
        }
        private fun candidates(r: Rule): List<Int> {
            val t = r.text
            val out = ArrayList<Int>(4)
            var i = 0
            while (i < t.length) {
                if (!word(t[i])) { i++; continue }
                var e = i
                while (e < t.length && word(t[e])) e++
                val left = if (i > 0) t[i - 1] != '*' else r.flags and (HOST or START) != 0
                val right = if (e < t.length) t[e] != '*' else r.flags and END != 0
                if (left && right && e - i >= 2) out.add(digest(t, i, e).toInt())
                i = e
            }
            return out
        }
        /** '*' es cualquier cosa; '^', un separador o el final. */
        private fun glob(p: String, s: String, from: Int, toEnd: Boolean): Boolean {
            var i = 0
            var k = from
            var star = -1
            var back = 0
            while (true) {
                if (i == p.length) { if (!toEnd || k == s.length) return true }
                else if (p[i] == '*') { star = ++i; back = k; continue }
                else if (k < s.length && (p[i] == s[k] || (p[i] == '^' && separator(s[k])))) { i++; k++; continue }
                else if (k == s.length && p[i] == '^' && i + 1 == p.length) return true
                if (star < 0 || back >= s.length) return false
                i = star
                k = ++back
            }
        }
    }
}
