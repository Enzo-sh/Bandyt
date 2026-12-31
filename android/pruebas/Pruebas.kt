import app.bandyt.movil.Address

var bad = 0
fun same(got: Any?, want: Any?) { if (got != want) { bad++; println("FALLA: $got en lugar de $want") } }

fun main() {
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
