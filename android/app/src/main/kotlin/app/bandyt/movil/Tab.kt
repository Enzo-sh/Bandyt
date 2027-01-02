package app.bandyt.movil

import android.graphics.Bitmap
import android.os.Bundle
import android.webkit.WebView

/** Una pestaña. Sin WebView está dormida: guarda dirección, título y su historial de navegación. */
class Tab(var url: String = "", var title: String = "") {
    var web: WebView? = null
    var state: Bundle? = null
    var icon: Bitmap? = null
    var preview: Bitmap? = null
    var lastUsed = 0L
    var progress = 100
    var desktop = false
    /** La pidió otra aplicación: al volver atrás se cierra y se vuelve a ella. */
    var outside = false
    var problem: Problem? = null
    /** Dominio que se está probando por https en lugar de http. */
    var upgrading = ""
    /** Dirección de la página visible. La leen los hilos del motor. */
    @Volatile var pageHost = ""
    /** Pedidos bloqueados en la página visible. */
    val blocked = java.util.concurrent.atomic.AtomicInteger()
    /** La página parece un artículo, y si está abierta en modo lectura. */
    var article = false
    var reading = false
    val isStart get() = url.isEmpty()
}

class Problem(val title: String, val text: String, val url: String, val action: String? = null, val run: (() -> Unit)? = null)
