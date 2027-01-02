package app.bandyt.movil

import android.app.Service
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Binder
import android.os.Parcel
import android.provider.OpenableColumns
import android.webkit.MimeTypeMap
import android.webkit.WebResourceResponse
import java.util.concurrent.ConcurrentHashMap

/**
 * Archivos que otra aplicación pide abrir. La página no recibe acceso al almacenamiento: cada archivo
 * tiene una dirección inventada, en un dominio propio, y Bandyt contesta con ese archivo y nada más.
 */
object Opened {
    private val files = ConcurrentHashMap<String, Pair<Uri, String>>()
    private val types = setOf("text/html", "application/xhtml+xml", "image/svg+xml", "image/png", "image/jpeg", "image/gif", "image/webp", "image/avif", "image/bmp")

    fun address(c: Context, file: Uri, declared: String?): String? {
        val name = try { c.contentResolver.query(file, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null } } catch (e: Exception) { null } ?: file.lastPathSegment ?: "archivo"
        val byName = MimeTypeMap.getSingleton().getMimeTypeFromExtension(name.substringAfterLast('.', "").lowercase())
        val type = listOf(declared, try { c.contentResolver.getType(file) } catch (e: Exception) { null }, byName).firstOrNull { it in types } ?: return null
        val id = "a" + java.math.BigInteger(80, java.security.SecureRandom()).toString(36)
        files[id] = file to type
        return Address.localFile(id, name)
    }

    fun answer(c: Context, url: String): WebResourceResponse? {
        if (!Address.isLocalFile(url)) return null
        val (file, type) = files[Address.host(url).substringBefore('.')] ?: return missing()
        return try { WebResourceResponse(type, null, 200, "OK", mapOf("X-Content-Type-Options" to "nosniff"), c.contentResolver.openInputStream(file) ?: return missing()) } catch (e: Exception) { missing() }
    }

    private fun missing() = WebResourceResponse("text/html", "utf-8", 404, "No", emptyMap(), "<meta name=viewport content=width=device-width><title>Archivo</title><p style='font:16px sans-serif;margin:24px'>Ese archivo ya no está disponible. Abrilo de nuevo desde la aplicación donde lo tenés.".byteInputStream())
}

/**
 * Muchas aplicaciones solo consideran navegador al que ofrece pestañas personalizadas, y si no lo hace abren
 * el enlace con otro. Este servicio les responde lo mínimo del protocolo de Android; el enlace se abre en Bandyt.
 */
class TabsService : Service() {
    private val binder = object : Binder() {
        override fun onTransact(code: Int, data: Parcel, reply: Parcel?, flags: Int): Boolean {
            if (code == INTERFACE_TRANSACTION) { reply?.writeString(NAME); return true }
            if (code < FIRST_CALL_TRANSACTION || code > LAST_CALL_TRANSACTION) return super.onTransact(code, data, reply, flags)
            data.enforceInterface(NAME)
            reply?.writeNoException()
            reply?.writeInt(if (code - 1 in accepted) 1 else 0) // sirve como «no» y como «nada» en los demás pedidos
            return true
        }
    }
    override fun onBind(intent: Intent?) = binder

    companion object {
        private const val NAME = "android.support.customtabs.ICustomTabsService"
        private val accepted = setOf(1, 2, 9) // warmup, newSession y newSessionWithExtras
    }
}
