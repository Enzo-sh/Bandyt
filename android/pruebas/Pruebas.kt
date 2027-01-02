import app.bandyt.movil.Address
import app.bandyt.movil.Link
import app.bandyt.movil.Rules

var bad = 0
fun same(got: Any?, want: Any?) { if (got != want) { bad++; println("FALLA: $got en lugar de $want") } }

fun reglas() {
    val r = Rules(listOf("! nota\n||ads.com^\n||mide.net^\$third-party\n/banner/*/aviso.\$image\n|https://x.org/a|\n||cdn.com/ad^\$script,domain=diario.com|~foro.diario.com\n@@||ads.com/vital.js\n@@||amigo.com^\$document\n" +
        "##.ad-box\n##div[data-ad]\ndiario.com##.propio\n~blog.com##.resto > a\nlibre.com#@#.ad-box\n@@||quieto.com^\$generichide\na.com#?#.x:-abp-has(b)\n||malo.com^\$redirect=x\n"))
    fun b(u: String, page: String = "sitio.com", t: Int = Rules.SCRIPT) = r.blocks(u, page, t)
    same(b("https://x.ads.com/a.js"), true); same(b("https://noads.com/a.js"), false); same(b("https://ads.com/vital.js"), false)
    same(b("https://mide.net/a.js"), true); same(b("https://mide.net/a.js", "www.mide.net"), false)
    same(b("https://s.com/banner/9/aviso.gif", t = Rules.IMAGE), true); same(b("https://s.com/banner/9/aviso.gif"), false)
    same(b("https://x.org/a"), true); same(b("https://x.org/ab"), false)
    same(b("https://cdn.com/ad?x", "diario.com"), true); same(b("https://cdn.com/ad?x", "foro.diario.com"), false); same(b("https://cdn.com/ad?x"), false); same(b("https://cdn.com/adorno", "diario.com"), false)
    same(b("https://malo.com/"), false)
    fun p(u: String) = r.page(u)
    same(p("https://amigo.com/").allow, true); same(p("https://otro.com/").allow, false)
    same(r.selectors("www.diario.com", p("https://www.diario.com/")), listOf("div[data-ad]", ".resto > a", ".propio"))
    same(r.selectors("blog.com", p("https://blog.com/")), listOf("div[data-ad]")); same(r.selectors("quieto.com", p("https://quieto.com/")), emptyList<String>())
    same(r.present(listOf(".ad-box", ".nota"), "diario.com", p("https://diario.com/")), listOf(".ad-box")); same(r.present(listOf(".ad-box"), "libre.com", p("https://libre.com/")), emptyList<String>())
    same(Address.translated("https://a.com/x?b=1", "es"), "https://translate.google.com/translate?sl=auto&tl=es&u=https%3A%2F%2Fa.com%2Fx%3Fb%3D1"); same(Address.translated("http://192.168.0.1/", "es"), null)
    val real = System.getenv("LISTAS")?.split(' ')?.map { java.io.File(it).readText() } ?: return
    val t = System.nanoTime(); val full = Rules(real); println("${full.count} reglas en ${(System.nanoTime() - t) / 1000000} ms")
    for (u in listOf("https://securepubads.g.doubleclick.net/tag/js/gpt.js", "https://www.google-analytics.com/analytics.js", "https://connect.facebook.net/en_us/fbevents.js")) same(full.blocks(u, "infobae.com", Rules.SCRIPT), true)
    for (u in listOf("https://cdn.jsdelivr.net/npm/vue@3/dist/vue.global.js", "https://www.youtube.com/s/player/abc/base.js", "https://accounts.google.com/gsi/client")) same(full.blocks(u, "infobae.com", Rules.SCRIPT or Rules.XHR), false)
    val q = System.nanoTime(); repeat(20000) { full.blocks("https://cdn.ejemplo$it.com/assets/js/main.${it * 7919}.chunk.js?v=1.2&lang=es", "ejemplo.com", Rules.SCRIPT) }; println("${(System.nanoTime() - q) / 20000000.0} us por pedido")
    System.gc(); println("${(Runtime.getRuntime().totalMemory() - Runtime.getRuntime().freeMemory()) / 1048576} MB en uso"); same(full.count > 100000, true)
}

