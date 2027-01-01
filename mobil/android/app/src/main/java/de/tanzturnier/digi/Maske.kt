package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Context
import android.content.res.ColorStateList
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Outline
import android.graphics.Paint
import android.graphics.Typeface
import android.graphics.drawable.RippleDrawable
import android.os.Build
import android.os.SystemClock
import android.text.SpannableString
import android.text.style.ImageSpan
import android.text.style.RelativeSizeSpan
import android.text.style.StyleSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.ViewOutlineProvider
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat

/**
 * Oberfläche der Wertung. Sie entscheidet nichts: Was zu sehen ist, sagt [Wertung.ansicht], jeder Tipp geht an die Wertung.
 * Aufgebaut wird nur neu, wenn sich der Aufbau ändert; sonst bringt [immer] die vorhandenen Teile auf den Stand.
 * Gegenstück: mobil/ios/Digi/Maske.swift.
 */
@SuppressLint("ViewConstructor")
class Maske(kontext: Context, private val w: Wertung, private val texte: Texte, private val e: Einstellungen, private val buehne: Buehne, private val erbitteKamera: ((Boolean) -> Unit) -> Unit) : FrameLayout(kontext) {
    private lateinit var s: Stil
    private lateinit var inhalt: LinearLayout
    private lateinit var fuss: LinearLayout
    private lateinit var aussen: LinearLayout          // Kopf, Inhalt, Fuß
    private var rolle: ScrollView? = null
    /** Hier gibt es nichts einzugeben: Glastafel im Saal statt Kopf, Inhalt und Fuß. */
    private val aufBuehne get() = w.ansicht == Ansicht.VERBINDET || w.ansicht == Ansicht.WARTEN || w.ansicht == Ansicht.ABGESENDET
    private var bau: List<Any?> = emptyList()
    private var stelle: List<Any?> = emptyList()       // was gerade gewertet wird: Nur dann bleibt die Rollposition
    private val immer = mutableListOf<() -> Unit>()    // nach jeder Änderung
    private val zeiten = mutableListOf<() -> Unit>()   // mehrmals je Sekunde
    private var dialog: View? = null
    private var dialogbau: (() -> Unit)? = null        // baut den offenen Dialog neu, etwa nach dem Drehen

    private fun t(x: Satz) = texte.text(w.sprache, x)
    private fun t(k: String, vararg x: Any) = t(Satz(k, *x))
    private fun name(x: Tanz) = texte.name(w.sprache, x.name, x.nameEn)

    private val dp get() = resources.displayMetrics.density
    private val breit get() = width / dp
    private val hoch get() = height / dp
    private val quer get() = hoch <= 560 && breit >= 560 // Handy quer: wenig Höhe
    private val flach get() = hoch <= 480 && breit >= 560 // Dialog: Knöpfe rechts daneben, Ziffern über dem Text, damit alle zu sehen sind
    private val weit get() = breit >= 700

    private val ticker = object : Runnable { override fun run() { zeiten.forEach { it() }; postDelayed(this, 200) } }
    override fun onAttachedToWindow() { super.onAttachedToWindow(); ticker.run() }
    override fun onDetachedFromWindow() { removeCallbacks(ticker); super.onDetachedFromWindow() }
    override fun onSizeChanged(b: Int, h: Int, vb: Int, vh: Int) { super.onSizeChanged(b, h, vb, vh); post { zeichne() } }

