// Farben, Tasten und Raster der Wertungsmaske: Farbbedeutung wie src/server/web/digi/digi.css, Bedienelemente nach Material.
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

/** Die drei Schriftgrade in em. Nur Zahlen, die getippt werden, dürfen davon abweichen. */
const val GRAD_GROSS = 1.67
const val GRAD_TEXT = 0.95
const val GRAD_KLEIN = 0.83

/** Ecken von Knöpfen und Eingabefeldern: 16 dp. */
const val RUND = 0.89

/** Farbtafel und Maß: [em] in Pixeln wächst mit „Aa“ und der Schriftgröße des Geräts. */
class Stil(val dunkel: Boolean, val em: Float, val dp: Float) {
    private fun f(hell: String, nacht: String) = Color.parseColor(if (dunkel) nacht else hell)
    // Farben des Logos und der Download-Seite: Marineblau (dunkel: hell) ist Schrift und alles, was der Wertungsrichter eingetragen hat.
    // Petrol ist, was als Nächstes zu tun ist: Hauptknopf und das Feld, in das gerade geschrieben wird. Rot nur für Fehlendes und Fehler.
    // Gold bleibt dem Haken aus dem Logo vorbehalten: gesichert, abgesendet.
    val papier = f("#ffffff", "#0a1433")
    val tinte = f("#0b1e54", "#eef2ff")
    val leise = f("#4b5470", "#b9c4e0")
    val linie = f("#7c86a0", "#6a78a3")    // Rand von Feldern und Knöpfen
    val haar = f("#d9dee8", "#28345c")     // trennt nur
    val akzent = f("#0b1e54", "#dfe6fb")
    val aufAkzent = f("#ffffff", "#0b1e54")
    val aktion = f("#00757a", "#45c4c1")
    val aufAktion = f("#ffffff", "#04142c")
    val gut = aktion
    val warn = f("#b3361e", "#ffa08a")
    val warnFlaeche = f("#fdf1d8", "#3a3424")
    val fehler = warn
    val fehlerFlaeche = f("#fbe0df", "#4a2230")
    val gesperrt = f("#e8ecf3", "#1b2853")
    val band = f("#eef1f6", "#15214a")
    val leiste = papier
    val marke = aktion
    val aufMarke = aufAktion
    val glas = f("#9effffff", "#94162858")
    val glasrand = f("#f2ffffff", "#42bed7ff")
    val eingabe = f("#ccffffff", "#99050e28") // PIN-Feld auf Glas
    // Kopf der Wertung, in beiden Darstellungen dunkel.
    val kopf = Color.parseColor("#0b1e54")
    val kopfEnde = Color.parseColor("#0d4a68")
    val aufKopf = Color.WHITE
    val aufKopfLeise = Color.parseColor("#c9d6ea")
    val aufKopfWarn = Color.parseColor("#ffa08a")
    val alarm = Color.parseColor("#b3361e")
    val strich = maxOf(1, dp.roundToInt())
    val mittel: Typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)

    /** Raster: [n] mal 8 dp, wächst mit der Schrift. */
    fun r(n: Double) = (n * 8 / 18 * em).roundToInt()
    fun e(x: Double) = (x * em).roundToInt()
    fun flaeche(grund: Int, rand: Int = Color.TRANSPARENT, radius: Double = 0.0, dick: Float = 1f) = GradientDrawable().apply {
        setColor(grund)
        cornerRadius = e(radius).toFloat()
        if (rand != Color.TRANSPARENT) setStroke(maxOf(1, (dick * dp).roundToInt()), rand)
    }
}