fun vinculo() {
    val k = "A".repeat(43)
    same(Link.parse("bandyt://vincular?d=192.168.1.5:47821&k=$k"), "192.168.1.5:47821" to k); same(Link.parse("http://10.0.0.2:47822/#$k"), "10.0.0.2:47822" to k)
    same(Link.parse("bandyt://vincular?d=8.8.8.8:47821&k=$k"), null); same(Link.parse("bandyt://vincular?d=sitio.com:80&k=$k"), null); same(Link.parse("bandyt://vincular?d=192.168.1.5:47821&k=corta"), null)
    val s = Link.seal(k, "hola ñ", "uso-1")
    same(Link.open(k, s, "uso-1"), "hola ñ"); same(s == Link.seal(k, "hola ñ", "uso-1"), false)
    for ((clave, uso) in listOf(k to "uso-2", "B".repeat(43) to "uso-1")) same(try { Link.open(clave, s, uso) } catch (e: java.security.GeneralSecurityException) { null }, null)
}

fun main() {
    reglas()
    vinculo()
    same(Address.parse("github.com/a?b=1"), "https://github.com/a?b=1")
    same(Address.parse("http://x.org"), "http://x.org")
    same(Address.parse("192.168.0.1:8080/x"), "http://192.168.0.1:8080/x")
    same(Address.parse("localhost:3000"), "http://localhost:3000")
    same(Address.parse("ñandú.com.ar"), "https://ñandú.com.ar")
    for (s in listOf("hola mundo", "gato", "3.14", "2+2", "javascript:alert(1)", "file:///etc/passwd", "a@b.com", "x.com:99999", "intent://x", "")) same(Address.parse(s), null)
    same(Address.resolve("c++ & java", "google"), "https://www.google.com/search?q=c%2B%2B+%26+java")
    same(Address.host("https://User:p@WWW.Google.com:443/a?b"), "www.google.com")
    same(Address.host("https://banco.com\\@malo.com/"), "banco.com")
    same(Address.pretty("https://www.a.com/x"), "a.com")
    val f = Address.localFile("abc", "Mi página #1.html")
    same(f, "https://abc.archivo.invalid/Mi%20p%C3%A1gina%20%231.html"); same(Address.isLocalFile(f), true); same(Address.pretty(f), "Mi página #1.html")
    for (u in listOf("https://archivo.invalid.malo.com/a", "https://malo.com/?.archivo.invalid", "http://abc.archivo.invalid/")) same(Address.isLocalFile(u), false)
    same(Address.isLocal("192.168.1.9"), true); same(Address.isLocal("8.8.8.8"), false); same(Address.isLocal("172.20.0.1"), true)
    same(Address.isGoogleLogin("https://accounts.google.com/x"), true); same(Address.isGoogleLogin("https://accounts.google.com.malo.com/x"), false)
    val set = setOf("doubleclick.net")
    same(Address.covers(set, "ad.x.doubleclick.net"), true); same(Address.covers(set, "nodoubleclick.net"), false)
    same(Address.sameSite("a.clarin.com.ar", "clarin.com.ar"), true); same(Address.sameSite("a.com", "b.com"), false)
    same(Address.safeName("../../etc/passwd"), "passwd"); same(Address.safeName("foto\u202Egpj.apk"), "foto_gpj.apk"); same(Address.safeName("..."), "descarga")
    val ua = "Mozilla/5.0 (Linux; Android 14; SM-A546E Build/UP1A; wv) AppleWebKit/537.36 (KHTML, like Gecko) Version/4.0 Chrome/140.0.0.0 Mobile Safari/537.36"
    same(ua.replace("; wv)", ")").replace(Regex(" Version/\\d+\\.\\d+"), ""), "Mozilla/5.0 (Linux; Android 14; SM-A546E Build/UP1A) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0.0.0 Mobile Safari/537.36")
    println(if (bad == 0) "Todo bien" else "$bad con falla")
}