    private var finger = false      // liegt gerade auf
    private var nachholen = false   // so lange aufgeschobener Umbau
    private var geschluckt = false  // Tipp kurz nach einem Rücken der Maske (R2-WT-1)
    override fun dispatchTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_DOWN) geschluckt = w.tippGesperrt
        if (geschluckt) return true
        val ende = e.actionMasked == MotionEvent.ACTION_UP || e.actionMasked == MotionEvent.ACTION_CANCEL
        if (e.actionMasked == MotionEvent.ACTION_DOWN) finger = true else if (ende) finger = false
        val genommen = super.dispatchTouchEvent(e)
        if (ende && nachholen) post { zeichne() } // Android stellt den Tipp selbst in die Schlange: erst er, dann der Umbau
        return genommen
    }

    // --- Aufbau -------------------------------------------------------------------------------
    fun zeichne() {
        if (width == 0 || height == 0) return
        if (seite != null && seiteBleibt()) return // darunter wird erst wieder gebaut, wenn sie zu ist
        faerbeRaender()
        val r = w.gezeigteRunde
        val b = r?.takeIf { it.passt && it.bekannt }?.let { w.bogen(it) }
        val neu = listOf(
            w.ansicht, r?.freigabe, w.tanz, w.heat, w.sprache, width, height, dunkel(), e.schrift, resources.configuration.fontScale, w.warnung, w.wr, w.veranstaltung,
            r?.let { w.hinweis(it) }, r?.taenze, r?.kreuzvorgabe, r?.startnummern, r?.gebiete, r?.punkteMax, r?.folge, r?.taenze?.indices?.map { i -> b != null && Regeln.istFest(r, b, i) }, r?.kreuzzahlFest, r?.mehrereLetzte, r?.lift, w.liftAn, if (r?.istPlaetze == true) b?.lifts else null, r?.turnier, r?.name, b?.fest, b?.abgesendet, b?.kurz, b?.wdsf, r?.unterschrift, r?.merkpunkte, r?.merkKreuze, r?.paarMelden,
            w.restBisRueckkehr != null, w.hatNaechste, w.kannZurueck, w.kannFilmZeigen, w.kannFilmHolen, w.meldung, w.pin.isEmpty(),
            if (r?.ajs?.skating == true && b != null) listOf(w.geoeffnet, Regeln.ajsAusreisser(r, b), Regeln.ajsUnklar(r, b).map { it to w.grenzwahl(it) }, if (w.ansicht == Ansicht.UEBERSICHT) b.werte + b.werte2 else null).toString() else null,
        )
        // Unter dem Finger nicht umbauen, sonst geht der Tipp verloren; ist inzwischen etwas anderes dran, gilt er nicht mehr.
        if (neu != bau && finger && ort(r) == stelle) { nachholen = true; return }
        nachholen = false
        if (neu != bau) { bau = neu; baue(r) }
        immer.forEach { it() }
        zeiten.forEach { it() }
    }

    /** Die Leisten des Systems folgen „Farben“ aus der Anzeige, nicht nur dem Gerät; über dem Kopfband sind ihre Zeichen immer hell. */
    private fun faerbeRaender() {
        val d = dunkel()
        val oben = d || !aufBuehne
        val fenster = (context as? Activity)?.window ?: return
        // Erst danach: Beim Wechsel des Gerätemodus setzt Android die Zeichen der Leisten selbst noch einmal.
        post { WindowCompat.getInsetsController(fenster, this).run { isAppearanceLightStatusBars = !oben; isAppearanceLightNavigationBars = !d } }
    }

    private fun dunkel() = when (e.schema) {
        "hell" -> false
        "dunkel" -> true
        else -> Build.VERSION.SDK_INT >= 29 && resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
    }

    private fun ort(r: Runde?): List<Any?> = listOf(w.ansicht, r?.freigabe, w.tanz, w.heat)
    private fun baue(r: Runde?) {
        val ort = ort(r)
        val y = if (ort == stelle) rolle?.scrollY ?: 0 else 0
        stelle = ort
        immer.clear()
        zeiten.clear()
        val em = listOf(18f, 21f, 24f)[e.schrift - 1] * resources.configuration.fontScale.coerceIn(1f, 1.3f)
        // Handy quer, AJS und Punkte auf schmalen Handys: Noch größere Schrift ließe zwischen Kopf und Tasten keinen Platz für die Paare.
        s = Stil(dunkel(), (if (quer) minOf(em, maxOf(18f, hoch / 18)) else if (w.ansicht == Ansicht.AJS || w.ansicht == Ansicht.PUNKTE) minOf(em, maxOf(18f, breit / 16)) else em) * dp, dp)
        removeAllViews()
        val rand = s.r(if (breit < 480) 1.0 else 2.0)
        inhalt = spalte().apply { if (!aufBuehne) setPadding(rand, s.r(1.0), rand, s.r(3.0)) }
        fuss = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        aussen = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        val leiste = kopf(r)
        aussen.addView(leiste, LinearLayout.LayoutParams(MATCH, WRAP))
        // Absolute Wertung: Der Inhalt steht fest, die Säule füllt den Rest. Sonst rollt die Seite.
        val neu = if (w.ansicht == Ansicht.AJS) null else ScrollView(context).apply { isFillViewport = false; addView(begrenze(inhalt)) }
        rolle = neu
        if (aufBuehne && neu != null) baueBuehne(neu)
        else leiste.addOnLayoutChangeListener { v, _, _, _, u, _, _, _, _ -> // reicht bis unter die Statusleiste
            val hier = IntArray(2).also { v.getLocationInWindow(it) }
            val dort = IntArray(2).also { buehne.getLocationInWindow(it) }
            buehne.schlicht(s, hier[1] - dort[1] + u - v.top)
        }
        if (!aufBuehne && neu != null) aussen.addView(neu, LinearLayout.LayoutParams(MATCH, 0, 1f))
        addView(aussen, LayoutParams(MATCH, MATCH))

        w.warnung?.let { meldung(it, if (it.schluessel == "ohneVerbindung") "warn" else "fehler") }
        if (r != null) w.hinweis(r)?.let { meldung(it, "warn") }
        when (w.ansicht) {
            Ansicht.VERBINDET -> { gross(t(w.meldung ?: Satz("verbinde"))); dazu(Laufstreifen(context, s), 2 * R8) }
            Ansicht.ANMELDUNG -> anmeldung()
            Ansicht.VERDRAENGT -> { meldung(Satz("verdraengt"), "warn"); dazu(knopf(t("neuAnmelden"), HAUPT) { w.neuAnmelden() }, 0.6); filmknopf() }
            Ansicht.VERSION -> w.versionstext?.let { meldung(it, "fehler") }
            Ansicht.WARTEN -> { gross(t("warten")); leise(t("wartenHinweis")); ausgang() }
            Ansicht.GEAENDERT -> ausgang() // der Hinweis steht schon da
            Ansicht.UNBEKANNT -> meldung(Satz("rundeUnbekannt"), "fehler")
            Ansicht.START -> start(r!!)
            Ansicht.PUNKTE -> punkte(r!!)
            Ansicht.KREUZE -> { angaben(r!!, w.tanz); punktzeile(r); kreuze(r) }
            Ansicht.PLAETZE -> { angaben(r!!, w.tanz); punktzeile(r); plaetze(r) }
            Ansicht.AJS -> ajs(r!!)
            Ansicht.UEBERSICHT -> uebersicht(r!!)
            Ansicht.ABGESENDET -> abgesendet(r!!)
        }
        if (fuss.childCount > 0) aussen.addView(haarlinie())
        if (fuss.childCount > 0) aussen.addView(fuss.apply { setBackgroundColor(s.leiste) }, LinearLayout.LayoutParams(MATCH, WRAP))
        if (y > 0) neu?.post { neu.scrollTo(0, y) }
        dialog = null
        dialogbau?.invoke()
    }

    /** Unten die Glastafel, quer rechts; was darüber zu sehen ist, malt die Bühne. */
    private fun baueBuehne(rolle: ScrollView) {
        val seitlich = breit > hoch && breit >= 560
        val figur = if (w.ansicht != Ansicht.ABGESENDET) Figur.PAAR else if (w.gezeigteRunde?.let { w.bogen(it).abgesendet } == true) Figur.HAKEN else Figur.KEINE
        // Beim Senden sucht das Licht, bis der Turnierrechner den Empfang bestätigt.
        zeiten += {
            val wartet = figur == Figur.KEINE || w.ansicht == Ansicht.VERBINDET
            buehne.zeige(s, if (w.verbindung == Verbindung.AUS && figur != Figur.HAKEN) Licht.AUS else if (wartet) Licht.KALT else Licht.WARM, figur, seitlich)
        }
        val tafel = Glas(context, s, buehne).apply { s.r(if (breit < 360) 2.0 else 3.0).let { setPadding(it, it, it, it) }; addView(rolle, LayoutParams(MATCH, WRAP)) }
        val rand = ((if (breit < 360) 8 else 16) * dp).toInt()
        val feld = object : FrameLayout(context) {
            override fun onMeasure(b: Int, h: Int) { // höchstens 480 dp breit
                val gesamt = MeasureSpec.getSize(b)
                val links = if (seitlich) gesamt / 2 else 0
                val r = maxOf(rand, (gesamt - links - (480 * dp).toInt()) / 2)
                setPadding(links + r, rand / 2, r, rand)
                super.onMeasure(b, h)
            }
            override fun onLayout(neu: Boolean, l: Int, o: Int, r: Int, u: Int) {
                super.onLayout(neu, l, o, r, u)
                val hier = IntArray(2).also { tafel.getLocationInWindow(it) }
                val dort = IntArray(2).also { buehne.getLocationInWindow(it) }
                buehne.grenze = if (seitlich) Int.MAX_VALUE else hier[1] - dort[1]
            }
        }.apply { clipToPadding = false; addView(tafel, LayoutParams(MATCH, WRAP, if (seitlich) Gravity.CENTER_VERTICAL else Gravity.BOTTOM)) }
        aussen.addView(feld, LinearLayout.LayoutParams(MATCH, 0, 1f))
    }

    /** Höchstens 56 em breit und mittig. */
    private fun begrenze(v: View, hoehe: Int = WRAP) = object : FrameLayout(context) {
        override fun onMeasure(b: Int, h: Int) {
            val rand = maxOf(0, (MeasureSpec.getSize(b) - s.e(56.0)) / 2)
            if (paddingLeft != rand) setPadding(rand, 0, rand, 0)
            super.onMeasure(b, h)
        }
    }.apply { addView(v, LayoutParams(MATCH, hoehe)) }

    /** Turnier und Runde, darunter der Tanz, rechts groß der Buchstabe des Wertungsrichters: Er öffnet die Anzeige. */
    private fun kopf(r: Runde?): View {
        val turnier = text(r?.let { texte.name(w.sprache, it.turnier, it.turnierEn) }.orEmpty(), GRAD_KLEIN, s.aufKopf).apply { einzeilig() }
        val runde = text(r?.let { texte.name(w.sprache, it.name, it.nameEn) }.orEmpty(), GRAD_KLEIN, s.aufKopf).apply { einzeilig() }
        val titel = ueberschrift(text(when {
            w.ansicht == Ansicht.START -> t("zumStart")
            w.ansicht == Ansicht.UEBERSICHT -> t("abschluss")
            r == null || !r.passt || !r.bekannt -> w.veranstaltung
            w.ansicht == Ansicht.ABGESENDET && !r.istAjs -> ""
            else -> name(r.taenze[if (r.istAjs) 0 else w.tanz])
        }, if (quer) 1.1 else GRAD_GROSS, s.aufKopf, true)).apply { einzeilig() }
        val wer = text(w.wr?.name.orEmpty(), GRAD_KLEIN, s.aufKopfLeise).apply { einzeilig() }
        val stand = text("", GRAD_KLEIN, if (aufBuehne) s.tinte else s.aufKopf).apply { maxLines = 1 }
        zeiten += {
            val aus = w.verbindung == Verbindung.AUS
            val neu = t(w.verbindungstext)
            if (stand.text.toString() != neu) stand.text = mitHaken(neu)
            stand.setTextColor(if (aufBuehne) if (aus) s.warn else s.tinte else if (aus) s.aufKopfWarn else s.aufKopf)
            stand.typeface = if (aus) s.mittel else Typeface.DEFAULT
        }
        val kennung = w.wr?.kennung.orEmpty()
        val wr = Taste(context, s, RUND, if (kennung.isEmpty()) 1.0 else if (quer) 1.4 else GRAD_GROSS, if (quer) 2.6 else 3.4).apply {
            kleiner = 0.5f
            if (kennung.isEmpty()) text = "Aa" else beschrifte(kennung, "Aa")
            contentDescription = listOf(kennung, t("einstellungen")).filter { it.isNotEmpty() }.joinToString(", ")
            if (aufBuehne) faerbe(s.glas, s.glasrand, s.tinte) else faerbe(Color.TRANSPARENT, 0x73ffffff, s.aufKopf)
            setOnClickListener { zeigeEinstellungen() }
        }
        fun rechts(d: Double = 0.7) = LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(d) }
        fun rest() = LinearLayout.LayoutParams(0, WRAP, 1f)
        val links = if (aufBuehne) stand else if (quer) zeile(turnier to rest(), runde to rechts(), titel to rechts(1.2), wer to rechts(1.2), stand to rechts())
        else spalte(*listOfNotNull(r?.let { zeile(turnier to rest(), runde to rechts()) }, titel, zeile(wer to rest(), stand to rechts())).toTypedArray())
        // Üben darf jederzeit aufhören, werten nicht.
        val ende = if (!w.training) null else Taste(context, s, RUND, 1.2, if (quer) 2.6 else 3.4).apply {
            text = "✕"
            contentDescription = t("trainingBeenden")
            if (aufBuehne) faerbe(s.glas, s.glasrand, s.tinte) else faerbe(Color.TRANSPARENT, 0x73ffffff, s.aufKopf)
            setOnClickListener { w.trainingBeenden() }
        }
        return zeile(*listOfNotNull(links to rest(), ende?.let { it to LinearLayout.LayoutParams(s.e(if (quer) 3.2 else 3.0), WRAP).apply { leftMargin = s.e(0.7) } }, wr to LinearLayout.LayoutParams(s.e(if (quer) 4.0 else 3.6), WRAP).apply { leftMargin = s.e(0.7) }).toTypedArray()).apply {
            setPadding(s.r(2.0), s.r(if (quer) 0.5 else 1.0), s.r(2.0), s.r(if (quer) 0.5 else 1.0))
        }
    }

    // --- Anmeldung, Quittung -----------------------------------------------------------------------
    /** Nur wenn die Sitzung endet, während hier noch Ungesendetes liegt; sonst fragt die Startseite nach der PIN. */
    private fun anmeldung() {
        gross(t("pinTitel"))
        leise(t("pinHinweis"))
        meldung(Satz("pinOffen"), "warn")
        val stellen = List(6) { mitte(text("", GRAD_GROSS, s.tinte, true)) }
        dazu(zeile(*stellen.map { it to festBreit(2.6, 3.2).apply { setMargins(s.e(0.2), 0, s.e(0.2), 0) } }.toTypedArray()).apply { gravity = Gravity.CENTER }, 0.6)
        immer += { stellen.forEachIndexed { i, v -> v.text = if (i < w.pin.length) "•" else ""; v.background = s.flaeche(s.papier, if (i < w.pin.length) s.aktion else s.linie, 0.44, 2f) } }
        w.meldung?.let { meldung(it, "fehler") }
        val tasten = Raster(context, 3, 0, s.e(0.4))
        fun taste(x: String, hilfe: String? = null, tu: () -> Unit) = tasten.addView(Taste(context, s, 0.44, 1.6, 3.5).apply {
            text = x
            contentDescription = hilfe
            faerbe(s.band, s.band, s.tinte)
            setOnClickListener { tu() }
        })
        for (z in 1..9) taste("$z") { w.ziffer(z) }
        tasten.addView(View(context))
        taste("0") { w.ziffer(0) }
        taste("⌫", t("loeschenHilfe")) { w.loescheZiffer(false) }
        dazu(tasten, 0.6)
    }

    /** Zeile einer Liste: links worum es geht, rechts der Stand. */
    private fun listenzeile(links: View, rechts: TextView, tu: (() -> Unit)?) {
        val z = zeile(
            links to LinearLayout.LayoutParams(0, WRAP, 1f),
            rechts.apply { gravity = Gravity.END } to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) },
            text(if (tu == null) "" else "›", GRAD_GROSS, s.leise).apply { gravity = Gravity.END } to LinearLayout.LayoutParams(s.e(1.2), WRAP),
        ).apply {
            minimumHeight = s.e(3.2)
            setPadding(s.e(0.3), s.e(0.4), s.e(0.3), s.e(0.4))
            background = RippleDrawable(ColorStateList.valueOf(s.tinte and 0x00ffffff or 0x22000000), null, s.flaeche(Color.WHITE))
            if (tu != null) { setOnClickListener { tu() }; ViewCompat.setAccessibilityDelegate(this, null) }
        }
        dazu(z)
        dazu(haarlinie())
    }
    private fun linie() = View(context).apply { setBackgroundColor(s.linie); minimumHeight = s.strich }
    private fun haarlinie() = View(context).apply { setBackgroundColor(s.haar); minimumHeight = s.strich; layoutParams = LinearLayout.LayoutParams(MATCH, s.strich) }
    /** „✓“ am Anfang als Haken aus dem Logo; vorgelesen und verglichen wird weiter der Text. */
    private fun mitHaken(x: String): CharSequence = if (!x.startsWith("✓")) x else SpannableString(x).apply {
        val bild = context.getDrawable(R.drawable.haken_dunkel)!! // steht auf dem dunklen Kopfband
        bild.setBounds(0, 0, s.e(0.83), s.e(0.83) * bild.intrinsicHeight / bild.intrinsicWidth)
        setSpan(ImageSpan(bild, ImageSpan.ALIGN_BASELINE), 0, 1, 0)
    }

    private fun abgesendet(r: Runde) {
        val b = w.bogen(r)
        val titel = gross(if (b.abgesendet) t("gesendet") else "")
        dazu(text("${texte.name(w.sprache, r.turnier, r.turnierEn)}, ${texte.name(w.sprache, r.name, r.nameEn)}", GRAD_TEXT, s.tinte, true), R8)
        w.wr?.let { dazu(text(listOf(it.kennung, it.name).filter { x -> x.isNotEmpty() }.joinToString(", "), GRAD_TEXT, s.leise)) }
        if (!b.abgesendet) {
            val hinweis = text("", GRAD_TEXT, s.tinte).also { dazu(it, R8) }
            dazu(Laufstreifen(context, s), 2 * R8)
            val film = filmknopf()
            // Kurz nach dem Tipp ist das normal; erst ohne Verbindung oder bei einem Fehler wird es zur Warnung.
            zeiten += {
                val fehler = w.wartetext.schluessel != "ausstehend"
                val aus = fehler || w.verbindung == Verbindung.AUS
                val x = t(if (aus) Satz("nochNichtUebertragen") else w.wartetext)
                if (titel.text.toString() != x) titel.text = x
                titel.setTextColor(if (aus) s.warn else s.tinte)
                val h = if (fehler) t(w.wartetext) else if (aus) t("nochNichtUebertragenHinweis") else ""
                if (hinweis.text.toString() != h) hinweis.text = h
                hinweis.visibility = if (h.isEmpty()) GONE else VISIBLE
                film?.visibility = if (aus) VISIBLE else GONE
            }
        }
        val summe = w.summe(r)
        if (summe != null || b.abgesendet) dazu(Angabenraster(context, s, breit < 360).apply {
            if (summe != null) angabe(t("pruefsumme"), "$summe", s.tinte, false)
            if (b.abgesendet) angabe(t("korrekturWann"), t("nurNachFreigabe"), s.tinte, false)
        }, 2 * R8)
        val anders = b.wdsf
        if (summe != null && anders != null && anders >= 0 && anders != summe) meldung(Satz("pruefsummeAnders", anders), "fehler")
        if (b.abgesendet && b.kurz.isNotEmpty()) dazu(text(t("vergleich", b.kurz), GRAD_KLEIN, s.tinte).apply { typeface = Typeface.MONOSPACE }, R8)
        if (w.restBisRueckkehr != null) {
            dazu(knopf(t("fertig"), HAUPT) { w.kehreZurueck() }, 2 * R8)
            val rest = text("", GRAD_KLEIN, s.leise).also { dazu(it, R8) }
            zeiten += { w.restBisRueckkehr?.let { n -> t(if (w.training) "zurueckInTraining" else "zurueckIn", n).let { if (rest.text.toString() != it) rest.text = it } } }
        } else if (w.hatNaechste) dazu(knopf(t("naechste"), HAUPT) { w.naechsteRunde() }, 2 * R8)
        else if (b.abgesendet) { leise(t("wartenHinweis")); ausgang() }
    }
    private fun ausgang() { if (w.kannZurueck) dazu(knopf(t("zurStartseite"), NORMAL) { w.geheZurueck() }, 2 * R8) }

    private fun filmknopf(): View? = if (!w.kannFilmZeigen) null else knopf(t("filmZeigen"), NORMAL) { zeigeFilm() }.also { dazu(it, 2 * R8) }

    // --- Startseite der Runde -----------------------------------------------------------------------------
    /** Was zu werten ist, für wen, und die Tänze mit ihrem Stand. */
    private fun start(r: Runde) {
        gross(texte.name(w.sprache, r.turnier, r.turnierEn))
        dazu(text(texte.name(w.sprache, r.name, r.nameEn), GRAD_TEXT, s.tinte, true))
        val n = r.startnummern.size
        val gruppen = Regeln.heats(r, 0).size
        dazu(text(if (r.starter.isNotEmpty()) t("starter", n, texte.name(w.sprache, r.starter, r.starterEn)) else if (gruppen > 1) t("paareInGruppen", n, gruppen) else t("paare", n), GRAD_TEXT, s.tinte), 0.5)
        if (r.istPlaetze) dazu(text(t("plaetzeBis", Regeln.platzStand(r, w.bogen(r), 0).n), GRAD_TEXT, s.tinte))
        else if (r.kreuzvorgabe > 0) dazu(text(t("kreuzeOhneVorgabe", r.kreuzvorgabe), GRAD_TEXT, s.tinte))
        w.wr?.let { wr ->
            dazu(zeile(
                mitte(text(wr.kennung, 2.0, s.tinte, true)).apply { background = s.flaeche(s.papier, s.linie, 0.44); minWidth = s.e(3.2); setPadding(s.e(0.6), s.e(0.1), s.e(0.6), s.e(0.1)) } to LinearLayout.LayoutParams(WRAP, WRAP),
                text(wr.name, GRAD_TEXT, s.tinte, true) to LinearLayout.LayoutParams(0, WRAP, 1f).apply { leftMargin = s.e(0.8) },
            ), 0.8)
        }
        dazu(haarlinie(), 0.8)
        tanzliste(r)
        if (r.taenze.size > 1) leise(t("uebersichtHinweis"))
        dazu(auswahlleiste(w.sprache, listOf("de" to "Deutsch", "en" to "English")) { w.sprache = it }, 0.9)
        if (w.kannFilmHolen) dazu(knopf(t("filmHolen"), TEXT) { holeFilm() }.apply { maxLines = 2 }, 0.6)
        fussknoepfe(null, knopf(name(r.taenze[w.tanz]) + " ›", HAUPT) { w.waehleTanz(w.tanz) })
    }

    /** Die Tänze mit ihrem Stand; offene lassen sich antippen. */
    private fun tanzliste(r: Runde) {
        val b = w.bogen(r)
        r.taenze.forEachIndexed { i, tz ->
            val fest = if (r.istAjs) Regeln.allesBestaetigt(r, b) else Regeln.istFest(r, b, i)
            val (stand, farbe) = when {
                r.istAjs -> Regeln.maengel(r, b).let { m -> if (m.isEmpty()) "" to s.gut else t(m[0]) to s.fehler }
                r.istPlaetze -> Regeln.platzStand(r, b, i).let { st -> if (st.letzte > 0 && !fest) t(st.aussage) to s.warn else if (st.ok) "" to s.gut else if (st.vergeben > 0) t(st.aussage) to s.fehler else t("offen") to s.leise }
                else -> Regeln.kreuzStand(r, b, i).let { st ->
                    (if (st.n == 0 && !fest) t("offen") else if (st.v > 0) t("kreuze", st.n, st.v) else t("kreuzeOhneVorgabe", st.n)) to if (st.ok) s.gut else if (st.n > 0) s.warn else s.leise
                }
            }
            listenzeile(text(name(tz), GRAD_TEXT, s.tinte), text((if (fest && farbe == s.gut) "✓ " else "") + stand.ifEmpty { t(if (fest) "bestaetigt" else "plaetzeVoll") } + b.liftsIn(i).let { if (it.isEmpty()) "" else "\n" + t("liftBei", it.joinToString(", ")) }, GRAD_TEXT, farbe, true), if (fest) null else ({ w.waehleTanz(i) }))
        }
    }

    // --- Kreuze und Plätze ------------------------------------------------------------------------------
    /** Zahl der Paare und wie viele weiterkommen (WDSF 7.16), bei AJS davor der Heat und dann dessen Paare. */
    private fun angaben(r: Runde, i: Int, heat: String? = null, paare: List<Int> = r.startnummern): View {
        val n = paare.count { it !in r.taenze[i].ausgefallen }
        val zeile = text(listOfNotNull(
            heat, if (r.starter.isNotEmpty()) t("starter", n, texte.name(w.sprache, r.starter, r.starterEn)) else t("paare", n), if (r.taenze[i].solo) t("soloTanz") else null, if (r.kreuzvorgabe > 0) t("weiterkommen", r.kreuzvorgabe) else null,
        ).joinToString(", "), 0.95, s.leise)
        dazu(zeile)
        return zeile
    }
    private fun band(links: String, rechts: String): View = zeile(
        ueberschrift(text(links, GRAD_TEXT, s.tinte, true)) to LinearLayout.LayoutParams(0, WRAP, 1f), text(rechts, GRAD_KLEIN, s.tinte).apply { gravity = Gravity.END } to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) },
    ).apply { setPadding(0, s.e(0.35), 0, s.e(0.35)) }
    /** Feld im Raster: eckig, mit dünner Linie, die es mit den Nachbarn teilt. */
    private fun feld(groesse: Double, hoehe: Double) = Taste(context, s, 0.0, groesse, hoehe, true).apply { setPadding(0, 0, 0, 0); maxLines = 1 }
    private fun merktaste(r: Runde, nr: Int, hoehe: Double, rand: Int) = Taste(context, s, 0.0, 1.0, hoehe).apply {
        setOnClickListener { w.merke(nr) }
        faerbe(s.papier, rand, s.tinte)
        immer += { kreise = w.bogen(r).merkpunkte(w.tanz, nr); contentDescription = t("merkpunktTaste", nr, kreise) }
    }

    /** Formation: zurück zu den Punkten; darüber, wer punktgleich ist, solange Kreuze oder Plätze fehlen. */
    private fun punktzeile(r: Runde) {
        if (r.gebiete.isEmpty()) return
        val gleich = meldung(Satz("punkteGleich", ""), "warn")
        immer += {
            val b = w.bogen(r)
            val offen = Regeln.punktvorschlag(r, b).gleich
            val fertig = if (r.istPlaetze) Regeln.platzStand(r, b, w.tanz).ok else Regeln.kreuzStand(r, b, w.tanz).ok
            gleich.visibility = if (offen.isEmpty() || fertig) GONE else VISIBLE
            t(Satz("punkteGleich", offen.joinToString(", "))).let { if (gleich.text.toString() != it) gleich.text = it }
        }
        dazu(zeile(knopf(t("punkteAendern"), NORMAL) { w.aenderePunkte() } to LinearLayout.LayoutParams(WRAP, WRAP)), 0.5)
    }
    private fun punktsumme(r: Runde, nr: Int) = Regeln.punktsummen(r, w.bogen(r))[r.spalte(nr)].let { if (it < 0) "–" else "$it" }

    private fun nummerntext(r: Runde, nr: Int) = t("nr", nr) + if (r.gebiete.isEmpty()) "" else ", " + t("punkteSumme", punktsumme(r, nr))

    /** Je Gruppe ein Band, darunter die Felder: oben die Nummer (Kreuz), unten die Merkpunkte. WDSF 7.9: je Heat eine eigene Seite. */
    private fun kreuze(r: Runde) {
        val i = w.tanz
        val alle = Regeln.heats(r, i)
        val seiten = Regeln.seiten(r, i)
        val aus = r.taenze[i].ausgefallen
        val gross = weit && !quer
        fun an(nr: Int) = w.bogen(r).werte[i][r.spalte(nr)] == 1
        // Direkt zu jeder Gruppe, wenn jede ihre eigene Seite hat. Bei zweien genügen die Knöpfe im Fuß.
        if (seiten > 2) dazu(Raster(context, 0, s.e(2.8), s.e(0.3)).apply {
            contentDescription = t("gruppenwahl")
            for (n in 0 until seiten) addView(Taste(context, s, 0.44, 1.05, 2.8).apply { text = "${n + 1}"; contentDescription = t("gruppe", n + 1); waehle(n == w.heat); setOnClickListener { w.waehleHeat(n) } })
        }, 0.5)
        val hinweis = meldung(Satz("kreuzAusgefallen", ""), "warn")
        immer += {
            val x = Regeln.kreuzhinweise(r, w.bogen(r), i).joinToString("\n") { t(it) }
            hinweis.visibility = if (x.isEmpty()) GONE else VISIBLE
            if (hinweis.text.toString() != x) hinweis.text = x
        }
        alle.forEachIndexed { n, gruppe ->
            if (seiten > 1 && n != w.heat) return@forEachIndexed
            if (alle.size > 1) dazu(band(t("heatVon", n + 1, alle.size), t("paare", gruppe.count { it !in aus })), if (n > 0 && seiten == 1) 0.9 else 0.5)
            val probe = text("", if (gross) 2.0 else GRAD_GROSS, s.tinte, true)
            val raster = Raster(context, 0, maxOf(nummernbreite(r, probe, 0.0), s.e(if (gross) 6.0 else if (r.startnummern.size <= 24) 4.4 else 3.4)), -s.strich) // große Felder, solange es nicht ums Rollen geht
            for (nr in gruppe) {
                val fehlt = nr in aus
                val k = feld(if (gross) 2.0 else GRAD_GROSS, if (gross) 4.9 else 3.4).apply { text = "$nr"; maxLines = 2; eckzeichen = "✕"; setOnClickListener { w.kreuz(nr) } }
                if (fehlt) { k.paintFlags = k.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG; k.contentDescription = "$nr, ${t("ausgefallen")}" }
                else if (r.gebiete.isNotEmpty()) immer += { k.contentDescription = nummerntext(r, nr) }
                if (r.lift && !fehlt) immer += {
                    val lift = nr in w.bogen(r).liftsIn(i)
                    if (lift) k.beschrifte("$nr", t("lift")) else k.beschrifte("$nr")
                    k.contentDescription = if (lift) t("liftTaste", nr) else null
                }
                immer += { k.waehle(an(nr)); k.frei(!fehlt || an(nr)) } // ein schon gesetztes Kreuz darf weg und neu vergeben werden
                val kachel = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
                kachel.addView(k, LinearLayout.LayoutParams(MATCH, WRAP, 1f))
                fun darunter(v: View) = kachel.addView(v, LinearLayout.LayoutParams(MATCH, WRAP).apply { topMargin = -s.strich })
                if (r.gebiete.isNotEmpty() && !fehlt) darunter(mitte(text("", GRAD_TEXT, s.tinte, true)).apply { background = s.flaeche(s.papier, s.linie); setPadding(0, s.e(0.2), 0, s.e(0.2)); immer += { text = punktsumme(r, nr) } })
                if (r.merkpunkte && !fehlt) darunter(merktaste(r, nr, if (gross) 3.0 else 2.5, s.linie))
                raster.addView(kachel)
            }
            dazu(raster, if (alle.size > 1) 0.0 else 0.5) // ohne Band braucht das Raster Abstand nach oben
        }
        if (r.merkpunkte) leise(t(if (r.merkKreuze) "merkpunkteKreuze" else "merkpunkte"))
        if (r.paarMelden) dazu(zeile(knopf(t("paarFehlt"), NORMAL) { w.paarFehlt() } to LinearLayout.LayoutParams(WRAP, WRAP)), 0.5)
        navigation(r, zaehlleiste(r, i), seiten)
    }

    /** Groß, wie viele gesetzt sind, rechts was fehlt; darunter, wie viele vorgemerkt sind (noch ohne Kreuz). Mit [Runde.merkKreuze] kreuzt ein Tipp darauf sie an. */
    private fun zaehlleiste(r: Runde, i: Int): View {
        fun stand() = Regeln.kreuzStand(r, w.bogen(r), i)
        val v = r.kreuzvorgabe
        val gesetzt = text("", GRAD_TEXT, s.tinte)
        val fehlt = text("", GRAD_TEXT, s.tinte, true)
        immer += {
            val st = stand()
            val x = if (v > 0) t("kreuze", st.n, st.v) else t("kreuzeOhneVorgabe", st.n)
            if (gesetzt.text.toString() != x) gesetzt.text = SpannableString(x).apply { // die Zahlen groß, das Wort dahinter klein
                val bis = if (x.last().isDigit()) length else x.lastIndexOf(' ')
                setSpan(RelativeSizeSpan((if (quer || breit * dp < 17 * s.em) 1.2f else GRAD_GROSS.toFloat()) / GRAD_TEXT.toFloat()), 0, bis, 0)
                setSpan(StyleSpan(Typeface.BOLD), 0, bis, 0)
            }
            fehlt.text = if (v <= 0) "" else if (st.ok) "✓" else "${kotlin.math.abs(st.v - st.n)} ${t(if (st.zuViele) "zuViel" else "zuWenig")}"
            fehlt.setTextColor(if (st.ok) s.gut else if (st.zuViele) s.fehler else if (st.n > 0) s.warn else s.leise)
        }
        val leiste = spalte(zeile(gesetzt to LinearLayout.LayoutParams(0, WRAP, 1f), fehlt to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.r(1.0) }))
        if (r.merkpunkte) leiste.addView(LinearLayout(context).apply {
            gravity = Gravity.CENTER_VERTICAL
            for (m in 1..Bogen.MERK_MAX) {
                if (r.merkKreuze) {
                    addView(Taste(context, s, 0.44, 1.05, 2.5).apply {
                        kreise = m
                        setPadding(s.e(KREISBREITE), 0, s.e(0.4), 0)
                        faerbe(s.papier, s.linie, s.tinte)
                        setOnClickListener { w.merkKreuze(m) }
                        immer += { val n = Regeln.vorgemerkt(r, w.bogen(r), i, m).size; beschrifte("$n"); contentDescription = t("merkKreuzeTaste", m, n); frei(n > 0) }
                    }, LinearLayout.LayoutParams(0, WRAP, 1f).apply { topMargin = s.r(0.5); if (m > 1) leftMargin = s.r(1.0) })
                    continue
                }
                val zahl = text("", GRAD_KLEIN, s.tinte, true)
                immer += { zahl.text = "${Regeln.vorgemerkt(r, w.bogen(r), i, m).size}" }
                addView(Kreise(context, s, m), LinearLayout.LayoutParams(s.e(2.3), WRAP))
                addView(zahl, LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.r(0.5); rightMargin = s.r(2.0) })
            }
        })
        return leiste.apply { accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE; setPadding(s.r(2.0), s.r(1.0), s.r(2.0), 0) }
    }

    /** Je Paar eine Zeile. Vergebene Plätze verschwinden bei den anderen, neben dem eigenen bleibt die Zeile leer; ein Tipp auf den gewählten gibt ihn frei. */
    private fun plaetze(r: Runde) {
        val i = w.tanz
        val aus = r.taenze[i].ausgefallen
        val lifts = w.bogen(r).liftsIn(i)
        fun stand() = Regeln.platzStand(r, w.bogen(r), i)
        val auswahl = stand().auswahl
        val letzter = stand().letzter
        val gross = weit && !quer
        dazu(linie(), 0.5)
        for (nr in r.startnummern.sorted()) {
            val nummer = mitte(text("$nr", if (gross) 2.0 else GRAD_GROSS, s.tinte, true))
            val links = spalte(nummer).apply { gravity = Gravity.CENTER_VERTICAL }
            val breite = nummernbreite(r, nummer, if (gross) 5.0 else 3.2)
            val zeile = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL; minimumHeight = s.e(3.5) }
            zeile.addView(links, LinearLayout.LayoutParams(breite, WRAP))
            if (nr in aus) {
                nummer.paintFlags = nummer.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
                nummer.setTextColor(s.leise)
                zeile.addView(text(t("ausgefallen"), GRAD_TEXT, s.leise))
                dazu(zeile)
                dazu(linie())
                continue
            }
            if (w.liftAn) {
                zeile.addView(feld(GRAD_TEXT, 3.6).apply { text = t("lift"); contentDescription = t("liftTaste", nr); waehle(nr in lifts); setOnClickListener { w.lift(nr) } }, LinearLayout.LayoutParams(0, WRAP, 1f))
                dazu(zeile)
                (zeile.layoutParams as LinearLayout.LayoutParams).topMargin = -s.strich
                continue
            }
            if (nr in lifts) {
                zeile.addView(text(t("liftZeile"), GRAD_TEXT, s.tinte, true))
                dazu(zeile)
                dazu(linie())
                continue
            }
            if (r.gebiete.isNotEmpty()) links.addView(mitte(text("", GRAD_KLEIN, s.leise, true)).apply { immer += { text = punktsumme(r, nr); contentDescription = t("punkteSumme", text) } })
            if (r.merkpunkte) links.addView(merktaste(r, nr, 1.8, Color.TRANSPARENT), LinearLayout.LayoutParams(MATCH, WRAP))
            // Bis 8 Plätze in einer Zeile, sonst zwei gleich lange Zeilen.
            val knoepfe = Raster(context, if (auswahl.size <= 8) auswahl.size else (auswahl.size + 1) / 2, 0, -s.strich)
            fun eigener() = w.bogen(r).werte[i][r.spalte(nr)].let { if (it in auswahl) it else 0 } // den Platz gibt es seit einem Ausfall nicht mehr
            for (p in auswahl) {
                val k = feld(1.4, 3.6).apply { contentDescription = t("nrPlatz", nr, p); setOnClickListener { w.platz(nr, p) } }
                immer += {
                    val an = eigener() == p
                    // Den letzten Platz können sich mehrere teilen, wenn sie abgebrochen haben, auch mit einem Lift.
                    val vergeben = !(r.mehrereLetzte && p == letzter) && r.startnummern.any { it !in aus && w.bogen(r).werte[i][r.spalte(it)] == p }
                    val frei = an || (eigener() == 0 && !vergeben)
                    k.beschrifte(if (frei) "$p" else "")
                    if (an && p in stand().doppelt) k.faerbe(s.fehler, s.fehler, s.papier, true) else k.waehle(an)
                    k.frei(frei)
                }
                knoepfe.addView(k)
            }
            immer += { nummer.setTextColor(if (eigener() in stand().doppelt) s.fehler else s.tinte) }
            zeile.addView(knoepfe, LinearLayout.LayoutParams(0, MATCH, 1f)) // so hoch wie Nummer und Kreise
            dazu(zeile)
            (zeile.layoutParams as LinearLayout.LayoutParams).topMargin = -s.strich
        }
        dazu(linie())
        (inhalt.getChildAt(inhalt.childCount - 1).layoutParams as LinearLayout.LayoutParams).topMargin = -s.strich // auch unten nur eine Linie
        if (r.merkpunkte) leise(t("merkpunkte"))
        val zaehler = zaehler {
            val st = stand()
            Zaehler(t(st.aussage), if (st.letzte > 0) s.warn else if (st.ok) s.gut else if (st.doppelt.isNotEmpty()) s.fehler else s.tinte, if (st.doppelt.isNotEmpty()) st.doppelt.joinToString(", ") { t("platzDoppelt", it) }
                else if (st.vergeben == st.n) st.fehlt.joinToString(", ") { t("platzFehlt", it) } else "") // sonst „5 von 5“ und doch gesperrt
        }
        zaehler.setPadding(s.r(2.0), s.r(1.0), s.r(2.0), 0)
        navigation(r, zaehler, 1)
    }

    /** So breit wie die längste Startnummer der Runde: Nummern brechen nie um und stehen untereinander. */
    private fun nummernbreite(r: Runde, v: TextView, mindest: Double): Int {
        v.maxLines = 1
        return maxOf(s.e(mindest), r.startnummern.maxOf { v.paint.measureText("$it").toInt() } + s.e(0.5))
    }

    private class Zaehler(val text: String, val farbe: Int, val klein: String)
    private fun zaehler(stand: () -> Zaehler): View {
        val gross = text("", GRAD_TEXT, s.tinte, true)
        val klein = text("", GRAD_KLEIN, s.leise)
        gross.accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE
        immer += {
            val z = stand()
            if (gross.text.toString() != z.text) gross.text = z.text
            gross.setTextColor(z.farbe)
            klein.text = z.klein
            klein.visibility = if (z.klein.isEmpty()) GONE else VISIBLE
        }
        return spalte(gross, klein)
    }

    /** Links zurück, rechts weiter: innerhalb des Tanzes frei, aus ihm heraus nur über „Tanz bestätigen“. Darunter steht, wohin es danach geht. */
    private fun navigation(r: Runde, leiste: View, seiten: Int) {
        val zurueck = if (w.heat > 0 && seiten > 1) knopf("‹ " + t("gruppe", w.heat), TEXT) { w.waehleHeat(w.heat - 1) } else knopf("‹ " + t("zumStart"), TEXT) { w.zeigeStart() }
        val weiter = if (w.heat < seiten - 1) knopf(t("gruppe", w.heat + 2) + " ›", HAUPT) { w.waehleHeat(w.heat + 1) } else knopf("", HAUPT) { w.bestaetige() }.also { k ->
            val b = w.bogen(r)
            val ziel = r.taenze.indices.drop(1).map { (w.tanz + it) % r.taenze.size }.firstOrNull { !Regeln.istFest(r, b, it) }
            k.kleiner = 0.82f
            k.beschrifte(t("tanzBestaetigen"), (if (ziel == null) t("abschluss") else name(r.taenze[ziel])) + " ›")
            k.contentDescription = t("tanzBestaetigen")
            immer += { k.frei(w.kannBestaetigen) }
        }
        // „L“ bleibt in der Fußzeile, auch bei vielen Gruppen. Nach dem Tipp darauf wird das nächste angetippte Paar damit gewertet.
        val l = if (!r.lift) null else knopf("L", NORMAL) { w.liftWerten() }.apply {
            setPadding(0, 0, 0, 0)
            contentDescription = t("liftWerten")
            if (w.liftAn) faerbe(s.marke, s.marke, s.aufMarke, true)
        }
        fussknoepfe(zurueck, weiter, if (w.liftAn) spalte(text(t("liftHinweis"), GRAD_TEXT, s.tinte, true)).apply { setPadding(s.r(2.0), s.r(1.0), s.r(2.0), 0); accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE } else leiste, l)
    }

    /** Handy quer: [darueber] steht links neben den Knöpfen, sonst darüber. */
    private fun fussknoepfe(links: View?, rechts: View, darueber: View? = null, dazwischen: View? = null) {
        val knoepfe = LinearLayout(context).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding(s.r(if (links is Taste) 1.0 else 2.0), s.r(if (quer) 0.5 else 1.0), s.r(2.0), s.r(if (quer) 0.5 else 1.0))
            // Ein Zähler links bricht um, statt den Knopf aus dem Bild zu schieben.
            val zaehlt = links != null && links !is Taste
            links?.minimumWidth = s.e(4.0)
            if (links != null) addView(links, LinearLayout.LayoutParams(if (zaehlt) 0 else WRAP, WRAP, if (zaehlt) 1f else 0f))
            if (dazwischen != null) addView(dazwischen, LinearLayout.LayoutParams(s.e(3.4), WRAP).apply { leftMargin = s.r(0.5) })
            addView(rechts, LinearLayout.LayoutParams(if (zaehlt) WRAP else 0, WRAP, if (zaehlt) 0f else 1f).apply { if (links != null) leftMargin = s.r(1.0) })
            rechts.minimumWidth = s.e(if (weit && !quer) 16.0 else 9.0)
        }
        if (quer && darueber != null) fuss.addView(zeile(darueber to LinearLayout.LayoutParams(0, WRAP, 1.1f), knoepfe to LinearLayout.LayoutParams(0, WRAP, 1f)), LinearLayout.LayoutParams(MATCH, WRAP))
        else {
            if (darueber != null) fuss.addView(darueber, LinearLayout.LayoutParams(MATCH, WRAP))
            fuss.addView(knoepfe, LinearLayout.LayoutParams(MATCH, WRAP))
        }
    }

    // --- Punkte je Wertungsgebiet (Formation) ----------------------------------------------------------------
    /** Spalten sind die Startnummern in Startfolge, Zeilen die Wertungsgebiete, unten die Summe. */
    private fun punkte(r: Runde) {
        val aus = r.taenze[0].ausgefallen
        angaben(r, 0)
        val gross = weit && !quer
        val erste = s.e(2.6)
        val platz = minOf(width, s.e(56.0)) - inhalt.paddingLeft - inhalt.paddingRight
        val breite = maxOf(nummernbreite(r, text("", if (gross) 1.3 else 0.95, s.tinte, true), 0.0) - s.e(0.3), (platz - erste) / r.folge.size + s.strich)
        val seitlich = HorizontalScrollView(context).apply { isScrollbarFadingEnabled = false }
        fun zelle(x: String, groesse: Double, hoehe: Double, grund: Int) = mitte(text(x, groesse, s.tinte, true)).apply { background = s.flaeche(grund, s.linie); height = s.e(hoehe); maxLines = 1 }
        fun reihe(kopf: View, zellen: List<View>) = LinearLayout(context).apply {
            addView(kopf, LinearLayout.LayoutParams(erste, WRAP))
            zellen.forEach { addView(it, LinearLayout.LayoutParams(breite, WRAP).apply { leftMargin = -s.strich }) }
        }
        val tafel = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        fun dran(v: View) = tafel.addView(v, LinearLayout.LayoutParams(WRAP, WRAP).apply { if (tafel.childCount > 0) topMargin = -s.strich })
        dran(reihe(zelle("", 1.0, 2.4, s.papier), r.folge.map { nr -> zelle("$nr", if (gross) 1.3 else 0.95, 2.4, s.papier).apply {
            if (nr in aus) { paintFlags = paintFlags or Paint.STRIKE_THRU_TEXT_FLAG; setTextColor(s.leise) }
            else immer += { val an = w.punktfeld?.nr == nr; background = s.flaeche(if (an) s.marke else s.papier, s.linie); setTextColor(if (an) s.aufMarke else s.tinte) }
        } }))
        r.gebiete.forEachIndexed { i, g ->
            dran(reihe(zelle(g.kuerzel, 1.0, if (quer) 2.8 else 3.5, s.band), r.folge.map { nr ->
                if (nr in aus) zelle("", 1.0, if (quer) 2.8 else 3.5, s.gesperrt)
                else feld(1.35, if (quer) 2.8 else 3.5).also { k ->
                    val f = Punktfeld(nr, i)
                    var war = false
                    k.setOnClickListener { w.waehlePunktfeld(f) }
                    immer += {
                        val v = Regeln.punkteVon(r, w.bogen(r))[i][r.spalte(nr)]
                        val an = w.punktfeld == f
                        k.beschrifte(if (v < 0) "" else "$v")
                        k.contentDescription = "${t("nr", nr)}, ${g.kuerzel}: ${if (v < 0) "–" else "$v"}"
                        k.faerbe(if (an) s.marke else s.papier, s.linie, if (an) s.aufMarke else s.akzent, an)
                        if (an && !war) k.post { // das gewählte Feld muss zu sehen sein
                            if (k.isAttachedToWindow && (k.left < seitlich.scrollX || k.right > seitlich.scrollX + seitlich.width)) seitlich.smoothScrollTo(maxOf(0, k.left - erste), 0)
                        }
                        war = an
                    }
                }
            }))
        }
        dran(reihe(zelle("Σ", 1.1, 2.4, s.band), r.folge.map { nr -> zelle("", 1.1, 2.4, s.band).apply { if (nr in aus) contentDescription = t("ausgefallen") else immer += { text = punktsumme(r, nr); contentDescription = t("punkteSumme", text) } } }))
        dazu(seitlich.apply { addView(tafel) }, 0.4)
        for (g in r.gebiete) dazu(zeile(
            text(g.kuerzel, GRAD_TEXT, s.tinte, true) to LinearLayout.LayoutParams(s.e(2.6), WRAP), text(g.name, GRAD_TEXT, s.leise) to LinearLayout.LayoutParams(WRAP, WRAP),
            text(if (g.nullErlaubt) t("punkteLift") else "", GRAD_TEXT, s.tinte, true) to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.8) },
        ), 0.35)

        // Ein Tipp je Wert; die 0 (Lift) gibt es nur, wo sie erlaubt ist.
        val von = if (r.gebiete.any { it.nullErlaubt }) 0 else 1
        val tasten = r.punkteMax - von + 1
        val tastatur = Raster(context, if (weit || quer) tasten else (tasten + 1) / 2, 0, -s.strich)
        for (x in von..r.punkteMax) tastatur.addView(feld(if (quer) 1.1 else 1.3, if (quer) 2.3 else 2.8).apply {
            text = "$x"
            contentDescription = t("punkteTaste", x)
            setOnClickListener { w.punkte(x) }
            immer += {
                val f = w.punktfeld
                val an = f != null && Regeln.punkteVon(r, w.bogen(r))[f.gebiet][r.spalte(f.nr)] == x
                waehle(an)
                frei(f != null && (x > 0 || r.gebiete[f.gebiet].nullErlaubt))
            }
        })
        val wohin = text("", GRAD_TEXT, s.tinte, true)
        val offen = text("", GRAD_TEXT, s.tinte, true)
        immer += {
            wohin.text = w.punktfeld?.let { "${t("nr", it.nr)}, ${r.gebiete[it.gebiet].kuerzel}" }.orEmpty()
            Regeln.punkteOffen(r, w.bogen(r)).size.let { offen.text = if (it > 0) t("punkteFehlend", it) else "✓"; offen.setTextColor(if (it > 0) s.tinte else s.gut) }
        }
        val eingabe = spalte(zeile(wohin to LinearLayout.LayoutParams(0, WRAP, 1f), offen to LinearLayout.LayoutParams(WRAP, WRAP)), tastatur).apply {
            (tastatur.layoutParams as LinearLayout.LayoutParams).topMargin = s.e(0.25)
            setPadding(s.e(0.6), s.e(0.35), s.e(0.6), s.e(0.1))
        }
        val weiter = knopf(t(if (r.istPlaetze) "punkteWeiterPlaetze" else "punkteWeiterKreuze"), HAUPT) { w.punkteWeiter() }
        immer += { weiter.frei(w.punkteFertig) }
        fussknoepfe(knopf("‹ " + t("zumStart"), TEXT) { w.zeigeStart() }, weiter, eingabe)
    }

    // --- Absolute Wertung ----------------------------------------------------------------------------------
    private fun zahl(v: Int) = if (v < 0) "–" else if (w.gezeigteRunde?.ajs?.skating == true) t(Regeln.zehntel(v)) else "${v / 100}${t("komma")}${"${v % 100}".padStart(2, '0')}"
    private fun komponente(a: AjsVorgabe, i: Int) = a.komponenten.getOrNull(i)?.joinToString(" + ") { it.kuerzel }?.ifEmpty { null } ?: t("ajsWert")
    private fun ajsWert(r: Runde, f: AjsFeld) = w.bogen(r).ajsZeile(f.k)[r.spalte(f.nr)]

    /** „7,–“, solange nach der ganzen Zahl der Bruchteil fehlt. */
    private fun ajsText(r: Runde, f: AjsFeld): String = ajsWert(r, f).let { v -> if (v < 0 && w.ajsGanze(f) >= 0) "${w.ajsGanze(f)}${t("komma")}–" else zahl(v) }

    /** Links die Felder, rechts die Säule für das gewählte. Quer auf dem Tablet und im Solotanz hat jedes Feld seine eigene Säule. */
    private fun ajs(r: Runde) {
        val a = r.ajs ?: return
        val alle = Regeln.heats(r, 0)
        val heat = alle[w.heat]
        val aus = r.taenze[0].ausgefallen
        val anzahl = a.spalten
        val felder = heat.filter { it !in aus }.flatMap { nr -> List(anzahl) { AjsFeld(nr, it) } }
        val nebeneinander = breit >= 900 && hoch >= 560 && felder.size * (if (a.skating) 104 else 76) + 300 <= breit // Zehntel brauchen zwei Tastenreihen je Feld

        // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
        val baender = List(anzahl) { i ->
            val namen = a.komponenten.getOrNull(i).orEmpty().joinToString(" + ") { it.name }.trim().takeIf { it.isNotEmpty() && it != "+" && !quer }
            val zeilen = mutableListOf<View>(text(komponente(a, i), GRAD_TEXT, s.tinte, true))
            if (namen != null && anzahl <= 2 && (hoch >= 760 || nebeneinander)) zeilen += text(namen, GRAD_KLEIN, s.tinte)
            if (a.nurPraesentation && i == anzahl - 1) zeilen += text(t("nurPraesentation"), GRAD_KLEIN, s.tinte, true)
            spalte(*zeilen.toTypedArray()).apply { setBackgroundColor(s.band); setPadding(s.e(0.6), s.e(0.3), s.e(0.6), s.e(0.3)) }
        }
        dazu(Raster(context, if (nebeneinander) 1 else anzahl, 0, s.e(0.3)).apply { baender.forEach { addView(it) } })
        val uhr = uhr()
        val paare = if (a.solo) text(t("soloVon", heat[0], w.heat + 1, alle.size), 0.95, s.leise).also { dazu(it) }
        else angaben(r, 0, if (alle.size > 1) t("heatVon", w.heat + 1, alle.size) else null, heat)
        // Handy quer teilen sich Zahl der Paare und Restzeit eine Zeile, sonst ist die Säule unten abgeschnitten.
        if (quer) {
            inhalt.removeView(paare)
            dazu(zeile(paare to LinearLayout.LayoutParams(0, WRAP, 1f), uhr to LinearLayout.LayoutParams(0, WRAP, 1f)))
        } else dazu(uhr)
        if (a.skating) {
            verlauf(r, a, alle)
            for (f in Regeln.ajsAusreisser(r, w.bogen(r))) if (f.nr in heat) meldung(Satz("ausreisser", f.nr, Regeln.zehntel(ajsWert(r, f))), "warn")
        }

        val stand = zaehler { Regeln.ajsOffen(r, w.bogen(r), heat).size.let { if (it > 0) Zaehler(t("ajsFehlend", it), s.tinte, "") else Zaehler("✓", s.gut, "") } }
        // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
        val ok = knopf("", HAUPT) { w.bestaetige() }
        immer += { ok.beschrifte(if (w.geoeffnet) t("uebernehmenWert") else if (w.gleichSenden) t("bestaetigenAbsenden") else if (a.solo) t("soloBestaetigen", heat[0]) else t("heatBestaetigen")); ok.frei(w.kannBestaetigen) }
        val rand = inhalt.paddingLeft

        if (nebeneinander) {
            for (nr in heat) if (nr in aus) leise("${t("nr", nr)}: ${t("ausgefallen")}")
            inhalt.addView(View(context), LinearLayout.LayoutParams(MATCH, 0, 1f))
            dazu(stand)
            dazu(ok, 0.5)
            inhalt.setPadding(rand, s.e(0.5), rand, s.e(0.5))
            val saeulen = LinearLayout(context).apply { setPadding(0, s.e(0.5), rand, s.e(0.5)) }
            felder.forEachIndexed { i, f -> saeulen.addView(saeule(r, a, true) { f }, LinearLayout.LayoutParams(0, MATCH, 1f).apply { if (i > 0) leftMargin = s.e(0.35) }) }
            aussen.addView(LinearLayout(context).apply {
                addView(inhalt, LinearLayout.LayoutParams(s.e(15.0), MATCH))
                addView(saeulen, LinearLayout.LayoutParams(0, MATCH, 1f))
            }, LinearLayout.LayoutParams(MATCH, 0, 1f))
            return
        }

        inhalt.setPadding(rand, s.e(if (quer) 0.25 else 0.5), rand, s.e(0.3))
        aussen.addView(begrenze(inhalt), LinearLayout.LayoutParams(MATCH, WRAP))
        if (a.solo && ((anzahl <= 2 && !a.skating) || breit >= anzahl * 150)) { // einer nach dem anderen: beide Werte nebeneinander, ohne Auswahl
            aussen.addView(begrenze(LinearLayout(context).apply {
                setPadding(rand, 0, rand, s.e(if (quer) 0.2 else 0.4))
                felder.forEachIndexed { i, f -> addView(saeule(r, a, true) { f }, LinearLayout.LayoutParams(0, MATCH, 1f).apply { if (i > 0) leftMargin = s.e(0.6) }) }
            }, MATCH), LinearLayout.LayoutParams(MATCH, 0, 1f))
            fussknoepfe(stand.apply { setPadding(s.e(0.4), 0, 0, 0) }, ok)
            return
        }
        val gross = weit && !quer
        val untereinander = anzahl > 2 // vier Werte passen nur untereinander, dafür tanzt das Paar allein
        val liste = Raster(context, if (untereinander) 1 else 0, maxOf(nummernbreite(r, text("", 1.5, s.tinte, true), 0.0), s.e((if (gross) 6.0 else 4.0) * anzahl)), -s.strich)
        for (nr in heat) {
            val nummer = mitte(text("$nr", 1.5, s.tinte, true)).apply { background = s.flaeche(s.papier, s.linie); setPadding(0, s.e(0.15), 0, s.e(0.15)) }
            val kachel = spalte(nummer)
            fun darunter(v: View) = kachel.addView(v, LinearLayout.LayoutParams(MATCH, WRAP).apply { topMargin = -s.strich })
            if (nr in aus) {
                nummer.paintFlags = nummer.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
                nummer.setTextColor(s.leise)
                nummer.background = s.flaeche(s.gesperrt, s.linie)
                darunter(mitte(text(t("ausgefallen"), GRAD_KLEIN, s.leise)).apply { background = s.flaeche(s.gesperrt, s.linie); height = s.e(2.8); maxLines = 1 })
            } else {
                nummer.setOnClickListener { w.waehleFeld(AjsFeld(nr)) }
                nummer.importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
                immer += { val an = w.feld?.nr == nr; nummer.background = s.flaeche(if (an) s.marke else s.papier, s.linie); nummer.setTextColor(if (an) s.aufMarke else s.tinte) }
                darunter(Raster(context, if (untereinander) 1 else anzahl, 0, -s.strich).apply {
                    for (i in 0 until anzahl) {
                        val f = AjsFeld(nr, i)
                        val k = feld(1.25, if (gross) 3.6 else 2.8).apply { setOnClickListener { w.waehleFeld(f) } }
                        var war = false
                        immer += {
                            val v = ajsWert(r, f)
                            val an = w.feld == f
                            if (anzahl > 1) k.beschrifte(ajsText(r, f), komponente(a, i)) else k.beschrifte(ajsText(r, f))
                            k.contentDescription = "${t("nr", nr)}, ${komponente(a, i)}: ${ajsText(r, f)}"
                            k.faerbe(if (an) s.marke else s.papier, s.linie, if (an) s.aufMarke else if (v < 0) s.leise else s.akzent, an)
                            if (an && !war) k.post { rolle?.zeige(kachel) } // das gewählte Feld darf nicht verdeckt sein
                            war = an
                        }
                        addView(k)
                    }
                })
            }
            liste.addView(kachel)
        }
        val links = ScrollView(context).apply { addView(liste) }
        rolle = links
        aussen.addView(begrenze(LinearLayout(context).apply {
            setPadding(rand, 0, rand, s.e(if (quer) 0.2 else 0.4))
            addView(links, LinearLayout.LayoutParams(0, MATCH, 1f))
            addView(saeule(r, a, false) { w.feld }, LinearLayout.LayoutParams(s.e(if (quer) 13.0 else if (gross) 11.0 else 8.2), MATCH).apply { leftMargin = s.e(0.6) })
        }, MATCH), LinearLayout.LayoutParams(MATCH, 0, 1f))
        fussknoepfe(stand.apply { setPadding(s.e(0.4), 0, 0, 0) }, ok)
    }

    /** AJS 24: die schon bestätigten Auftritte oder Heats, zum Ändern antippen. */
    private fun verlauf(r: Runde, a: AjsVorgabe, alle: List<List<Int>>) {
        val b = w.bogen(r)
        val da = alle.indices.filter { h -> h != w.heat && !Regeln.ajsHeatOffen(r, b, alle[h]) && alle[h].any { it !in r.taenze[0].ausgefallen } }
        if (da.isEmpty()) return
        val reihe = LinearLayout(context)
        for (h in da) reihe.addView(Taste(context, s, 0.44, 1.0, if (quer) 2.2 else 2.8).apply {
            kleiner = 0.7f
            if (a.solo) alle[h][0].let { nr -> beschrifte(t("nr", nr), List(a.spalten) { zahl(ajsWert(r, AjsFeld(nr, it))) }.joinToString("  ")) } else text = t("gruppe", h + 1)
            setPadding(s.e(0.6), 0, s.e(0.6), 0)
            faerbe(s.papier, s.linie, s.tinte)
            setOnClickListener { w.oeffneHeat(h) }
        }, LinearLayout.LayoutParams(WRAP, WRAP).apply { rightMargin = s.e(0.4) })
        dazu(android.widget.HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(reihe) }, 0.3)
    }

    private fun uhr(): View {
        val uhrText = text("", GRAD_TEXT, s.tinte)
        val uhrZeit = text("", if (quer) 1.3 else 1.7, s.tinte, true)
        val uhr = zeile(uhrText to LinearLayout.LayoutParams(0, WRAP, 1f), uhrZeit to LinearLayout.LayoutParams(WRAP, WRAP)).apply { setPadding(s.e(0.6), 0, s.e(0.6), 0) }
        var rot: Boolean? = null
        zeiten += {
            val u = w.uhr
            uhr.visibility = if (u == null) GONE else VISIBLE
            if (u != null) {
                if (rot != u.rot) {
                    rot = u.rot
                    uhr.setBackgroundColor(if (u.rot) s.alarm else Color.TRANSPARENT)
                    for (x in listOf(uhrText, uhrZeit)) x.setTextColor(if (u.rot) Color.WHITE else s.tinte)
                }
                uhrText.text = t(if (u.bestaetigen) "jetztBestaetigen" else "restzeit")
                uhrZeit.text = u.text
            }
        }
        return uhr
    }

    private fun ScrollView.zeige(k: View) {
        if (!k.isAttachedToWindow) return // die Ansicht hat inzwischen gewechselt
        val o = android.graphics.Rect()
        k.getDrawingRect(o)
        offsetDescendantRectToMyCoords(k, o)
        if (o.top < scrollY || o.bottom > scrollY + height) smoothScrollTo(0, if (o.top < scrollY) o.top else o.bottom - height)
    }

    /** Die Werte eines Felds, oben der höchste. Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil; der springt zum nächsten offenen Feld. */
    private fun saeule(r: Runde, a: AjsVorgabe, eigene: Boolean, feld: () -> AjsFeld?): View {
        // Im Finale der AJS 24 gibt es jeden Wert nur einmal: Die Taste ist gesperrt und nennt, wer ihn hat.
        fun belegt(wert: Int) = feld()?.let { Regeln.ajsBelegt(r, w.bogen(r), it, wert) } ?: 0
        fun wert() = feld()?.let { ajsWert(r, it) } ?: -1
        fun ganze() = feld()?.let { w.ajsGanze(it) } ?: -1
        fun setze(tu: () -> Unit) { feld()?.let { if (eigene) w.waehleFeld(it); tu() } }
        fun taste(aufschrift: String, rest: Boolean, ziel: () -> Int, an: () -> Boolean, geht: () -> Boolean = { true }, vergeben: () -> Int = { 0 }, tu: () -> Unit) = feld(if (eigene) 1.1 else 1.2, 0.0).apply {
            text = aufschrift
            setOnClickListener { tu() }
            immer += {
                val wer = vergeben()
                contentDescription = (if (eigene) t("nr", feld()!!.nr) + ", " else "") + if (wer > 0) t("wertVergeben", zahl(ziel()), wer) else t("ajsTaste", zahl(ziel()))
                if (wer > 0) beschrifte(aufschrift, t("nr", wer)) else beschrifte(aufschrift)
                if (an()) waehle(true) else faerbe(if (rest) s.band else s.papier, s.linie, s.tinte)
                frei(geht() && wer == 0 && ziel() in a.min..a.max)
            }
        }
        /** Füllt die Höhe mit gleich hohen Zeilen. */
        fun fuelle(tasten: List<View>, spalten: Int) = Raster(context, spalten, 0, -s.strich).apply { tasten.forEach { addView(it) } }
        val saeule = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        val einzeilig = quer && eigene && a.skating // Solotanz auf dem Handy quer: sonst stünde nirgends, welche Säule was wertet
        if (!quer || einzeilig) {
            val nummer = mitte(text("", if (einzeilig) 1.0 else if (eigene) 1.2 else 1.35, s.tinte, true)).apply { setPadding(0, s.e(if (einzeilig) 0.0 else 0.2), 0, s.e(if (einzeilig) 0.0 else 0.2)); maxLines = if (einzeilig) 1 else 2 }
            immer += {
                val f = feld()
                val x = f?.nr?.toString().orEmpty() + if (f != null && a.spalten > 1) (if (einzeilig) "  " else "\n") + "${komponente(a, f.k)}  ${ajsText(r, f)}" else ""
                nummer.text = SpannableString(x).apply { f?.takeIf { !einzeilig }?.let { setSpan(RelativeSizeSpan(0.65f), "${it.nr}".length, length, 0) } }
                val fertig = eigene && wert() >= 0
                nummer.background = s.flaeche(if (!eigene) s.marke else if (fertig) s.akzent else s.band, s.linie)
                nummer.setTextColor(if (!eigene) s.aufMarke else if (fertig) s.aufAkzent else s.tinte)
            }
            saeule.addView(nummer, LinearLayout.LayoutParams(MATCH, WRAP))
        }
        fun dazu(v: View, gewicht: Float) = saeule.addView(v, LinearLayout.LayoutParams(MATCH, 0, gewicht).apply { if (saeule.childCount > 0) topMargin = -s.strich })
        val teile = Regeln.ajsTeile(a)
        if (teile.isEmpty()) { // ungewöhnliches Raster: jeden Wert einzeln
            val werte = (a.min..a.max step maxOf(1, a.schritt)).reversed().map { v -> taste(zahl(v), false, { v }, { v == wert() }) { setze { w.ajs(v) } }.apply { minHeight = s.e(2.6); minimumHeight = s.e(2.6) } }
            dazu(ScrollView(context).apply { addView(Raster(context, 1, 0, -s.strich).apply { werte.forEach { addView(it) } }) }, 1f)
            return saeule
        }
        val ganze = (a.max / 100 downTo (a.min + 99) / 100).map { z -> taste("$z", false, { z * 100 }, { ganze() == z }, vergeben = { teile.filter { z * 100 + it in a.min..a.max }.map { belegt(z * 100 + it) }.let { if (it.all { x -> x > 0 }) it.first() else 0 } }) { setze { w.ajsTippeGanze(z) } } }
        val rest = teile.reversed().map { teil ->
            taste(t("komma") + if (a.skating) "${teil / 10}" else "$teil".padStart(2, '0'), true, { maxOf(0, ganze()) * 100 + teil }, { wert() >= 0 && wert() % 100 == teil }, { ganze() >= 0 }, { if (ganze() < 0) 0 else belegt(ganze() * 100 + teil) }) { setze { w.ajsTippeTeil(teil) } }
        }
        if (eigene && !a.solo && !a.skating) { dazu(fuelle(ganze, 1), ganze.size.toFloat()); dazu(fuelle(rest, 1), rest.size.toFloat()) }
        else dazu(LinearLayout(context).apply {
            val spalten = if (hoch < 700) 2 else 1 // sonst sind zehn Tasten übereinander zu flach
            addView(fuelle(ganze, spalten), LinearLayout.LayoutParams(0, MATCH, spalten.toFloat()))
            val restspalten = if (a.skating) spalten else 1 // zehn Zehntel, so hoch wie die ganzen Zahlen
            addView(fuelle(rest, restspalten), LinearLayout.LayoutParams(0, MATCH, restspalten.toFloat()).apply { leftMargin = -s.strich })
        }, 1f)
        return saeule
    }

    // --- Übersicht und Unterschrift -----------------------------------------------------------------------------
    /** Alles ist bestätigt: nur noch unterschreiben und absenden. */
    private fun uebersicht(r: Runde) {
        gross(t("uebersicht"))
        dazu(haarlinie(), 0.6)
        tanzliste(r)
        r.ajs?.takeIf { it.skating }?.let { ajsAbschluss(r, it) }
        if (r.unterschrift) {
            dazu(zeile(
                ueberschrift(text(t("unterschrift") + w.wr?.let { ", ${it.name}" }.orEmpty(), GRAD_TEXT, s.tinte, true)) to LinearLayout.LayoutParams(0, WRAP, 1f),
                knopf(t("unterschriftNeu"), TEXT) { w.unterschreibe(emptyList()) } to LinearLayout.LayoutParams(WRAP, WRAP),
            ), 0.6)
            val feld = Unterschriftsfeld(context, s, w.striche, (height * 0.45).toInt()) { w.unterschreibe(it) }
            feld.contentDescription = t("unterschrift")
            immer += { feld.setze(w.striche) }
            dazu(FrameLayout(context).apply { addView(feld, LayoutParams(MATCH, WRAP, Gravity.CENTER_HORIZONTAL)) }, 0.2)
            leise(t("unterschriftHinweis"))
        }
        val senden = knopf(t("absenden"), HAUPT) { w.frageAbsenden() }
        immer += { senden.beschrifte(t(if (w.unterschriftFehlt) "unterschriftFehlt" else "absenden")); senden.frei(w.kannAbsenden) }
        fussknoepfe(null, senden)
    }

    /** AJS 24 vor dem Absenden: Gleichstände an der Grenze auflösen, dann die eigene Wertung zum Prüfen und Ändern. */
    private fun ajsAbschluss(r: Runde, a: AjsVorgabe) {
        val b = w.bogen(r)
        for (x in Regeln.ajsUnklar(r, b)) {
            meldung(Regeln.ajsUnklarSatz(r, x), "warn")
            if (x.waehlen == 0) continue
            val gewaehlt = w.grenzwahl(x)
            dazu(text(t("grenzeWahl", x.waehlen - gewaehlt.size), GRAD_TEXT, s.tinte, true))
            dazu(Raster(context, 0, s.e(4.5), s.e(0.5)).apply {
                for (nr in x.nummern) addView(Taste(context, s, 0.44, 1.5, 3.4, true).apply {
                    text = "$nr"
                    contentDescription = t("nr", nr)
                    waehle(nr in gewaehlt)
                    setOnClickListener { w.waehleAnGrenze(x, nr) }
                })
            }, 0.4)
            leise(t("grenzeHinweis"))
        }
        for (k in 0 until a.spalten) w.grenzrueck(k)?.let { g ->
            dazu(zeile(
                text((if (a.spalten > 1) komponente(a, k) + ": " else "") + t("grenzeGewaehlt", g.gewaehlt.joinToString(", ")), GRAD_TEXT, s.tinte, true) to LinearLayout.LayoutParams(0, WRAP, 1f),
                knopf(t("zuruecknehmen"), TEXT) { w.nimmWahlZurueck(k) } to LinearLayout.LayoutParams(WRAP, WRAP),
            ), 0.4)
        }
        for (f in Regeln.ajsAusreisser(r, b)) meldung(Satz("ausreisser", f.nr, Regeln.zehntel(ajsWert(r, f))), "warn")
        if (a.spalten > 1) listenzeile(text("", GRAD_TEXT, s.tinte), text(List(a.spalten) { komponente(a, it) }.joinToString("   "), GRAD_KLEIN, s.leise), null)
        val alle = Regeln.heats(r, 0)
        for (nr in r.startnummern) if (nr !in r.taenze[0].ausgefallen)
            listenzeile(text(t("nr", nr), GRAD_TEXT, s.tinte), text(List(a.spalten) { zahl(ajsWert(r, AjsFeld(nr, it))) }.joinToString("   "), GRAD_TEXT, s.tinte, true)) { w.oeffneHeat(alle.indexOfFirst { nr in it }, nr) }
        leise(t("aendernHinweis"))
    }

    // --- Dialoge ----------------------------------------------------------------------------------------------------
    private class Dialogknopf(val text: String, val art: Int, val tu: () -> Unit)

    fun frage(f: Rueckfrage) {
        schliesseSeite()
        dialogbau = {
            val zeilen = f.zeilen.map { text(t(it), GRAD_TEXT, s.tinte) }
            val tasten = listOfNotNull(f.nummer?.let { ziffern(it) })
            zeigeDialog(t(f.titel), if (flach) tasten + zeilen else zeilen + tasten, f.knoepfe.map { k ->
                Dialogknopf(t(k.text), when (k.art) { Rueckfrage.Art.HAUPT -> HAUPT; Rueckfrage.Art.NORMAL -> NORMAL; Rueckfrage.Art.GEFAHR -> GEFAHR }, k.tu)
            })
        }
        dialogAb = SystemClock.elapsedRealtime() + DIALOGSPERRE_MS
        if (bau.isNotEmpty()) dialogbau?.invoke()
    }

    /** Eigene Ziffern statt der Bildschirmtastatur: Sie verschiebt nichts und verdeckt keinen Knopf. */
    private fun ziffern(n: Nummernfeld): View {
        val anzeige = mitte(text(n.text, GRAD_GROSS, s.tinte, true)).apply { background = s.flaeche(s.papier, s.aktion, 0.44, 2f); accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE }
        fun taste(x: String, tu: () -> Unit) = Taste(context, s, 0.44, 1.35, 2.9).apply {
            text = x
            faerbe(s.band, s.band, s.tinte)
            setOnClickListener { if (SystemClock.elapsedRealtime() >= dialogAb) { tu(); anzeige.text = n.text } }
        }
        val tasten = Raster(context, 5, 0, s.e(0.35))
        for (z in listOf(1, 2, 3, 4, 5, 6, 7, 8, 9, 0)) tasten.addView(taste("$z") { n.ziffer(z) })
        val weg = taste("⌫") { n.loesche() }.apply { contentDescription = t("loeschenHilfe") }
        val oben = zeile(anzeige to LinearLayout.LayoutParams(0, s.e(2.9), 1f), weg to LinearLayout.LayoutParams(s.e(3.2), WRAP).apply { leftMargin = s.e(0.35) })
        return spalte(oben, tasten).apply { (tasten.layoutParams as LinearLayout.LayoutParams).topMargin = s.e(0.35) }
    }

    /** Ein Doppeltipp auf den Knopf, der den Dialog öffnet, darf dort nichts auslösen. */
    private var dialogAb = 0L
    private fun zeigeDialog(titel: String, teile: List<View>, knoepfe: List<Dialogknopf>) {
        dialog?.let { removeView(it) }
        val quer = flach
        val kopf = ueberschrift(text(titel, GRAD_GROSS, s.tinte))
        val text = ScrollView(context).apply { addView(spalte(*teile.toTypedArray()).apply { for (i in 1 until childCount) (getChildAt(i).layoutParams as LinearLayout.LayoutParams).topMargin = s.e(0.4) }) }
        val leiste = spalte(*knoepfe.map { k -> knopf(k.text, k.art) { if (SystemClock.elapsedRealtime() >= dialogAb) { schliesse(); k.tu() } } }.toTypedArray())
        for (i in 1 until leiste.childCount) (leiste.getChildAt(i).layoutParams as LinearLayout.LayoutParams).topMargin = s.e(0.5)
        // Nie höher als der Schirm: Der Text rollt, die Knöpfe bleiben stehen. Handy quer: Knöpfe rechts daneben, aber gestapelt.
        val links = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            addView(kopf, LinearLayout.LayoutParams(MATCH, WRAP).apply { bottomMargin = s.e(0.5) })
            addView(text, LinearLayout.LayoutParams(MATCH, WRAP, 1f))
        }
        val kasten = object : LinearLayout(context) {
            override fun onMeasure(b: Int, h: Int) = super.onMeasure(MeasureSpec.makeMeasureSpec(minOf(MeasureSpec.getSize(b), s.e(if (quer) 44.0 else 30.0)), MeasureSpec.EXACTLY), h)
        }.apply {
            orientation = if (quer) LinearLayout.HORIZONTAL else LinearLayout.VERTICAL
            gravity = Gravity.BOTTOM
            background = s.flaeche(if (s.dunkel) s.band else s.papier, radius = 28 * dp / s.em.toDouble())
            elevation = 6 * dp
            setPadding(s.e(1.1), s.e(if (quer) 0.8 else 1.2), s.e(1.1), s.e(if (quer) 0.8 else 1.1))
            isClickable = true
            if (quer) {
                addView(links, LinearLayout.LayoutParams(0, WRAP, 1f))
                addView(leiste, LinearLayout.LayoutParams(0, WRAP, 0.72f).apply { leftMargin = s.e(1.0) })
            } else {
                addView(links, LinearLayout.LayoutParams(MATCH, WRAP, 1f))
                addView(leiste, LinearLayout.LayoutParams(MATCH, WRAP).apply { topMargin = s.e(1.0) })
            }
        }
        dialog = FrameLayout(context).apply {
            setBackgroundColor(Color.argb(120, 0, 0, 0))
            setPadding(s.e(0.8), s.e(0.8), s.e(0.8), s.e(0.8))
            isClickable = true // darunter geht nichts
            ViewCompat.setAccessibilityPaneTitle(this, titel)
            // Mittig nur bei genug Höhe: sonst läge „Trotzdem absenden“ über der Fußleiste.
            addView(kasten, LayoutParams(WRAP, WRAP, Gravity.CENTER_HORIZONTAL or if (weit && hoch >= 700) Gravity.CENTER_VERTICAL else Gravity.BOTTOM))
        }
        getChildAt(0).importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
        addView(dialog, LayoutParams(MATCH, MATCH))
    }
    private fun schliesse() {
        dialogbau = null
        dialog?.let { removeView(it) }
        dialog = null
        getChildAt(0)?.importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_AUTO
    }

    private fun zeigeEinstellungen() {
        dialogbau = {
            val teile = mutableListOf<View>()
            fun <T> wahl(titel: String, jetzt: T, moeglich: List<Pair<T, String>>, setze: (T) -> Unit) {
                teile += text(titel, GRAD_TEXT, s.leise)
                teile += auswahlleiste(jetzt, moeglich) { setze(it); zeichne(); dialogbau?.invoke() }
            }
            wahl(t("sprache"), w.sprache, listOf("de" to "Deutsch", "en" to "English")) { w.sprache = it }
            wahl(t("schrift"), e.schrift, listOf(1 to "A", 2 to "A+", 3 to "A++")) { e.schrift = it }
            wahl(t("farben"), e.schema, listOf("auto" to t("auto"), "hell" to t("hell"), "dunkel" to t("dunkel"))) { e.schema = it }
            val summen = w.summen
            if (summen.isNotEmpty()) teile += text(t("pruefsummen"), GRAD_TEXT, s.leise)
            for (x in summen) teile += zeile(
                text("${texte.name(w.sprache, x.turnier, x.turnierEn)}, ${texte.name(w.sprache, x.name, x.nameEn)}", GRAD_TEXT, s.tinte) to LinearLayout.LayoutParams(0, WRAP, 1f),
                text("${x.zahl}", GRAD_TEXT, s.tinte, true) to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) },
            )
            val knoepfe = mutableListOf(Dialogknopf(t("schliessen"), HAUPT) {})
            if (w.kannFilmZeigen) knoepfe += Dialogknopf(t("filmZeigen"), NORMAL) { zeigeFilm() }
            if (w.kannFilmHolen) knoepfe += Dialogknopf(t("filmHolen"), NORMAL) { holeFilm() }
            if (w.kannAbmelden) knoepfe += Dialogknopf(t("abmelden"), GEFAHR) {
                frage(Rueckfrage(Satz("abmelden"), listOf(Satz("abmeldenFrage")), listOf(
                    Rueckfrage.Knopf(Satz("abmelden"), Rueckfrage.Art.GEFAHR) { w.abmelden() }, Rueckfrage.Knopf(Satz("abbrechen"), Rueckfrage.Art.HAUPT) {},
                )))
            }
            zeigeDialog(t("einstellungen"), teile, knoepfe)
        }
        dialogAb = SystemClock.elapsedRealtime() + DIALOGSPERRE_MS
        dialogbau?.invoke()
    }

    // --- QR-Film zeigen und scannen (Film.kt, Kamera.kt) -----------------------------------------------------------
    private var seite: View? = null                        // ganzer Bildschirm über der Maske
    private var seiteBleibt: () -> Boolean = { false }     // nach jeder Änderung; false = sie ist fertig und geht zu

    private fun oeffneSeite(titel: String, teile: LinearLayout, bleibt: () -> Boolean) {
        schliesseSeite()
        val zu = knopf(t("schliessen"), NORMAL) { schliesseSeite() }
        val kopf = zeile(ueberschrift(text(titel, GRAD_GROSS, s.tinte, true)) to LinearLayout.LayoutParams(0, WRAP, 1f), zu to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) })
        seiteBleibt = { bleibt().also { if (!it) schliesseSeite() } }
        seite = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(s.papier)
            isClickable = true // darunter geht nichts
            setPadding(s.r(2.0), s.r(1.0), s.r(2.0), s.r(1.0))
            ViewCompat.setAccessibilityPaneTitle(this, titel)
            addView(kopf, LinearLayout.LayoutParams(MATCH, WRAP).apply { bottomMargin = s.r(1.0) })
            addView(teile, LinearLayout.LayoutParams(MATCH, 0, 1f))
        }.also { addView(it, LayoutParams(MATCH, MATCH)) }
        getChildAt(0)?.importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
    }
    private fun schliesseSeite() {
        removeView(seite ?: return)
        seite = null
        helligkeit(WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE)
        getChildAt(0)?.importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_AUTO
        post { zeichne() }
    }
    private fun helligkeit(x: Float) { (context as? Activity)?.window?.run { attributes = attributes.apply { screenBrightness = x } } }

    private fun zeigeFilm() {
        val bilder = w.film()
        if (bilder.isEmpty()) return
        val liegt = breit > hoch
        val masse = width to height
        val zaehler = mitte(text("", GRAD_TEXT, s.tinte, true)).apply { visibility = if (bilder.size > 1) VISIBLE else GONE }
        val bild = Filmbild(context, bilder) { zaehler.text = "$it / ${bilder.size}" }.apply { contentDescription = t("filmTitel") }
        val werte = spalte(text(t("filmAbschreiben"), GRAD_TEXT, s.leise))
        for ((r, b) in w.filmboegen) {
            werte.addView(text("${texte.name(w.sprache, r.turnier, r.turnierEn)}, ${texte.name(w.sprache, r.name, r.nameEn)}", GRAD_TEXT, s.tinte, true).apply { setPadding(0, s.e(0.4), 0, 0) })
            for ((tanz, x) in Regeln.klartext(r, b, t("komma"))) werte.addView(text("${name(tanz)}: $x", GRAD_TEXT, s.tinte))
        }
        val so = text(t("filmSo"), GRAD_TEXT, s.tinte)
        val rolle = ScrollView(context)
        val code = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL; addView(bild, LinearLayout.LayoutParams(MATCH, 0, 1f)); addView(zaehler, LinearLayout.LayoutParams(MATCH, WRAP)) }
        // Der Code bekommt den meisten Platz, der Text daneben oder darunter rollt.
        val teile = LinearLayout(context).apply {
            orientation = if (liegt) LinearLayout.HORIZONTAL else LinearLayout.VERTICAL
            if (liegt) {
                rolle.addView(spalte(so, werte))
                addView(code, LinearLayout.LayoutParams(0, MATCH, 1.4f).apply { rightMargin = s.r(2.0) })
                addView(rolle, LinearLayout.LayoutParams(0, MATCH, 1f))
            } else {
                rolle.addView(werte)
                addView(so, LinearLayout.LayoutParams(MATCH, WRAP).apply { bottomMargin = s.r(1.0) })
                addView(code, LinearLayout.LayoutParams(MATCH, 0, 2.6f))
                addView(rolle, LinearLayout.LayoutParams(MATCH, 0, 1f))
            }
        }
        oeffneSeite(t("filmTitel"), teile) {
            // Alles gesendet: fertig. Ein Teil gesendet oder das Gerät gedreht: neu aufbauen.
            if (w.kannFilmZeigen && (w.film() != bilder || width to height != masse)) post { if (seite != null) zeigeFilm() }
            w.kannFilmZeigen
        }
        helligkeit(WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_FULL)
    }

    /** Erst dieser Tipp bittet um die Kamera. */
    private fun holeFilm() = erbitteKamera { darf -> if (isAttachedToWindow && w.kannFilmHolen) if (darf) scanne() else frage(ohneKamera()) }
    private fun ohneKamera() = Rueckfrage(Satz("filmHolen"), listOf(Satz("filmKeineKamera")), listOf(Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {}))
    private fun scanne() {
        val sammler = Filmsammler()
        var fertig = false
        val stand = mitte(text("", GRAD_GROSS, s.tinte, true)).apply { accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE }
        val rahmen = FrameLayout(context)
        rahmen.addView(Kamera(context, { x ->
            if (!fertig) {
                val film = sammler.nimm(x)
                if (sammler.gesamt > 0) stand.text = t("filmFortschritt", sammler.gelesen, sammler.gesamt)
                if (film != null) {
                    fertig = true
                    stand.text = t("filmPruefe")
                    rahmen.removeAllViews() // die Kamera wird nicht mehr gebraucht
                    w.holeFilm(film)
                }
            }
        }, { frage(ohneKamera()) }), LayoutParams(WRAP, WRAP, Gravity.CENTER))
        val teile = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            addView(text(t("filmScannen"), GRAD_TEXT, s.tinte), LinearLayout.LayoutParams(MATCH, WRAP))
            addView(rahmen, LinearLayout.LayoutParams(MATCH, 0, 1f).apply { topMargin = s.r(1.0); bottomMargin = s.r(1.0) })
            addView(stand, LinearLayout.LayoutParams(MATCH, WRAP))
        }
        oeffneSeite(t("filmHolen"), teile) { w.kannFilmHolen }
    }

    /** Verbundene Felder, von denen eines gilt. */
    private fun <T> auswahlleiste(jetzt: T, moeglich: List<Pair<T, String>>, setze: (T) -> Unit): View = Raster(context, moeglich.size, 0, -s.strich).apply {
        for ((x, name) in moeglich) addView(Taste(context, s, 0.0, 1.0, 2.7, true).apply { text = name; waehle(x == jetzt); setOnClickListener { setze(x) } })
        outlineProvider = object : ViewOutlineProvider() { override fun getOutline(v: View, o: Outline) = o.setRoundRect(0, 0, v.width, v.height, s.e(0.44).toFloat()) }
        clipToOutline = true
        foreground = s.flaeche(Color.TRANSPARENT, s.linie, 0.44)
    }

    // --- Bausteine ---------------------------------------------------------------------------------------------------------
    private fun schrift(v: TextView, groesse: Double, farbe: Int, fett: Boolean) = v.apply {
        setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat())
        setTextColor(farbe)
        if (fett) typeface = s.mittel
    }
    private fun text(x: String, groesse: Double, farbe: Int, fett: Boolean = false): TextView = schrift(TextView(context), groesse, farbe, fett).apply { text = x }
    private fun TextView.einzeilig() { maxLines = 1; ellipsize = android.text.TextUtils.TruncateAt.END }
    private fun ueberschrift(v: TextView) = v.apply { ViewCompat.setAccessibilityHeading(this, true) }
    private fun knopf(x: String, art: Int, tu: () -> Unit) = Taste(context, s, RUND, 1.0, if (quer) 2.7 else 3.1).apply {
        text = x
        setPadding(s.e(if (art == TEXT) 0.6 else 1.1), s.e(0.25), s.e(if (art == TEXT) 0.6 else 1.1), s.e(0.25))
        when (art) {
            HAUPT -> faerbe(s.aktion, s.aktion, s.aufAktion)
            GEFAHR -> faerbe(Color.TRANSPARENT, s.fehler, s.fehler)
            TEXT -> { faerbe(Color.TRANSPARENT, Color.TRANSPARENT, s.aktion); maxLines = 1 }
            else -> faerbe(Color.TRANSPARENT, s.linie, s.aktion)
        }
        setOnClickListener { tu() }
    }
    private fun spalte(vararg v: View) = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL; v.forEach { addView(it, LinearLayout.LayoutParams(MATCH, WRAP)) } }
    private fun zeile(vararg v: Pair<View, LinearLayout.LayoutParams>) = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL; isBaselineAligned = false; v.forEach { (x, p) -> addView(x, p) } }
    private fun festBreit(b: Double, h: Double) = LinearLayout.LayoutParams(s.e(b), s.e(h))
    private fun dazu(v: View, abstand: Double = 0.0) { inhalt.addView(v, LinearLayout.LayoutParams(MATCH, WRAP).apply { topMargin = s.e(abstand) }) }
    private fun gross(x: String) = ueberschrift(text(x, GRAD_GROSS, s.tinte, true)).also { dazu(it, if (aufBuehne) 0.0 else R8) }
    private fun leise(x: String) = text(x, GRAD_TEXT, s.leise).also { dazu(it, R8) }
    private fun meldung(x: Satz, art: String): TextView = text(t(x), 1.0, if (art == "fehler") s.fehler else s.tinte, art == "fehler").apply {
        background = if (art == "fehler") s.flaeche(s.fehlerFlaeche, radius = 0.4) else s.flaeche(s.warnFlaeche, radius = 0.4)
        setPadding(s.e(0.9), s.e(0.6), s.e(0.9), s.e(0.6))
        accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE
    }.also { dazu(it, 0.4); (it.layoutParams as LinearLayout.LayoutParams).bottomMargin = s.e(0.6) }

    private companion object {
        const val MATCH = ViewGroup.LayoutParams.MATCH_PARENT
        const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT
        const val HAUPT = 0
        const val NORMAL = 1
        const val GEFAHR = 2
        const val TEXT = 3
        const val R8 = 8 / 18.0 // Rasterschritt in em, 8 dp
        const val DIALOGSPERRE_MS = 500L
    }
}
