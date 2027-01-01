package app.bandyt.movil

import android.content.ContentValues
import android.content.Context
import android.database.sqlite.SQLiteDatabase
import android.database.sqlite.SQLiteOpenHelper

class Entry(val url: String, val title: String, val at: Long = 0)

class Prefs(c: Context) {
    private val p = c.getSharedPreferences("ajustes", Context.MODE_PRIVATE)
    private fun flag(key: String, def: Boolean) = p.getBoolean(key, def)
    var engine: String
        get() = p.getString("buscador", "duckduckgo")!!
        set(v) = p.edit().putString("buscador", v).apply()
    var textZoom: Int
        get() = p.getInt("texto", 100)
        set(v) = p.edit().putInt("texto", v).apply()
    val blockAds get() = flag(BLOCK, true)
    val hideAds get() = flag(HIDE, true)
    /** Sitios donde no se bloquea. */
    var exceptions: Set<String>
        get() = p.getStringSet("sinBloqueo", emptySet())!!
        set(v) = p.edit().putStringSet("sinBloqueo", HashSet(v)).apply()
    var ownRules: String
        get() = p.getString("reglasPropias", "")!!
        set(v) = p.edit().putString("reglasPropias", v).apply()
    /** Ya se avisó que traducir pasa por Google. */
    var translateKnown: Boolean
        get() = flag("traducirAviso", false)
        set(v) = p.edit().putBoolean("traducirAviso", v).apply()
    var reader: Reader.Style
        get() = Reader.Style(p.getInt("lecturaLetra", 19), p.getString("lecturaFondo", "")!!, flag("lecturaRemates", false), p.getFloat("lecturaVoz", 1f))
        set(v) = p.edit().putInt("lecturaLetra", v.size).putString("lecturaFondo", v.tone).putBoolean("lecturaRemates", v.serif).putFloat("lecturaVoz", v.rate).apply()
    val httpsFirst get() = flag(HTTPS, true)
    val thirdPartyCookies get() = flag(THIRD, false)
    val restoreTabs get() = flag(RESTORE, true)
    val rememberHistory get() = flag(HISTORY, true)
    val darkPages get() = flag(DARK, false)
    fun get(key: String) = flag(key, key != THIRD && key != DARK)
    fun set(key: String, v: Boolean) = p.edit().putBoolean(key, v).apply()

    companion object {
        const val BLOCK = "bloquear"
        const val HIDE = "ocultar"
        const val HTTPS = "https"
        const val THIRD = "terceros"
        const val RESTORE = "restaurar"
        const val HISTORY = "historial"
        const val DARK = "paginasOscuras"
        const val UPDATES = "versiones"
    }
}

/** Historial y marcadores. */
class Store private constructor(c: Context) : SQLiteOpenHelper(c, "bandyt.db", null, 2) {
    override fun onCreate(db: SQLiteDatabase) {
        db.execSQL("CREATE TABLE history(url TEXT PRIMARY KEY, title TEXT NOT NULL, visits INTEGER NOT NULL DEFAULT 1, at INTEGER NOT NULL)")
        db.execSQL("CREATE INDEX history_at ON history(at DESC)")
        db.execSQL("CREATE TABLE bookmarks(url TEXT PRIMARY KEY, title TEXT NOT NULL, at INTEGER NOT NULL)")
        onUpgrade(db, 1, 2)
    }

    override fun onUpgrade(db: SQLiteDatabase, old: Int, new: Int) {
        if (old >= 2) return
        // Para sincronizar: cuándo cambió cada marcador y cuáles se borraron. Lo llevan los disparadores.
        val now = "CAST((julianday('now')-2440587.5)*86400000 AS INTEGER)"
        db.execSQL("ALTER TABLE bookmarks ADD COLUMN folder TEXT NOT NULL DEFAULT ''")
        db.execSQL("ALTER TABLE bookmarks ADD COLUMN changed INTEGER NOT NULL DEFAULT 0")
        db.execSQL("UPDATE bookmarks SET changed=at")
        db.execSQL("CREATE TABLE bookmarks_gone(url TEXT PRIMARY KEY, at INTEGER NOT NULL)")
        db.execSQL("CREATE TRIGGER bookmarks_added AFTER INSERT ON bookmarks BEGIN UPDATE bookmarks SET changed=$now WHERE url=NEW.url AND changed=0; DELETE FROM bookmarks_gone WHERE url=NEW.url; END")
        db.execSQL("CREATE TRIGGER bookmarks_edited AFTER UPDATE OF title,folder ON bookmarks WHEN OLD.title<>NEW.title OR OLD.folder<>NEW.folder BEGIN UPDATE bookmarks SET changed=$now WHERE url=NEW.url; END")
        db.execSQL("CREATE TRIGGER bookmarks_removed AFTER DELETE ON bookmarks BEGIN INSERT OR REPLACE INTO bookmarks_gone(url,at) VALUES(OLD.url,$now); END")
    }

