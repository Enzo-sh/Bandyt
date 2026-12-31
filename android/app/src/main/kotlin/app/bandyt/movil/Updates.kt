package app.bandyt.movil

import android.app.Activity
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.PackageInstaller
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.widget.ProgressBar
import android.widget.TextView
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

/** Versiones publicadas en GitHub. Android exige además que estén firmadas con la misma clave que la instalada. */
object Updates {
    private const val BASE = "https://github.com/Enzo-sh/Bandyt/releases"
    class Found(val code: Int, val version: String, val url: String, val sha256: String)

    @Suppress("DEPRECATION")
    fun installed(c: Context) = c.packageManager.getPackageInfo(c.packageName, 0).versionCode

    private fun open(url: String): HttpURLConnection {
        val c = URL(url).openConnection() as HttpURLConnection
        c.connectTimeout = 15000
        c.readTimeout = 30000
        if (c.responseCode != 200) { c.disconnect(); throw IOException("respuesta ${c.responseCode}") }
        return c
    }

    /** null si está al día. Bloquea: llamar fuera del hilo principal. */
    fun search(c: Context): Found? {
        val http = open("$BASE/latest/download/version.json")
        val text = try { http.inputStream.bufferedReader().use { r -> CharArray(8192).let { b -> var n = 0; while (n < b.size) { val k = r.read(b, n, b.size - n); if (k < 0) break; n += k }; String(b, 0, n) } } } finally { http.disconnect() }
        val all = JSONObject(text)
        val a = all.getJSONObject("android")
        val tag = all.getString("etiqueta")
        val file = a.getString("archivo")
        val plain = Regex("[\\w.-]{1,80}")
        if (!plain.matches(tag) || !plain.matches(file)) throw IOException("ficha no válida")
        return if (a.getInt("codigo") > installed(c)) Found(a.getInt("codigo"), a.getString("version"), "$BASE/download/$tag/$file", a.getString("sha256")) else null
    }

    fun download(f: Found, to: File, progress: (Int) -> Unit) {
        val http = open(f.url)
        try {
            val total = http.contentLength
            val sum = MessageDigest.getInstance("SHA-256")
            http.inputStream.use { input -> to.outputStream().use { out ->
                val b = ByteArray(32768)
                var done = 0L
                while (true) {
                    val n = input.read(b)
                    if (n < 0) break
                    done += n
                    if (done > 100_000_000) throw IOException("archivo demasiado grande")
                    out.write(b, 0, n)
                    sum.update(b, 0, n)
                    if (total > 0) progress((done * 100 / total).toInt())
                }
            } }
            val hex = StringBuilder()
            for (x in sum.digest()) hex.append(String.format("%02x", x))
            if (!hex.toString().equals(f.sha256, true)) { to.delete(); throw IOException("la descarga llegó dañada") }
        } finally { http.disconnect() }
    }

    /** Una vez por día, sin avisar si falla. then se llama en el hilo principal. */
    fun daily(c: Context, then: (Found) -> Unit) {
        val p = c.getSharedPreferences("versiones", Context.MODE_PRIVATE)
        val now = System.currentTimeMillis()
        if (!Prefs(c).get(Prefs.UPDATES) || now - p.getLong("revisado", 0) < 86400000L) return
        val app = c.applicationContext
        Thread {
            try {
                val f = search(app)
                p.edit().putLong("revisado", now).apply()
                if (f != null) Handler(Looper.getMainLooper()).post { then(f) }
            } catch (ignored: Exception) {
            }
        }.start()
    }
}

