// Der Saal hinter Startseite, Warten und Quittung: Parkett, Scheinwerfer und Logo über die ganze Fläche, darüber Tafeln aus Glas.
// In der Wertung selbst nur Grundfarbe und Kopfband: Dort zählen die Zahlen. Gegenstück: mobil/ios/Digi/Buehne.swift.
package de.tanzturnier.digi

import android.animation.ObjectAnimator
import android.animation.ValueAnimator
import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapShader
import android.graphics.BlurMaskFilter
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Matrix
import android.graphics.Outline
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.view.View
import android.view.ViewOutlineProvider
import android.view.ViewTreeObserver
import android.view.animation.AccelerateDecelerateInterpolator
import android.widget.FrameLayout
import androidx.core.graphics.ColorUtils
import kotlin.math.ceil
import kotlin.math.roundToInt

/** Kühl und schwenkend: sucht oder sendet. Warm: verbunden, angekommen. Aus: nichts gefunden, keine Verbindung. */
enum class Licht { AUS, KALT, WARM }
enum class Figur { KEINE, PAAR, HAKEN }

private class Saalfarben(private val d: Boolean, l: Licht) {
    private val warm = l == Licht.WARM
    private fun f(hell: String, hellWarm: String, nacht: String, nachtWarm: String) = Color.parseColor(if (d) if (warm) nachtWarm else nacht else if (warm) hellWarm else hell)
    val oben = f("#f7fafd", "#fffdf8", "#071030", "#0b1230")
    val unten = f("#c9dbe6", "#efe4cf", "#103058", "#1c2748")
    val brettA = f("#dfe9ef", "#ead6b0", "#12325c", "#3d3338")
    val brettB = f("#cfdde6", "#e2caa0", "#0e2950", "#30293a")
    val fuge = f("#210b1e54", "#296e460a", "#2ba0cdff", "#33ffd796")
    val licht = f("#f2ffffff", "#d9ffe296", "#6b96cdf0", "#6bffb846")
}

/** Immer da, hinter allem und bis unter die Leisten des Systems. */
class Buehne(kontext: Context) : FrameLayout(kontext) {
    private class Bild(val s: Stil, val licht: Licht, val figur: Figur, val quer: Boolean)
    private var bild: Bild? = null
    private var boden: Boden? = null
    private var strahl: Strahl? = null
    private var paar: Figurbild? = null
    private var schwenk: ObjectAnimator? = null
    private var weich: Bitmap? = null
    private var band: Stil? = null
    private var bandhoehe = 0
    private val stift = Paint()
    private val ruhig = !ValueAnimator.areAnimatorsEnabled()
    /** Oberkante der Tafel darunter: Sie verdeckt das Logo nie. */
    var grenze = Int.MAX_VALUE
        set(n) { if (field != n) { field = n; weich = null; paar?.invalidate() } }
    /** Statusleiste und Kerbe. */
    var rand = 0
        set(n) { if (field != n) { field = n; weich = null; paar?.invalidate() } }

    init { setWillNotDraw(false); importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS }

    /** Nur Grundfarbe, oben das Kopfband in [hoehe] Pixeln (0 = keins). */
    fun schlicht(s: Stil, hoehe: Int) {
        if (bild != null) { bild = null; leere() }
        setBackgroundColor(s.papier)
        band = s
        bandhoehe = hoehe
        invalidate()
    }

