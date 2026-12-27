// Aufbau der Startseite: Logo, Inhalt, unten die Angaben zum Gerät. Was darauf steht, bestimmt MainActivity.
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
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.view.ViewCompat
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
    override fun onMeasure(b: Int, h: Int) = setMeasuredDimension(MeasureSpec.getSize(b), (3 * s.dp).roundToInt())
    override fun onDraw(c: Canvas) {
        val r = height / 2f
        stift.color = s.haar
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
 * [gross]: Logo und Name groß und mittig, sonst klein als Kopfzeile. Quer stehen sie immer links daneben.
 * Das Logo behält seinen Platz, gleich was darunter steht.
 */
@SuppressLint("ViewConstructor")
class Startseite(kontext: Context, private val s: Stil, private val gross: Boolean) : LinearLayout(kontext) {
    private val lage = resources.configuration
    private val quer = lage.screenWidthDp > lage.screenHeightDp && lage.screenWidthDp >= 560
    val mittig = gross && !quer
    private val inhalt = senkrecht()
    private val daten = senkrecht()

    init {
        isClickable = true
        setBackgroundColor(s.papier)
        val hoch = lage.screenHeightDp * s.dp
        val rand = (24 * s.dp).roundToInt()
        val name = text(context.getString(R.string.app_name), if (gross || quer) 1.9 else 1.33, s.tinte, true)
        fun logo(hoehe: Float) = ImageView(context).apply {
            setImageResource(if (s.dunkel) R.drawable.logo_dunkel else R.drawable.logo)
            layoutParams = LayoutParams((hoehe * drawable.intrinsicWidth / drawable.intrinsicHeight).roundToInt(), hoehe.roundToInt())
            importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        }
        val rechts = object : LinearLayout(context) {
            override fun onMeasure(b: Int, h: Int) { // höchstens 480 dp breit und mittig
                val r = maxOf(rand, (MeasureSpec.getSize(b) - (480 * s.dp).roundToInt()) / 2)
                if (paddingLeft != r) setPadding(r, paddingTop, r, paddingBottom)
                super.onMeasure(b, h)
            }
        }.apply { orientation = LinearLayout.VERTICAL; setPadding(rand, 0, rand, (20 * s.dp).roundToInt()) }
        fun abstand(h: Float) = rechts.addView(View(context), LayoutParams(MATCH, h.roundToInt()))

        if (!quer && gross) {
            abstand(hoch * if (lage.screenHeightDp < 640) 0.03f else 0.06f)
            rechts.addView(logo(if (lage.screenHeightDp < 640) hoch * 0.26f else minOf(290 * s.dp, hoch * 0.34f)).apply { (layoutParams as LayoutParams).gravity = Gravity.CENTER_HORIZONTAL })
            rechts.addView(mitte(name), LayoutParams(MATCH, WRAP).apply { topMargin = s.e(1.3) })
        } else if (!quer) {
            abstand(12 * s.dp)
            rechts.addView(LinearLayout(context).apply {
                gravity = Gravity.CENTER_VERTICAL
                addView(logo(60 * s.dp))
                addView(name, LayoutParams(0, WRAP, 1f).apply { leftMargin = (14 * s.dp).roundToInt() })
            }, LayoutParams(MATCH, WRAP).apply { bottomMargin = s.e(1.1) })
        } else abstand(if (lage.screenHeightDp >= 560) hoch * 0.12f else 16 * s.dp)
        ViewCompat.setAccessibilityHeading(name, true)
        rechts.addView(inhalt, LayoutParams(MATCH, WRAP))
        rechts.addView(View(context), LayoutParams(MATCH, 0, 1f))
        rechts.addView(daten, LayoutParams(MATCH, WRAP).apply { topMargin = s.e(1.3) })

        if (quer) addView(senkrecht().apply {
            gravity = Gravity.CENTER
            addView(logo(minOf(320 * s.dp, hoch * 0.5f)))
            addView(mitte(name), LayoutParams(MATCH, WRAP).apply { topMargin = s.e(0.8) })
        }, LayoutParams(0, MATCH, 0.42f))
        addView(ScrollView(context).apply { isFillViewport = true; addView(rechts) }, LayoutParams(0, MATCH, 0.58f))
    }

    fun dazu(v: View, abstand: Double = 0.0) = inhalt.addView(v, LayoutParams(MATCH, WRAP).apply { topMargin = s.e(abstand) })
    fun linie() = inhalt.addView(haarlinie())
    fun luft(hoehe: Double) = inhalt.addView(View(context), LayoutParams(MATCH, s.e(hoehe)))

    /** Zeile der Angaben zum Gerät: links was, rechts der Wert. */
    fun angabe(was: Int, wert: String, farbe: Int = s.tinte, punkt: Boolean = false) {
        if (daten.childCount == 0) daten.addView(haarlinie())
        daten.addView(LinearLayout(context).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding(0, s.e(0.5), 0, s.e(0.5))
            addView(text(context.getString(was), 0.83, s.leise), LayoutParams(WRAP, WRAP))
            addView(View(context), LayoutParams(s.e(0.8), 1))
            addView(LinearLayout(context).apply {
                gravity = Gravity.CENTER_VERTICAL or Gravity.END
                if (punkt) addView(Pulspunkt(context, s), LayoutParams(WRAP, WRAP).apply { rightMargin = s.e(0.25) })
                addView(text(wert, 0.83, farbe, true).apply { gravity = Gravity.END })
            }, LayoutParams(0, WRAP, 1f))
        })
        daten.addView(haarlinie())
    }

    fun text(x: String, groesse: Double, farbe: Int, fett: Boolean = false) = TextView(context).apply {
        text = x
        setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat())
        setTextColor(farbe)
        if (fett) typeface = s.mittel
    }

    private fun senkrecht() = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
    private fun haarlinie() = View(context).apply { setBackgroundColor(s.haar); layoutParams = LayoutParams(MATCH, s.strich) }
}