/** Ein Knopf mit eigenen Farben; [an] = gewählt, für Bedienungshilfen als Schalter. */
@SuppressLint("ViewConstructor")
class Taste(kontext: Context, private val s: Stil, private val radius: Double, groesse: Double, hoehe: Double, private val schalter: Boolean = false) : Button(kontext) {
    var eckzeichen = "" // klein oben rechts, solange die Taste gewählt ist
    var an = false; private set
    private var soll = listOf(0, 0, 0)
    private var farben: List<Int>? = null
    /** 0 bis 3 Merkpunkte als Kreise statt einer Aufschrift; mit Aufschrift stehen sie links davon ([KREISBREITE]). */
    var kreise = -1
        set(n) { if (field != n) { field = n; invalidate() } }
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
        typeface = s.mittel
    }

    fun faerbe(grund: Int, rand: Int, schrift: Int, an: Boolean = false) {
        if (this.an != an) { this.an = an; isSelected = an; invalidate() }
        soll = listOf(grund, rand, schrift)
        male()
    }
    private fun male() {
        val neu = if (isEnabled) soll else listOf(s.gesperrt, if (radius == 0.0) s.linie else s.gesperrt, s.leise)
        if (neu == farben) return
        farben = neu
        val (grund, kante, schrift) = neu
        // Felder im Raster teilen sich ihre Linie: Auch zwischen zwei gewählten bleibt sie zu sehen.
        val rand = if (radius == 0.0 && kante != Color.TRANSPARENT) s.linie else kante
        setTextColor(schrift)
        val druck = ColorStateList.valueOf(schrift and 0x00ffffff or 0x33000000)
        background = RippleDrawable(druck, s.flaeche(grund, rand, radius), s.flaeche(Color.WHITE, radius = radius))
    }
    /** Übliche Farben einer wählbaren Taste. */
    fun waehle(an: Boolean) = if (an) faerbe(s.akzent, s.akzent, s.aufAkzent, true) else faerbe(s.papier, s.linie, s.tinte)
    fun frei(ja: Boolean) { isEnabled = ja; male() }
    fun beschrifte(t: String) { if (text.toString() != t) text = t }
    /** Größe der zweiten Zeile gegenüber der ersten. */
    var kleiner = 0.48f
    /** Zweite, kleine Zeile unter der Aufschrift. */
    fun beschrifte(t: String, klein: String) {
        val neu = "$t\n$klein"
        if (text.toString() != neu) text = SpannableString(neu).apply { setSpan(RelativeSizeSpan(kleiner), t.length, neu.length, 0) }
    }

    override fun onDraw(c: Canvas) {
        super.onDraw(c)
        if (kreise >= 0) if (text.isEmpty()) maleKreise(c, s, kreise, width, height, 0.36, currentTextColor) else maleKreise(c, s, kreise, s.e(KREISBREITE), height, 0.28, currentTextColor)
        if (!an || eckzeichen.isEmpty()) return
        stift.color = currentTextColor
        stift.textSize = s.e(0.7).toFloat()
        stift.textAlign = Paint.Align.RIGHT
        c.drawText(eckzeichen, width - s.e(0.25).toFloat(), s.e(0.8).toFloat(), stift)
    }
    override fun onInitializeAccessibilityNodeInfo(i: AccessibilityNodeInfo) {
        super.onInitializeAccessibilityNodeInfo(i)
        i.isCheckable = schalter
        @Suppress("DEPRECATION") // der Nachfolger braucht Android 16
        i.isChecked = schalter && an
    }
}

const val KREISBREITE = 3.0

/** Drei Kreise, davon [n] gefüllt. */
private fun maleKreise(c: Canvas, s: Stil, n: Int, breite: Int, hoehe: Int, radius: Double, farbe: Int) {
    val stift = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = farbe; strokeWidth = 1.5f * s.dp }
    val r = (radius * s.em).toFloat()
    for (i in 0 until Bogen.MERK_MAX) {
        stift.style = if (i < n) Paint.Style.FILL_AND_STROKE else Paint.Style.STROKE
        c.drawCircle(breite / 2f + (i - (Bogen.MERK_MAX - 1) / 2f) * r * 2.6f, hoehe / 2f, r, stift)
    }
}

/** Die Kreise als Beschriftung in der Zählleiste. */
@SuppressLint("ViewConstructor")
class Kreise(kontext: Context, private val s: Stil, private val n: Int) : View(kontext) {
    override fun onMeasure(b: Int, h: Int) = setMeasuredDimension(MeasureSpec.getSize(b), s.e(0.9))
    override fun onDraw(c: Canvas) = maleKreise(c, s, n, width, height, 0.28, s.tinte)
}

/** Gleich breite Spalten: feste Zahl oder so viele, wie mit [mindest] Breite passen. */
@SuppressLint("ViewConstructor")
class Raster(kontext: Context, private val spalten: Int, private val mindest: Int, /** Negativ: Felder teilen sich ihre Linie. */ private val luecke: Int) : ViewGroup(kontext) {
    private var n = 1
    private var breite = 0
    private val hoehen = ArrayList<Int>()

    override fun onMeasure(b: Int, h: Int) {
        val gesamt = MeasureSpec.getSize(b)
        n = if (spalten > 0) spalten else maxOf(1, (gesamt + luecke) / (mindest + luecke))
        breite = maxOf(0, (gesamt - luecke * (n - 1)) / n)
        hoehen.clear()
        val zeilen = (childCount + n - 1) / n
        // Ist die Höhe vorgegeben, füllen die Felder sie aus: Sonst klafft zwischen zwei Zeilen eine Lücke.
        val fest = if (MeasureSpec.getMode(h) == MeasureSpec.EXACTLY && zeilen > 0) MeasureSpec.getSize(h) - luecke * (zeilen - 1) else 0
        val sb = MeasureSpec.makeMeasureSpec(breite, MeasureSpec.EXACTLY)
        for (zeile in 0 until zeilen) {
            val kinder = (zeile * n until minOf(childCount, (zeile + 1) * n)).map { getChildAt(it) }
            kinder.forEach { it.measure(sb, MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)) }
            val hoch = maxOf(kinder.maxOf { it.measuredHeight }, fest * (zeile + 1) / zeilen - fest * zeile / zeilen)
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

    init { background = s.flaeche(s.papier, s.tinte, 0.2) }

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