    /** Todos los marcadores y los borrados, con su fecha. */
    fun syncMarks(): List<Mark> {
        val out = ArrayList<Mark>()
        readableDatabase.rawQuery("SELECT url,title,folder,changed FROM bookmarks", null).use { c -> while (c.moveToNext()) out.add(Mark(c.getString(0), c.getString(1), c.getString(2), c.getLong(3))) }
        readableDatabase.rawQuery("SELECT url,at FROM bookmarks_gone", null).use { c -> while (c.moveToNext()) out.add(Mark(c.getString(0), "", "", c.getLong(1), true)) }
        return out
    }

    /** Aplica lo que en la PC es más nuevo que acá. */
    fun syncApply(marks: List<Mark>) {
        val mine = syncMarks().associate { it.url to it.at }
        val db = writableDatabase
        db.beginTransaction()
        try {
            for (m in marks) {
                if (m.at <= (mine[m.url] ?: 0)) continue
                db.delete("bookmarks", "url=?", arrayOf(m.url))
                if (m.gone) db.execSQL("INSERT OR REPLACE INTO bookmarks_gone(url,at) VALUES(?,?)", arrayOf<Any>(m.url, m.at))
                else db.execSQL("INSERT INTO bookmarks(url,title,at,folder,changed) VALUES(?,?,?,?,?)", arrayOf<Any>(m.url, m.title.ifEmpty { m.url }, m.at, m.folder, m.at))
            }
            db.execSQL("DELETE FROM bookmarks_gone WHERE at<?", arrayOf<Any>(System.currentTimeMillis() - 180L * 86400000))
            db.setTransactionSuccessful()
        } finally { db.endTransaction() }
    }

    fun visit(url: String, title: String) {
        val now = System.currentTimeMillis()
        val db = writableDatabase
        val v = ContentValues().apply { put("title", title); put("at", now) }
        if (db.update("history", v, "url=?", arrayOf(url)) == 0)
            db.insert("history", null, v.apply { put("url", url) })
        else db.execSQL("UPDATE history SET visits=visits+1 WHERE url=?", arrayOf(url))
        if (now % 50 == 0L) db.execSQL("DELETE FROM history WHERE at < ?", arrayOf<Any>(now - 90L * 86400000))
    }

    private fun list(sql: String, vararg args: String): List<Entry> {
        val out = ArrayList<Entry>()
        readableDatabase.rawQuery(sql, args).use { c -> while (c.moveToNext()) out.add(Entry(c.getString(0), c.getString(1), c.getLong(2))) }
        return out
    }

    private fun like(q: String) = "%" + q.trim().replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%"
    fun history(q: String) = list("SELECT url,title,at FROM history WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\' ORDER BY at DESC LIMIT 500", like(q), like(q))
    fun bookmarks(q: String) = list("SELECT url,title,at FROM bookmarks WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\' ORDER BY title COLLATE NOCASE", like(q), like(q))
    fun suggest(q: String) = list("SELECT url,title,max(w) FROM (SELECT url,title,visits AS w FROM history UNION ALL SELECT url,title,1000 FROM bookmarks) " +
        "WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\' GROUP BY url ORDER BY max(w) DESC LIMIT 6", like(q), like(q))
    fun recent() = list("SELECT url,title,at FROM history WHERE title<>'' ORDER BY at DESC LIMIT 12").distinctBy { Address.host(it.url) }.take(4)
    fun tiles() = (list("SELECT url,title,at FROM bookmarks ORDER BY at LIMIT 8") + list("SELECT url,title,at FROM history WHERE visits>1 ORDER BY visits DESC LIMIT 16"))
        .distinctBy { Address.host(it.url) }.take(8)

    fun isBookmarked(url: String) = readableDatabase.rawQuery("SELECT 1 FROM bookmarks WHERE url=?", arrayOf(url)).use { it.moveToFirst() }
    fun bookmark(url: String, title: String) {
        if (!isBookmarked(url)) writableDatabase.insert("bookmarks", null, ContentValues().apply { put("url", url); put("title", title); put("at", System.currentTimeMillis()) })
    }
    fun removeBookmark(url: String) { writableDatabase.delete("bookmarks", "url=?", arrayOf(url)) }
    fun removeHistory(url: String) { writableDatabase.delete("history", "url=?", arrayOf(url)) }
    fun clearHistory() { writableDatabase.delete("history", null, null) }

    companion object {
        private var one: Store? = null
        @Synchronized fun get(c: Context) = one ?: Store(c.applicationContext).also { one = it }
    }
}
