package app.bandyt.movil

import android.app.Activity
import android.content.Context
import android.content.res.ColorStateList
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.Drawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast

/** Colores de Bandyt y piezas de interfaz. */
class Look(c: Context, val private: Boolean = false) {
    val dark = private || (c.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES
    private fun pick(night: String, day: String) = Color.parseColor(if (dark) night else day)
    val frame = if (private) Color.parseColor("#140F26") else pick("#0B0D16", "#DDE3EF")
    val page = if (private) Color.parseColor("#1A1430") else pick("#11131D", "#FBFCFE")
    val field = if (private) Color.parseColor("#0E0A1C") else pick("#1A1D2A", "#FFFFFF")
    val raised = if (private) Color.parseColor("#2B2349") else pick("#222638", "#FFFFFF")
    val line = pick("#24FFFFFF", "#220B1A3A")
    val text = pick("#F1F3FA", "#10131F")
    val soft = pick("#A9AEC4", "#4D5570")
    val accent = Color.parseColor("#1F7AFF")
    val accentInk = pick("#6BA9FF", "#0B55C4")
    val warn = pick("#FFC857", "#8A5A00")
    val tile = if (private) Color.parseColor("#231B40") else pick("#1B1F2D", "#EEF2FA")
    val chosen = if (private) Color.parseColor("#3A2F66") else pick("#1D3157", "#D6E5FF")
    val glow = if (private) Color.parseColor("#4B3A8F") else pick("#123A86", "#BBD4FF")
    val touch = pick("#33FFFFFF", "#220B1A3A")
}

fun Context.dp(v: Number) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v.toFloat(), resources.displayMetrics).toInt()

fun rounded(color: Int, radius: Int, stroke: Int = 0, strokeWidth: Int = 0) = GradientDrawable().apply {
    setColor(color)
    cornerRadius = radius.toFloat()
    if (strokeWidth > 0) setStroke(strokeWidth, stroke)
}

fun pressable(look: Look, base: Drawable?, radius: Int): Drawable =
    RippleDrawable(ColorStateList.valueOf(look.touch), base, rounded(Color.WHITE, radius))

fun Context.label(text: CharSequence, look: Look, size: Float = 15f, color: Int = look.text, bold: Boolean = false, lines: Int = 1) = TextView(this).apply {
    this.text = text
    setTextColor(color)
    textSize = size
    if (bold) typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
    if (lines > 0) maxLines = lines
    ellipsize = TextUtils.TruncateAt.END
}

fun Context.icon(res: Int, look: Look, hint: String, color: Int = look.text, action: (() -> Unit)? = null) = ImageView(this).apply {
    setImageResource(res)
    imageTintList = ColorStateList.valueOf(color)
    scaleType = ImageView.ScaleType.CENTER
    contentDescription = hint
    minimumWidth = dp(46)
    minimumHeight = dp(46)
    if (action != null) {
        background = RippleDrawable(ColorStateList.valueOf(look.touch), null, null)
        setOnClickListener { action() }
        setOnLongClickListener { Toast.makeText(context, hint, Toast.LENGTH_SHORT).show(); true }
    }
}

fun Context.button(text: String, look: Look, primary: Boolean = false, action: () -> Unit) = TextView(this).apply {
    this.text = text
    gravity = Gravity.CENTER
    textSize = 15f
    typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
    setTextColor(if (primary) Color.WHITE else look.text)
    setPadding(dp(18), 0, dp(18), 0)
    minHeight = dp(46)
    background = pressable(look, if (primary) rounded(look.accent, dp(12)) else rounded(look.raised, dp(12), look.line, dp(1)), dp(12))
    setOnClickListener { action() }
}

fun Context.column(vararg views: View) = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; views.forEach { addView(it) } }
fun Context.row(vararg views: View) = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL; views.forEach { addView(it) } }

const val FILL = ViewGroup.LayoutParams.MATCH_PARENT
const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT
fun box(w: Int, h: Int, weight: Float = 0f) = LinearLayout.LayoutParams(w, h, weight)
fun LinearLayout.LayoutParams.gaps(l: Int = 0, t: Int = 0, r: Int = 0, b: Int = 0) = apply { setMargins(l, t, r, b) }

fun Context.toast(text: String) = Toast.makeText(this, text, Toast.LENGTH_LONG).show()

/** Colores de las barras del sistema, con iconos que se lean encima. */
@Suppress("DEPRECATION")
fun Activity.paintBars(look: Look) {
    window.statusBarColor = look.frame
    window.navigationBarColor = look.frame
    var flags = window.decorView.systemUiVisibility and (View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR or View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR).inv()
    if (!look.dark) flags = flags or View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR or View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR
    window.decorView.systemUiVisibility = flags
}
