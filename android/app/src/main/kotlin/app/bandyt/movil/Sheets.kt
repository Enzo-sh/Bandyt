package app.bandyt.movil

import android.app.Activity
import android.app.AlertDialog
import android.app.Dialog
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.InsetDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView

class Item(val icon: Int, val text: String, val detail: String = "", val on: Boolean = false, val run: () -> Unit)

/** Panel que sube desde abajo. quick: acciones en fila, solo con icono y nombre corto. */
fun Activity.sheet(look: Look, title: String?, items: List<Item>, quick: List<Item> = emptyList()) {
    if (isFinishing || isDestroyed) return
    val dialog = Dialog(this)
    dialog.requestWindowFeature(Window.FEATURE_NO_TITLE)
    val list = column().apply { setPadding(0, dp(10), 0, dp(18)) }
    list.addView(View(this).apply { background = rounded(look.line, dp(2)) }, box(dp(38), dp(4)).apply { gravity = Gravity.CENTER_HORIZONTAL; bottomMargin = dp(10) })
    if (title != null) list.addView(label(title, look, 17f, look.text, true, 2), box(FILL, WRAP).gaps(dp(24), dp(4), dp(24), dp(10)))
    if (quick.isNotEmpty()) {
        val bar = row().apply { setPadding(dp(12), 0, dp(12), dp(8)) }
        quick.forEach { q ->
            bar.addView(column(tinted(q.icon, if (q.on) look.accentInk else look.text).also { it.layoutParams = box(dp(23), dp(23)) },
                label(q.text, look, 12f, look.soft).also { it.layoutParams = box(WRAP, WRAP).gaps(t = dp(6)) }).apply {
                gravity = Gravity.CENTER
                background = pressable(look, rounded(look.tile, dp(16)), dp(16))
                contentDescription = q.text
                setOnClickListener { dialog.dismiss(); q.run() }
            }, box(0, dp(68), 1f).gaps(dp(4), 0, dp(4), 0))
        }
        list.addView(bar, box(FILL, WRAP))
    }
    items.forEach { i ->
        val texts = column(label(i.text, look, 16f)).also { it.layoutParams = box(0, WRAP, 1f) }
        if (i.detail.isNotEmpty()) texts.addView(label(i.detail, look, 13f, look.soft, lines = 2), box(FILL, WRAP).gaps(t = dp(1)))
        val r = row().apply { setPadding(dp(24), 0, dp(20), 0); minimumHeight = dp(54); background = pressable(look, null, 0); setOnClickListener { dialog.dismiss(); i.run() } }
        if (i.icon != 0) r.addView(tinted(i.icon, look.soft), box(dp(22), dp(22)).gaps(r = dp(20)))
        r.addView(texts)
        if (i.on) r.addView(tinted(R.drawable.ic_check, look.accentInk), box(dp(22), dp(22)).gaps(l = dp(12)))
        list.addView(r, box(FILL, WRAP))
    }
    val corner = dp(26).toFloat()
    val scroll = ScrollView(this).apply {
        background = GradientDrawable().apply { setColor(look.raised); cornerRadii = floatArrayOf(corner, corner, corner, corner, 0f, 0f, 0f, 0f) }
        clipToOutline = true
        addView(list, ViewGroup.LayoutParams(FILL, WRAP))
    }
    dialog.setContentView(scroll)
    dialog.setCanceledOnTouchOutside(true)
    dialog.window?.apply {
        setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        setGravity(Gravity.BOTTOM)
        setLayout(FILL, WRAP)
        setWindowAnimations(android.R.style.Animation_InputMethod)
        addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS)
        navigationBarColor = look.raised
    }
    dialog.show()
}

fun Activity.choose(look: Look, title: String?, options: List<Pair<String, () -> Unit>>, selected: String? = null) =
    sheet(look, title, options.map { Item(0, it.first, on = it.first == selected, run = it.second) })

fun Activity.ask(title: String, message: String, yes: String, no: String = "Cancelar", onNo: () -> Unit = {}, look: Look = Look(this), onYes: () -> Unit) {
    if (isFinishing || isDestroyed) return onNo()
    AlertDialog.Builder(this).setTitle(title).setMessage(message)
        .setPositiveButton(yes) { _, _ -> onYes() }
        .setNegativeButton(no) { _, _ -> onNo() }
        .setOnCancelListener { onNo() }.show().soften(look)
}

fun AlertDialog.soften(look: Look) = apply { window?.setBackgroundDrawable(InsetDrawable(rounded(look.raised, context.dp(24)), context.dp(20))) }

fun Context.tinted(res: Int, color: Int) = ImageView(this).apply { setImageResource(res); imageTintList = ColorStateList.valueOf(color) }

/** Cuadro con la inicial del sitio, siempre del mismo color. */
fun Context.badge(url: String, look: Look, size: Int, radius: Int): View {
    val name = Address.pretty(url)
    val hue = ((name.hashCode() and 0x7fffffff) % 360).toFloat()
    return label(name.take(1).uppercase(), look, size / 2.7f, Color.WHITE, true).apply {
        gravity = Gravity.CENTER
        includeFontPadding = false
        background = GradientDrawable(GradientDrawable.Orientation.TL_BR, intArrayOf(Color.HSVToColor(floatArrayOf(hue, 0.52f, 0.72f)), Color.HSVToColor(floatArrayOf((hue + 24) % 360, 0.62f, 0.52f)))).apply { cornerRadius = dp(radius).toFloat() }
        layoutParams = LinearLayout.LayoutParams(dp(size), dp(size))
    }
}

/** Botón de la barra de abajo: icono dentro de una cápsula y su nombre. */
class NavButton(c: Context, private val look: Look, icon: Int, name: String, number: Boolean = false, action: () -> Unit) : LinearLayout(c) {
    private val face = FrameLayout(c)
    private val image = c.tinted(icon, look.soft)
    private val text = c.label(name, look, 11.5f, look.soft)
    val count = c.label("1", look, 11.5f, look.soft, true).apply { gravity = Gravity.CENTER; includeFontPadding = false }

    init {
        orientation = VERTICAL
        gravity = Gravity.CENTER
        if (number) face.addView(count, FrameLayout.LayoutParams(c.dp(22), c.dp(22), Gravity.CENTER))
        else face.addView(image, FrameLayout.LayoutParams(c.dp(23), c.dp(23), Gravity.CENTER))
        addView(face, LayoutParams(c.dp(56), c.dp(30)))
        addView(text, LayoutParams(WRAP, WRAP).apply { topMargin = c.dp(3) })
        contentDescription = name
        setOnClickListener { action() }
        active(false)
    }

    fun active(on: Boolean) {
        val color = if (on) look.accentInk else look.soft
        face.background = pressable(look, if (on) rounded(look.chosen, context.dp(15)) else null, context.dp(15))
        image.imageTintList = ColorStateList.valueOf(color)
        text.setTextColor(color)
        count.setTextColor(color)
        count.background = rounded(Color.TRANSPARENT, context.dp(6), color, context.dp(1.7f))
    }
}
