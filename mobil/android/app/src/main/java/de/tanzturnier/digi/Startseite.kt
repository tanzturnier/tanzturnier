// Aufbau der Startseite: Glastafeln über der Bühne. Was darauf steht, bestimmt MainActivity.
// Gegenstück: mobil/ios/Digi/Startseite.swift.
package de.tanzturnier.digi

import android.animation.ValueAnimator
import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.os.SystemClock
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import kotlin.math.roundToInt
import kotlin.math.sin

private const val MATCH = ViewGroup.LayoutParams.MATCH_PARENT
private const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT

/** Zeichnet sich fortlaufend neu, solange zu sehen. Ohne Animationen (Bedienungshilfen) blendet sie nur auf und ab. */
abstract class Lebenszeichen(kontext: Context) : View(kontext) {
    protected val stift = Paint(Paint.ANTI_ALIAS_FLAG)
    protected val ruhig = !ValueAnimator.areAnimatorsEnabled()
    /** 0 bis 1, beginnt nach [dauer] Millisekunden von vorn. */
    protected fun phase(dauer: Long) = (SystemClock.uptimeMillis() % dauer).toFloat() / dauer
    protected fun welle(dauer: Long) = (1 + sin(phase(dauer) * 2 * Math.PI).toFloat()) / 2
    protected fun weiter() { if (isShown) postInvalidateDelayed(16) }
}

/** Laufender Streifen: Die App sucht oder sendet noch. Kein Fortschritt, die Dauer kennt sie nicht. */
@SuppressLint("ViewConstructor")
class Laufstreifen(kontext: Context, private val s: Stil) : Lebenszeichen(kontext) {
    override fun onMeasure(b: Int, h: Int) = setMeasuredDimension(MeasureSpec.getSize(b), (4 * s.dp).roundToInt())
    override fun onDraw(c: Canvas) {
        val r = height / 2f
        stift.color = s.aktion and 0x00ffffff or 0x38000000
        c.drawRoundRect(0f, 0f, width.toFloat(), height.toFloat(), r, r, stift)
        stift.color = s.aktion
        if (ruhig) {
            stift.alpha = (70 + 185 * welle(2400)).roundToInt()
            c.drawRoundRect(0f, 0f, width.toFloat(), height.toFloat(), r, r, stift)
        } else {
            val lang = width * 0.34f
            val x = phase(1600) * (width + lang) - lang
            c.drawRoundRect(maxOf(0f, x), 0f, minOf(width.toFloat(), x + lang), height.toFloat(), r, r, stift)
        }
        weiter()
    }
}

/** Ruhig pulsierender Punkt: verbunden und bereit. */
@SuppressLint("ViewConstructor")
class Pulspunkt(kontext: Context, private val s: Stil) : Lebenszeichen(kontext) {
    override fun onMeasure(b: Int, h: Int) = (18 * s.dp).roundToInt().let { setMeasuredDimension(it, it) }
    override fun onDraw(c: Canvas) {
        val m = width / 2f
        val w = welle(2400)
        stift.color = s.aktion
        stift.alpha = (90 * (1 - w)).roundToInt() + 20
        c.drawCircle(m, m, (if (ruhig) 8f else 5 + 4 * w) * s.dp, stift)
        stift.alpha = 255
        c.drawCircle(m, m, 5 * s.dp, stift)
        weiter()
    }
}

/**
 * [gross]: Das Paar steht frei im Saal, darunter eine Tafel. Sonst Kopfzeile, Tafel und Liste; quer steht das Paar immer links.
 * Das Paar behält seinen Platz, gleich was in der Tafel steht.
 */
@SuppressLint("ViewConstructor")
class Startseite(kontext: Context, private val s: Stil, private val gross: Boolean, private val buehne: Buehne, licht: Licht, kopfzeile: String, mitDaten: Boolean = true) : LinearLayout(kontext) {
    private val lage = resources.configuration
    private val quer = lage.screenWidthDp > lage.screenHeightDp && lage.screenWidthDp >= 560
    private val eng = lage.screenWidthDp < 360
    private val inhalt = senkrecht()
    private val liste = senkrecht()
    private val daten = Angabenraster(context, s, eng)
    private val tafel = glas(inhalt)

    init {
        isClickable = true
        buehne.zeige(s, licht, if (gross || quer) Figur.PAAR else Figur.KEINE, quer)
        val rand = (if (eng) 8 else 16) * s.dp
        val rechts = object : LinearLayout(context) {
            override fun onMeasure(b: Int, h: Int) { // höchstens 480 dp breit und mittig
                val r = maxOf(rand.roundToInt(), (MeasureSpec.getSize(b) - (480 * s.dp).roundToInt()) / 2)
                if (paddingLeft != r) setPadding(r, paddingTop, r, paddingBottom)
                super.onMeasure(b, h)
            }
        }.apply { orientation = LinearLayout.VERTICAL; clipToPadding = false; clipChildren = false; setPadding(rand.roundToInt(), s.r(1.0), rand.roundToInt(), s.r(2.0)) }
        fun frei() = rechts.addView(View(context), LayoutParams(MATCH, 0, 1f))

        if (gross) {
            frei()
            rechts.addView(tafel, LayoutParams(MATCH, WRAP))
            if (quer) frei()
            inhalt.addView(daten, LayoutParams(MATCH, WRAP).apply { topMargin = s.r(3.0) })
        } else {
            rechts.addView(kopf(kopfzeile), LayoutParams(MATCH, WRAP).apply { bottomMargin = s.r(2.0) })
            rechts.addView(tafel, LayoutParams(MATCH, WRAP))
            rechts.addView(liste, LayoutParams(MATCH, WRAP).apply { setMargins(polster(), s.r(2.0), polster(), s.r(3.0)) })
            frei()
            if (mitDaten) rechts.addView(glas(daten), LayoutParams(MATCH, WRAP))
        }
        if (quer) addView(View(context), LayoutParams(0, MATCH, 0.5f))
        addView(ScrollView(context).apply { isFillViewport = true; clipToPadding = false; addView(rechts) }, LayoutParams(0, MATCH, if (quer) 0.5f else 1f))
    }