/** Busca, descarga e instala. No está exportada: solo la abre Bandyt y el instalador de Android a través de ella. */
class UpdateActivity : Activity() {
    private lateinit var look: Look
    private lateinit var title: TextView
    private lateinit var detail: TextView
    private lateinit var bar: ProgressBar
    private lateinit var action: TextView
    private var next: (() -> Unit)? = null
    @Volatile private var closed = false

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        look = Look(this)
        paintBars(look)
        title = label("Buscando…", look, 22f, look.text, true, 3).apply { gravity = Gravity.CENTER }
        detail = label("Tenés la ${App.version(this)}", look, 15f, look.soft, lines = 6).apply { gravity = Gravity.CENTER }
        bar = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal).apply { max = 100; isIndeterminate = true; progressTintList = android.content.res.ColorStateList.valueOf(look.accent) }
        action = button("Actualizar", look, true) { next?.invoke() }.apply { visibility = android.view.View.INVISIBLE }
        val logo = android.widget.ImageView(this).apply { setImageResource(if (look.dark) R.drawable.marca_noche else R.drawable.marca_dia); adjustViewBounds = true }
        val body = column(logo.also { it.layoutParams = box(dp(120), WRAP) }, title.also { it.layoutParams = box(FILL, WRAP).gaps(t = dp(26)) }, detail.also { it.layoutParams = box(FILL, WRAP).gaps(t = dp(8), b = dp(24)) },
            bar.also { it.layoutParams = box(FILL, dp(6)) }, action.also { it.layoutParams = box(FILL, dp(50)).gaps(t = dp(24)) }, button("Volver", look) { finish() }.also { it.layoutParams = box(FILL, dp(50)).gaps(t = dp(10)) })
        body.gravity = Gravity.CENTER
        body.setPadding(dp(28), dp(28), dp(28), dp(28))
        body.setBackgroundColor(look.page)
        setContentView(body)
        search()
    }

    override fun onDestroy() { closed = true; super.onDestroy() }

    private fun show(t: String, d: String, busy: Boolean = false, button: String? = null, run: (() -> Unit)? = null) {
        title.text = t
        detail.text = d
        bar.visibility = if (busy) android.view.View.VISIBLE else android.view.View.INVISIBLE
        action.visibility = if (button != null) android.view.View.VISIBLE else android.view.View.INVISIBLE
        if (button != null) action.text = button
        next = run
    }

    private fun work(what: String, job: () -> Unit) = Thread {
        try { job() } catch (e: Exception) { runOnUiThread { if (!closed) show(what, "Revisá tu conexión. (${e.message})", button = "Reintentar") { search() } } }
    }.start()

    private fun search() {
        show("Buscando…", "Tenés la ${App.version(this)}", busy = true)
        bar.isIndeterminate = true
        work("No se pudo buscar") {
            val f = Updates.search(applicationContext)
            runOnUiThread { if (!closed) { if (f == null) show("Bandyt está al día", "Tenés la última versión, la ${App.version(this)}.") else show("Hay una versión nueva", "Tenés la ${App.version(this)} y podés pasar a la ${f.version}. Tus pestañas y marcadores se conservan.", button = "Actualizar") { get(f) } } }
        }
    }

    private fun get(f: Updates.Found) {
        show("Descargando la ${f.version}", "", busy = true)
        bar.isIndeterminate = false
        bar.progress = 0
        work("No se pudo descargar") {
            val apk = File(cacheDir, "actualizacion.apk")
            Updates.download(f, apk) { p -> runOnUiThread { if (!closed) bar.progress = p } }
            if (!closed) install(apk)
            apk.delete()
        }
    }

    private fun install(apk: File) {
        val installer = packageManager.packageInstaller
        val params = PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
        params.setAppPackageName(packageName)
        val id = installer.createSession(params)
        installer.openSession(id).use { s ->
            s.openWrite("bandyt", 0, apk.length()).use { out -> apk.inputStream().use { it.copyTo(out) }; s.fsync(out) }
            val back = Intent(this, UpdateActivity::class.java).setAction(RESULT).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP)
            // El sistema agrega el resultado al intent: tiene que poder modificarlo. Apunta solo a esta pantalla.
            val flags = PendingIntent.FLAG_UPDATE_CURRENT or if (Build.VERSION.SDK_INT >= 31) PendingIntent.FLAG_MUTABLE else 0
            s.commit(PendingIntent.getActivity(this, id, back, flags).intentSender)
        }
        runOnUiThread { if (!closed) { show("Confirmá la instalación", "Android te va a preguntar si querés actualizar. Si te pide permiso para instalar desde Bandyt, aceptalo.", busy = true); bar.isIndeterminate = true } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (intent.action != RESULT) return
        when (intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)) {
            PackageInstaller.STATUS_PENDING_USER_ACTION -> {
                @Suppress("DEPRECATION") val confirm = intent.getParcelableExtra<Intent>(Intent.EXTRA_INTENT)
                try { if (confirm != null) startActivity(confirm) } catch (e: Exception) { show("No se pudo abrir el instalador", e.message ?: "", button = "Reintentar") { search() } }
            }
            PackageInstaller.STATUS_SUCCESS -> show("Listo", "La versión nueva ya está instalada.")
            PackageInstaller.STATUS_FAILURE_ABORTED -> show("No se instaló", "Cancelaste la instalación.", button = "Reintentar") { search() }
            else -> show("No se pudo instalar", intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE) ?: "", button = "Reintentar") { search() }
        }
    }

    companion object { private const val RESULT = "app.bandyt.movil.RESULTADO" }
}
