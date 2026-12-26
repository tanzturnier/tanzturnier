// Farben, Tasten und Raster der Wertungsmaske, wie src/server/web/digi/digi.css.
package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.text.SpannableString
import android.text.style.RelativeSizeSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import android.widget.TextView
import kotlin.math.hypot
import kotlin.math.roundToInt

/** Farbtafel und Maß: [em] in Pixeln wächst mit „Aa“ und der Schriftgröße des Geräts. */
class Stil(val dunkel: Boolean, val em: Float, val dp: Float) {
    private fun f(hell: String, nacht: String) = Color.parseColor(if (dunkel) nacht else hell)
    val papier = f("#f4f1ea", "#0f141a")
    val flaeche = f("#ffffff", "#1a222c")
    val tinte = f("#1d2330", "#eef1f4")
    val leise = f("#5b6372", "#a3adba")
    val linie = f("#c9c3b4", "#334050")
    val akzent = f("#1d4f6e", "#e0b64a")
    val aufAkzent = f("#ffffff", "#141a21")
    val gut = f("#1f7a45", "#5fd08f")
    val warn = f("#9a5b00", "#f0b44c")
    val warnFlaeche = f("#fff1d6", "#3a2d12")
    val fehler = f("#b3261e", "#ff8a80")
    val fehlerFlaeche = f("#fde4e1", "#3d1b19")
    val gesperrt = f("#e4e0d6", "#252e39")
    val alarm = Color.parseColor("#b3261e")

    fun e(x: Double) = (x * em).roundToInt()
    fun flaeche(grund: Int, rand: Int = Color.TRANSPARENT, radius: Double = 0.7, dick: Float = 2f, gestrichelt: Boolean = false) = GradientDrawable().apply {
        setColor(grund)
        cornerRadius = e(radius).toFloat()
        if (rand != Color.TRANSPARENT) { if (gestrichelt) setStroke((dick * dp).roundToInt(), rand, 8 * dp, 5 * dp) else setStroke((dick * dp).roundToInt(), rand) }
    }
}

/** Ein Knopf mit eigenen Farben; [an] = gewählt, für Bedienungshilfen als Schalter. */
@SuppressLint("ViewConstructor")
class Taste(kontext: Context, private val s: Stil, private val radius: Double, groesse: Double, hoehe: Double, private val schalter: Boolean = false) : Button(kontext) {
    var eckzeichen = "" // klein oben rechts, solange die Taste gewählt ist
    var an = false; private set
    private var farben: List<Int>? = null
    private val stift = Paint(Paint.ANTI_ALIAS_FLAG)

    init {
        isAllCaps = false
        stateListAnimator = null
        includeFontPadding = false
        minWidth = 0
        minimumWidth = 0
        minHeight = s.e(hoehe)
        minimumHeight = s.e(hoehe)
        setPadding(s.e(0.25), s.e(0.2), s.e(0.25), s.e(0.2))
        setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat())
        typeface = Typeface.create(typeface, Typeface.BOLD)
    }

    fun faerbe(grund: Int, rand: Int, schrift: Int, an: Boolean = false, dick: Float = 2f) {
        val neu = listOf(grund, rand, schrift, dick.toInt())
        if (this.an != an) { this.an = an; isSelected = an; invalidate() }
        if (neu == farben) return
        farben = neu
        setTextColor(schrift)
        val druck = ColorStateList.valueOf(schrift and 0x00ffffff or 0x33000000)
        background = RippleDrawable(druck, s.flaeche(grund, rand, radius, dick), null)
    }
    /** Übliche Farben einer wählbaren Taste. */
    fun waehle(an: Boolean, grund: Int = s.flaeche) = if (an) faerbe(s.akzent, s.akzent, s.aufAkzent, true) else faerbe(grund, s.linie, s.tinte)
    fun frei(ja: Boolean) { isEnabled = ja; alpha = if (ja) 1f else 0.42f }
    fun beschrifte(t: String) { if (text.toString() != t) text = t }
    /** Zweite, kleine Zeile unter der Aufschrift. */
    fun beschrifte(t: String, klein: String) {
        val neu = "$t\n$klein"
        if (text.toString() != neu) text = SpannableString(neu).apply { setSpan(RelativeSizeSpan(0.48f), t.length, neu.length, 0) }
    }

    override fun onDraw(c: Canvas) {
        super.onDraw(c)
        if (!an || eckzeichen.isEmpty()) return
        stift.color = currentTextColor
        stift.textSize = s.e(0.85).toFloat()
        stift.textAlign = Paint.Align.RIGHT
        c.drawText(eckzeichen, width - s.e(0.45).toFloat(), s.e(1.05).toFloat(), stift)
    }
    override fun onInitializeAccessibilityNodeInfo(i: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(i)
        i.isCheckable = schalter
        @Suppress("DEPRECATION") // der Nachfolger braucht Android 16
        i.isChecked = schalter && an
    }
}

/** Gleich breite Spalten: feste Zahl oder so viele, wie mit [mindest] Breite passen. */
@SuppressLint("ViewConstructor")
class Raster(kontext: Context, private val spalten: Int, private val mindest: Int, private val luecke: Int) : ViewGroup(kontext) {
    /** Wenige Teile nehmen die ganze Breite ein (nur ohne feste Spaltenzahl). */
    var fuellend = false
    private var n = 1
    private var breite = 0
    private val hoehen = ArrayList<Int>()

