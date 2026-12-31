package app.bandyt.movil

import android.app.Application
import android.os.Build
import android.webkit.WebView
import java.io.File
import java.io.PrintWriter
import java.io.StringWriter

class App : Application() {
    override fun onCreate() {
        super.onCreate()
        val private = Build.VERSION.SDK_INT >= 28 && getProcessName().endsWith(":privada")
        // El motor de la ventana privada guarda lo suyo aparte, y se borra al abrir y al cerrar.
        if (private && Build.VERSION.SDK_INT >= 28) {
            wipePrivate(this)
            WebView.setDataDirectorySuffix(PRIVATE)
        }
        val previous = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, error ->
            // Queda solo en el teléfono: al volver a abrir se ofrece copiarlo.
            if (!private) try {
                val text = StringWriter()
                error.printStackTrace(PrintWriter(text))
                crashFile(this).writeText("Bandyt ${version(this)}, Android ${Build.VERSION.RELEASE}, ${Build.MANUFACTURER} ${Build.MODEL}\n\n$text".take(12000))
            } catch (ignored: Exception) {
            }
            previous?.uncaughtException(thread, error)
        }
    }

    companion object {
        const val PRIVATE = "privada"
        fun crashFile(c: android.content.Context) = File(c.filesDir, "falla.txt")
        fun version(c: android.content.Context): String = c.packageManager.getPackageInfo(c.packageName, 0).versionName ?: ""
        fun wipePrivate(c: android.content.Context) {
            File(c.applicationInfo.dataDir, "app_webview_$PRIVATE").deleteRecursively()
            File(c.cacheDir, "WebView_$PRIVATE").deleteRecursively()
        }
    }
}