    fun zeige(s: Stil, licht: Licht, figur: Figur, quer: Boolean) {
        val alt = bild
        if (alt != null && alt.s.dunkel == s.dunkel && alt.s.dp == s.dp && alt.licht == licht && alt.figur == figur && alt.quer == quer) return
        val blende = alt != null && alt.s.dunkel == s.dunkel && alt.quer == quer // das Licht wechselt sanft
        val vorher = if (blende) (0 until childCount).map { getChildAt(it) } else emptyList<View>().also { leere() }
        schwenk?.cancel()
        bild = Bild(s, licht, figur, quer)
        band = null
        weich = null
        val farben = Saalfarben(s.dunkel, licht)
        boden = Boden(farben).also { neu(it, blende) }
        strahl = if (licht == Licht.AUS) null else Strahl(farben).also { neu(it, blende); if (licht == Licht.KALT) schwenke(it) }
        paar = if (figur == Figur.KEINE) null else Figurbild().also { neu(it, blende && alt.figur != figur) }
        if (blende) postDelayed({ vorher.forEach { removeView(it) } }, BLENDE_MS)
    }
    private fun neu(v: View, blende: Boolean) {
        addView(v, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        if (blende) { v.alpha = 0f; v.animate().alpha(1f).setDuration(BLENDE_MS).start() }
    }
    private fun leere() { schwenk?.cancel(); schwenk = null; removeAllViews(); boden = null; strahl = null; paar = null; weich = null }
    private fun schwenke(v: View) {
        if (ruhig) return
        schwenk = ObjectAnimator.ofFloat(v, ROTATION, -5f, 5f).apply {
            duration = 3200
            repeatMode = ValueAnimator.REVERSE
            repeatCount = ValueAnimator.INFINITE
            interpolator = AccelerateDecelerateInterpolator()
            currentPlayTime = 1600
            start()
        }
    }
    override fun onDetachedFromWindow() { schwenk?.cancel(); super.onDetachedFromWindow() }

    override fun onSizeChanged(b: Int, h: Int, vb: Int, vh: Int) { super.onSizeChanged(b, h, vb, vh); weich = null }
    override fun onDraw(c: Canvas) {
        val s = band ?: return
        if (bandhoehe <= 0) return
        stift.shader = LinearGradient(0f, 0f, width.toFloat(), 0f, s.kopf, s.kopfEnde, Shader.TileMode.CLAMP)
        c.drawRect(0f, 0f, width.toFloat(), bandhoehe.toFloat(), stift)
    }

    // --- Maße: Wo das Paar steht, liegt auch der Lichtfleck -----------------------------------------
    private val quer get() = bild?.quer == true
    private val dp get() = resources.displayMetrics.density
    private val mitteX get() = width * if (quer) 0.27f else 0.5f
    private val fuesse get() = height * if (quer) 0.74f else 0.56f
    private val horizont get() = fuesse - height * if (quer) 0.11f else 0.07f

    private inner class Boden(private val f: Saalfarben) : View(context) {
        override fun onDraw(c: Canvas) {
            val b = width.toFloat()
            val h = height.toFloat()
            val y0 = horizont
            val p = Paint(Paint.ANTI_ALIAS_FLAG)
            p.shader = LinearGradient(0f, 0f, 0f, y0, f.oben, f.unten, Shader.TileMode.CLAMP)
            c.drawRect(0f, 0f, b, h, p)
            p.shader = null
            // Dielen laufen auf den Fluchtpunkt zu; Reihe n liegt zwischen den Tiefen n und n + 1.
            val diele = 150 * dp
            val tief = h - y0
            fun x(i: Int, z: Float) = mitteX + (i - 0.5f) * diele / z
            for (n in 9 downTo 1) {
                val nah = n * 0.95f
                val fern = nah + 0.95f
                val weit = ceil(b * fern / diele).toInt() + 1
                for (i in -weit..weit) {
                    p.color = if ((i + n) % 2 == 0) f.brettA else f.brettB
                    c.drawPath(Path().apply {
                        moveTo(x(i, fern), y0 + tief / fern); lineTo(x(i + 1, fern), y0 + tief / fern)
                        lineTo(x(i + 1, nah), y0 + tief / nah); lineTo(x(i, nah), y0 + tief / nah); close()
                    }, p)
                }
            }
            p.color = f.fuge
            p.strokeWidth = 1.5f * dp
            val weit = ceil(b * 9 / diele).toInt()
            for (i in -weit..weit) c.drawLine(x(i, 9f), y0 + tief / 9, x(i, 0.95f), y0 + tief / 0.95f, p)
            p.shader = LinearGradient(0f, y0 + tief / 9, 0f, y0 + tief * 0.45f, f.unten, ColorUtils.setAlphaComponent(f.unten, 0), Shader.TileMode.CLAMP)
            c.drawRect(0f, y0, b, h, p)
        }
    }

    /** Kegel und Fleck, klein und weichgezeichnet gemalt, dann groß gezogen: So kostet das Schwenken nichts. */
    private inner class Strahl(private val f: Saalfarben) : View(context) {
        private var fertig: Bitmap? = null
        override fun onSizeChanged(b: Int, h: Int, vb: Int, vh: Int) {
            fertig = null
            pivotX = mitteX
            pivotY = -60 * dp
        }
        override fun onDraw(c: Canvas) {
            val ueber = width * 0.4f // beim Schwenken darf kein Rand zu sehen sein
            val bild = fertig ?: male(ueber).also { fertig = it }
            c.drawBitmap(bild, null, RectF(-ueber, -ueber, width + ueber, height.toFloat()), Paint(Paint.FILTER_BITMAP_FLAG))
        }
        override fun hasOverlappingRendering() = false
        private fun male(ueber: Float): Bitmap {
            val m = 1f / KLEIN
            val bild = Bitmap.createBitmap(maxOf(1, ((width + 2 * ueber) * m).roundToInt()), maxOf(1, ((height + ueber) * m).roundToInt()), Bitmap.Config.ARGB_8888)
            val c = Canvas(bild)
            c.scale(m, m)
            c.translate(ueber, ueber)
            val gross = if (quer) height / (820 * dp) * 1.3f else maxOf(1f, width / (560 * dp))
            val halb = 250 * dp * gross
            val oben = -60 * dp
            val unten = fuesse + 6 * dp
            val p = Paint(Paint.ANTI_ALIAS_FLAG)
            val a = Color.alpha(f.licht)
            p.shader = LinearGradient(0f, oben, 0f, unten, ColorUtils.setAlphaComponent(f.licht, a * 8 / 10), ColorUtils.setAlphaComponent(f.licht, a * 2 / 10), Shader.TileMode.CLAMP)
            p.maskFilter = BlurMaskFilter(20 * dp, BlurMaskFilter.Blur.NORMAL)
            c.drawPath(Path().apply { moveTo(mitteX - halb * 0.17f, oben); lineTo(mitteX + halb * 0.17f, oben); lineTo(mitteX + halb * 0.92f, unten); lineTo(mitteX - halb * 0.92f, unten); close() }, p)
            p.maskFilter = null
            c.translate(mitteX, fuesse)
            c.scale(1f, 0.3f)
            p.shader = RadialGradient(0f, 0f, halb * 0.9f, f.licht, ColorUtils.setAlphaComponent(f.licht, 0), Shader.TileMode.CLAMP)
            c.drawCircle(0f, 0f, halb * 0.9f, p)
            return bild
        }
    }

    /** Das Paar mit Spiegelung im Parkett oder der goldene Haken. */
    private inner class Figurbild : View(context) {
        override fun onDraw(c: Canvas) {
            val b = bild ?: return
            val haken = b.figur == Figur.HAKEN
            val d = context.getDrawable(if (haken) if (b.s.dunkel) R.drawable.haken_dunkel else R.drawable.haken else if (b.s.dunkel) R.drawable.logo_dunkel else R.drawable.logo) ?: return
            val seiten = d.intrinsicWidth.toFloat() / d.intrinsicHeight
            val oben = rand + (if (haken && !quer) 80 else 16) * dp // neben dem Haken steht der Knopf „Aa“
            val unten = if (quer) minOf(fuesse, height - 16 * dp) else minOf(fuesse, grenze - 16 * dp)
            val platz = unten - oben
            var h = minOf(platz, height * if (quer) 0.6f else 0.45f, width * (if (quer) 0.44f else 0.86f) / seiten)
            if (haken) h = minOf(h, 180 * dp, platz * 0.6f)
            if (h < 48 * dp) return
            val fuss = (if (haken) unten - (platz - h) / 2 else unten).roundToInt().toFloat()
            val tief = (h * 0.4f).roundToInt()
            val x = mitteX - h * seiten / 2
            if (!haken) {
                // Gespiegelt und nach unten auslaufend.
                val ebene = c.saveLayerAlpha(0f, fuss, width.toFloat(), fuss + tief, 52)
                c.save()
                c.scale(1f, -1f, 0f, fuss)
                d.setBounds(x.roundToInt(), (fuss - h).roundToInt(), (x + h * seiten).roundToInt(), fuss.roundToInt())
                d.draw(c)
                c.restore()
                c.drawRect(0f, fuss, width.toFloat(), fuss + tief, Paint().apply {
                    shader = LinearGradient(0f, fuss, 0f, fuss + tief - 2, Color.BLACK, Color.TRANSPARENT, Shader.TileMode.CLAMP)
                    xfermode = PorterDuffXfermode(PorterDuff.Mode.DST_IN)
                })
                c.restoreToCount(ebene)
            }
            d.setBounds(x.roundToInt(), (fuss - h).roundToInt(), (x + h * seiten).roundToInt(), fuss.roundToInt())
            d.draw(c)
        }
    }

    /** Der Saal klein und unscharf: Grund der Glastafeln. */
    fun unscharf(): Bitmap? = weich ?: run {
        if (width == 0 || height == 0 || boden?.width != width) return null
        val b = maxOf(1, width / KLEIN)
        val h = maxOf(1, height / KLEIN)
        val neu = Bitmap.createBitmap(b, h, Bitmap.Config.ARGB_8888)
        val c = Canvas(neu)
        c.scale(b.toFloat() / width, h.toFloat() / height)
        for (v in listOfNotNull(boden, strahl, paar)) v.draw(c)
        val r = maxOf(1, (10 * dp / KLEIN).roundToInt())
        val p = IntArray(b * h)
        neu.getPixels(p, 0, b, 0, 0, b, h)
        repeat(2) { mittle(p, b, h, 1, b, r); mittle(p, h, b, b, 1, r) }
        neu.setPixels(p, 0, b, 0, 0, b, h)
        neu.also { weich = it }
    }
    /** Gleitendes Mittel über [r] Nachbarn längs einer Achse. */
    private fun mittle(p: IntArray, lang: Int, reihen: Int, schritt: Int, sprung: Int, r: Int) {
        val aus = IntArray(lang)
        for (y in 0 until reihen) {
            val a = y * sprung
            for (x in 0 until lang) {
                var rot = 0; var gruen = 0; var blau = 0; var n = 0
                for (k in maxOf(0, x - r)..minOf(lang - 1, x + r)) { val v = p[a + k * schritt]; rot += Color.red(v); gruen += Color.green(v); blau += Color.blue(v); n++ }
                aus[x] = Color.rgb(rot / n, gruen / n, blau / n)
            }
            for (x in 0 until lang) p[a + x * schritt] = aus[x]
        }
    }

    private companion object {
        const val KLEIN = 8
        const val BLENDE_MS = 600L
    }
}

/** Tafel aus Milchglas über der [buehne]. */
@SuppressLint("ViewConstructor")
class Glas(kontext: Context, private val s: Stil, private val buehne: Buehne) : FrameLayout(kontext) {
    private val rund = 28 * s.dp
    private val stift = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val hier = IntArray(2)
    private val dort = IntArray(2)
    private val gerollt = ViewTreeObserver.OnScrollChangedListener { invalidate() }