    override fun onMeasure(b: Int, h: Int) {
        val gesamt = MeasureSpec.getSize(b)
        n = if (spalten > 0) spalten else maxOf(1, (gesamt + luecke) / (mindest + luecke)).coerceAtMost(if (fuellend) maxOf(1, childCount) else Int.MAX_VALUE)
        breite = maxOf(0, (gesamt - luecke * (n - 1)) / n)
        hoehen.clear()
        val sb = MeasureSpec.makeMeasureSpec(breite, MeasureSpec.EXACTLY)
        for (zeile in 0 until (childCount + n - 1) / n) {
            val kinder = (zeile * n until minOf(childCount, (zeile + 1) * n)).map { getChildAt(it) }
            kinder.forEach { it.measure(sb, MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)) }
            val hoch = kinder.maxOf { it.measuredHeight }
            hoehen += hoch
            kinder.forEach { it.measure(sb, MeasureSpec.makeMeasureSpec(hoch, MeasureSpec.EXACTLY)) }
        }
        setMeasuredDimension(gesamt, hoehen.sum() + luecke * maxOf(0, hoehen.size - 1))
    }
    override fun onLayout(neu: Boolean, l: Int, o: Int, r: Int, u: Int) {
        var y = 0
        hoehen.forEachIndexed { zeile, hoch ->
            for (i in zeile * n until minOf(childCount, (zeile + 1) * n)) {
                val x = (i % n) * (breite + luecke)
                getChildAt(i).layout(x, y, x + breite, y + hoch)
            }
            y += hoch + luecke
        }
    }
}

/** „Turnier · Runde“: Wird es eng, verliert nur das Turnier Zeichen, die Runde bleibt lesbar. */
@SuppressLint("ViewConstructor", "AppCompatCustomView")
class Kopfzeile(kontext: Context) : TextView(kontext) {
    private var turnier = ""
    private var runde = ""
    fun setze(turnier: String, runde: String) {
        if (this.turnier == turnier && this.runde == runde) return
        this.turnier = turnier
        this.runde = runde
        contentDescription = listOf(turnier, runde).filter { it.isNotEmpty() }.joinToString(" · ")
        text = contentDescription
        requestLayout()
    }
    init { setHorizontallyScrolling(true) } // kein Umbruch: gekürzt wird hier
    override fun onMeasure(b: Int, h: Int) {
        val platz = MeasureSpec.getSize(b) - paddingLeft - paddingRight
        val ende = if (runde.isEmpty()) "" else if (turnier.isEmpty()) runde else " · $runde"
        var t = turnier + ende
        var n = turnier.length
        while (n > 1 && paint.measureText(t) > platz) t = turnier.take(--n).trimEnd() + "…" + ende
        if (text.toString() != t) text = t
        super.onMeasure(b, h)
    }
}

/** Feld für die Unterschrift; Striche in 1000 × 300 wie am Turnierrechner. */
@SuppressLint("ViewConstructor")
class Unterschriftsfeld(kontext: Context, s: Stil, anfang: List<List<Int>>, private val hoechstens: Int, private val fertig: (List<List<Int>>) -> Unit) : View(kontext) {
    private var striche = anfang.map { it.toMutableList() }.toMutableList()
    private var finger = -1
    private val stift = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
        color = s.tinte
    }

    init { background = s.flaeche(s.flaeche, s.linie, 0.7, 2f, true) }

    fun setze(neu: List<List<Int>>) { if (finger < 0 && neu != striche) { striche = neu.map { it.toMutableList() }.toMutableList(); invalidate() } }

    override fun onMeasure(b: Int, h: Int) {
        val breit = minOf(MeasureSpec.getSize(b), hoechstens * Regeln.FELD_B / Regeln.FELD_H)
        setMeasuredDimension(breit, breit * Regeln.FELD_H / Regeln.FELD_B)
    }
    override fun onDraw(c: Canvas) {
        stift.strokeWidth = maxOf(3f, 5f * width / Regeln.FELD_B)
        fun x(v: Int) = v.toFloat() * width / Regeln.FELD_B
        fun y(v: Int) = v.toFloat() * height / Regeln.FELD_H
        for (s in striche) {
            val p = Path()
            p.moveTo(x(s[0]), y(s[1]))
            if (s.size == 2) p.lineTo(x(s[0]) + 0.1f, y(s[1]))
            for (i in 2 until s.size step 2) p.lineTo(x(s[i]), y(s[i + 1]))
            c.drawPath(p, stift)
        }
    }

    private fun punkt(x: Float, y: Float) = listOf((x / width * Regeln.FELD_B).roundToInt().coerceIn(0, Regeln.FELD_B), (y / height * Regeln.FELD_H).roundToInt().coerceIn(0, Regeln.FELD_H))
    @SuppressLint("ClickableViewAccessibility") // unterschrieben wird mit dem Finger
    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                if (striche.size >= Regeln.MAX_STRICHE) return true
                parent.requestDisallowInterceptTouchEvent(true) // sonst rollt die Seite
                finger = e.getPointerId(0)
                striche += punkt(e.x, e.y).toMutableList()
            }
            MotionEvent.ACTION_MOVE -> {
                val i = e.findPointerIndex(finger)
                if (i < 0) return true
                val s = striche.last()
                fun nimm(x: Float, y: Float) {
                    val (px, py) = punkt(x, y)
                    if (hypot((px - s[s.size - 2]).toDouble(), (py - s[s.size - 1]).toDouble()) < 5 || striche.sumOf { it.size } >= Regeln.MAX_ZAHLEN) return
                    s += px
                    s += py
                }
                for (k in 0 until e.historySize) nimm(e.getHistoricalX(i, k), e.getHistoricalY(i, k))
                nimm(e.getX(i), e.getY(i))
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> if (finger >= 0) { finger = -1; fertig(striche.map { it.toList() }) }
        }
        invalidate()
        return true
    }
}

fun mitte(v: TextView) = v.apply { gravity = Gravity.CENTER }