    override fun onLayout(neu: Boolean, l: Int, o: Int, r: Int, u: Int) {
        super.onLayout(neu, l, o, r, u)
        if (!gross || quer) { buehne.grenze = Int.MAX_VALUE; return }
        val hier = IntArray(2).also { tafel.getLocationInWindow(it) }
        val dort = IntArray(2).also { buehne.getLocationInWindow(it) }
        buehne.grenze = hier[1] - dort[1]
    }

    private fun kopf(rechts: String) = LinearLayout(context).apply {
        gravity = Gravity.CENTER_VERTICAL
        setPadding(s.r(1.0), 0, s.r(1.0), 0)
        if (!quer) addView(ImageView(context).apply {
            setImageResource(if (s.dunkel) R.drawable.logo_dunkel else R.drawable.logo)
            importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        }, LayoutParams((41 * s.dp).roundToInt(), (48 * s.dp).roundToInt()).apply { rightMargin = s.r(1.5) })
        addView(text(context.getString(R.string.app_name), GRAD_TEXT, s.tinte, true), LayoutParams(WRAP, WRAP))
        addView(text(rechts, GRAD_KLEIN, s.leise).apply { gravity = Gravity.END }, LayoutParams(0, WRAP, 1f).apply { leftMargin = s.r(1.5) })
    }

    private fun polster() = s.r(if (eng) 2.0 else 3.0)
    private fun glas(v: View) = Glas(context, s, buehne).apply { polster().let { setPadding(it, it, it, it) }; addView(v, FrameLayout.LayoutParams(MATCH, WRAP)) }

    fun dazu(v: View, abstand: Double = 0.0) = inhalt.addView(v, inhalt.childCount - if (gross) 1 else 0, LayoutParams(MATCH, WRAP).apply { topMargin = s.r(abstand) })

    fun turnier(name: String, ort: String) {
        liste.addView(text(name, GRAD_TEXT, s.tinte, true), LayoutParams(MATCH, WRAP).apply { topMargin = s.r(1.0) })
        liste.addView(text(ort, GRAD_KLEIN, s.tinte), LayoutParams(MATCH, WRAP))
    }

    fun unterListe(v: View) = liste.addView(v, LayoutParams(MATCH, WRAP).apply { topMargin = s.r(3.0) })

    /** Angabe zum Gerät: oben klein was, darunter der Wert. */
    fun angabe(was: Int, wert: String, farbe: Int = s.tinte, punkt: Boolean = false) = daten.angabe(context.getString(was), wert, farbe, punkt)

    fun text(x: String, groesse: Double, farbe: Int, fett: Boolean = false) = TextView(context).apply {
        text = x
        setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat())
        setTextColor(farbe)
        if (fett) typeface = s.mittel
    }

    private fun senkrecht() = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
}

/** Angaben zu zweit nebeneinander; passt eine IP-Adresse nicht in die halbe Breite, untereinander. */
@SuppressLint("ViewConstructor")
class Angabenraster(kontext: Context, private val s: Stil, private val eng: Boolean) : ViewGroup(kontext) {
    private val luecke = s.r(2.0)
    private var spalten = 2

    fun angabe(was: String, wert: String, farbe: Int, punkt: Boolean) {
        fun text(x: String, groesse: Double, farbe: Int) = TextView(context).apply { text = x; setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat()); setTextColor(farbe) }
        addView(LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            addView(text(was, GRAD_KLEIN, s.leise))
            addView(LinearLayout(context).apply {
                gravity = Gravity.CENTER_VERTICAL
                if (punkt) addView(Pulspunkt(context, s), LinearLayout.LayoutParams(WRAP, WRAP).apply { rightMargin = s.r(0.5) })
                addView(text(wert, if (eng) GRAD_KLEIN else GRAD_TEXT, farbe).apply { typeface = s.mittel; fontFeatureSettings = "tnum" })
            })
        })
    }

    override fun onMeasure(b: Int, h: Int) {
        val gesamt = MeasureSpec.getSize(b)
        val probe = Paint().apply { textSize = s.e(if (eng) GRAD_KLEIN else GRAD_TEXT).toFloat(); typeface = s.mittel }
        spalten = if ((gesamt - luecke) / 2 >= probe.measureText("192.168.178.188")) 2 else 1
        val breite = (gesamt - luecke * (spalten - 1)) / spalten
        var hoch = 0
        for (i in 0 until childCount step spalten) {
            hoch += (i until minOf(childCount, i + spalten)).maxOf { getChildAt(it).run { measure(MeasureSpec.makeMeasureSpec(breite, MeasureSpec.EXACTLY), MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)); measuredHeight } }
            if (i + spalten < childCount) hoch += abstand()
        }
        setMeasuredDimension(gesamt, hoch)
    }
    private fun abstand() = if (spalten == 2) luecke else luecke / 2
    override fun onLayout(neu: Boolean, l: Int, o: Int, r: Int, u: Int) {
        val breite = (width - luecke * (spalten - 1)) / spalten
        var y = 0
        for (i in 0 until childCount step spalten) {
            val reihe = (i until minOf(childCount, i + spalten)).map { getChildAt(it) }
            reihe.forEachIndexed { n, v -> v.layout(n * (breite + luecke), y, n * (breite + luecke) + breite, y + v.measuredHeight) }
            y += reihe.maxOf { it.measuredHeight } + abstand()
        }
    }
}