    init {
        setWillNotDraw(false)
        outlineProvider = object : ViewOutlineProvider() { override fun getOutline(v: View, o: Outline) = o.setRoundRect(0, 0, v.width, v.height, rund) }
        clipToOutline = true
        elevation = 12 * s.dp
    }
    override fun onAttachedToWindow() { super.onAttachedToWindow(); viewTreeObserver.addOnScrollChangedListener(gerollt) }
    override fun onDetachedFromWindow() { viewTreeObserver.removeOnScrollChangedListener(gerollt); super.onDetachedFromWindow() }

    override fun onDraw(c: Canvas) {
        getLocationInWindow(hier)
        buehne.getLocationInWindow(dort)
        val x = (dort[0] - hier[0]).toFloat()
        val y = (dort[1] - hier[1]).toFloat()
        val b = width.toFloat()
        val h = height.toFloat()
        stift.style = Paint.Style.FILL
        stift.color = s.papier // deckt den eigenen Schatten ab
        c.drawRoundRect(0f, 0f, b, h, rund, rund, stift)
        buehne.unscharf()?.let {
            stift.shader = BitmapShader(it, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP).apply {
                setLocalMatrix(Matrix().apply { setScale(buehne.width.toFloat() / it.width, buehne.height.toFloat() / it.height); postTranslate(x, y) })
            }
            c.drawRoundRect(0f, 0f, b, h, rund, rund, stift)
            stift.shader = null
        }
        stift.color = s.glas
        c.drawRoundRect(0f, 0f, b, h, rund, rund, stift)
        stift.style = Paint.Style.STROKE
        stift.strokeWidth = s.dp
        stift.color = s.glasrand
        val halb = s.dp / 2
        c.drawRoundRect(halb, halb, b - halb, h - halb, rund - halb, rund - halb, stift)
    }
}
