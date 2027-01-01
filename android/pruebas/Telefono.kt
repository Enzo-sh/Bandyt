import app.bandyt.movil.Link
import app.bandyt.movil.Mark
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** Un teléfono de mentira para probar contra Bandyt en la PC. Estado en un archivo JSON. */
fun main(a: Array<String>) {
    val file = File(a[1])
    when (a[0]) {
        "vincular" -> {
            val (address, once) = Link.parse(a[2])!!
            val id = Link.newId()
            val pc = try { Link.pair(address, once, id, "Galaxy de prueba") } catch (e: Link.Refused) { return println("rechazado") }
            file.writeText(JSONObject().put("yo", id).put("clave", pc.getString("clave")).put("direccion", address).toString())
            println("vinculado con " + pc.getString("nombre"))
        }
        "sincronizar" -> { // marcadores, pestañas y páginas para abrir, en JSON
            val s = JSONObject(file.readText())
            fun list(i: Int) = JSONArray(a.getOrElse(i) { "[]" })
            val marks = list(2).let { m -> List(m.length()) { i -> m.getJSONObject(i).let { Mark(it.getString("u"), it.optString("t"), it.optString("f"), it.getLong("a"), it.optBoolean("d")) } } }
            val shift = a.getOrElse(5) { "0" }.toLong()
            val order = maxOf(s.optLong("orden") + 1, System.currentTimeMillis())
            file.writeText(s.put("orden", order).toString())
            try { println(Link.sync(a.getOrElse(6) { s.getString("direccion") }, s.getString("clave"), s.getString("yo"), order, "Galaxy de prueba", marks, list(3), list(4), System.currentTimeMillis() + shift)) }
            catch (e: Link.Refused) { println("rechazado") }
        }
        "buscar" -> println(Link.find(JSONObject(file.readText()).getString("yo"), "127.0.0.1"))
    }
}
