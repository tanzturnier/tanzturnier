package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Typeface
import android.os.Build
import android.os.SystemClock
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.view.ViewCompat

/**
 * Oberfläche der Wertung. Sie entscheidet nichts: Was zu sehen ist, sagt [Wertung.ansicht], jeder Tipp geht an die Wertung.
 * Aufgebaut wird nur neu, wenn sich der Aufbau ändert; sonst bringt [immer] die vorhandenen Teile auf den Stand.
 * Gegenstück: mobil/ios/Digi/Maske.swift.
 */
@SuppressLint("ViewConstructor")
class Maske(kontext: Context, private val w: Wertung, private val texte: Texte, private val e: Einstellungen) : FrameLayout(kontext) {
    private lateinit var s: Stil
    private lateinit var inhalt: LinearLayout
    private lateinit var fuss: LinearLayout
    private var rolle: ScrollView? = null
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

    // --- Aufbau -------------------------------------------------------------------------------
    fun zeichne() {
        if (width == 0 || height == 0) return
        val r = w.gezeigteRunde
        val b = r?.takeIf { it.passt && it.bekannt }?.let { w.bogen(it) }
        val neu = listOf(
            w.ansicht, r?.freigabe, w.tanz, w.heat, w.sprache, width, height, dunkel(), e.schrift, resources.configuration.fontScale, w.warnung, w.wr, w.veranstaltung,
            r?.let { w.hinweis(it) }, r?.taenze, r?.kreuzvorgabe, r?.startnummern, r?.gebiete, r?.punkteMax, r?.folge, r?.turnier, r?.name, b?.fest, b?.abgesendet, b?.kurz, b?.wdsf, r?.unterschrift, r?.merkpunkte, r?.paarMelden,
            w.restBisRueckkehr != null, w.andereRunden, w.meldung, w.pin.isEmpty(), if (r == null) w.runden.map { listOf(it.freigabe, it.passt, it.name) } else null,
        )
        if (neu != bau) { bau = neu; baue(r) }
        immer.forEach { it() }
        zeiten.forEach { it() }
    }

    private fun dunkel() = when (e.schema) {
        "hell" -> false
        "dunkel" -> true
        else -> Build.VERSION.SDK_INT >= 29 && resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
    }

    private fun baue(r: Runde?) {
        val ort = listOf(w.ansicht, r?.freigabe, w.tanz, w.heat)
        val y = if (ort == stelle) rolle?.scrollY ?: 0 else 0
        stelle = ort
        immer.clear()
        zeiten.clear()
        val em = listOf(18f, 21f, 24f)[e.schrift - 1] * resources.configuration.fontScale.coerceIn(1f, 1.3f)
        // Handy quer, AJS und Punkte auf schmalen Handys: Noch größere Schrift ließe zwischen Kopf und Tasten keinen Platz für die Paare.
        s = Stil(dunkel(), (if (quer) minOf(em, maxOf(18f, hoch / 18)) else if (w.ansicht == Ansicht.AJS || w.ansicht == Ansicht.PUNKTE) minOf(em, maxOf(18f, breit / 16)) else em) * dp, dp)
        removeAllViews()
        setBackgroundColor(s.papier)
        inhalt = spalte().apply { setPadding(s.e(if (breit < 480) 0.5 else 0.8), s.e(0.6), s.e(if (breit < 480) 0.5 else 0.8), s.e(1.2)) }
        fuss = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        val neu = ScrollView(context).apply { isFillViewport = false; addView(begrenze(inhalt)) }
        rolle = neu
        val aussen = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        aussen.addView(kopf(r), LinearLayout.LayoutParams(MATCH, WRAP))
        aussen.addView(View(context).apply { setBackgroundColor(s.linie) }, LinearLayout.LayoutParams(MATCH, maxOf(1, dp.toInt())))
        aussen.addView(neu, LinearLayout.LayoutParams(MATCH, 0, 1f))
        addView(aussen, LayoutParams(MATCH, MATCH))

        w.warnung?.let { meldung(it, if (it.schluessel == "ohneVerbindung") "warn" else "fehler") }
        if (r != null) w.hinweis(r)?.let { meldung(it, "warn") }
        when (w.ansicht) {
            Ansicht.VERBINDET -> erledigt { gross(t(w.meldung ?: Satz("verbinde"))) }
            Ansicht.ANMELDUNG -> anmeldung()
            Ansicht.VERDRAENGT -> { meldung(Satz("verdraengt"), "warn"); dazu(knopf(t("neuAnmelden"), HAUPT) { w.neuAnmelden() }) }
            Ansicht.VERSION -> w.versionstext?.let { meldung(it, "fehler") }
            Ansicht.WARTEN -> erledigt { gross(t("warten")); leise(t("wartenHinweis"), true) }
            Ansicht.AUSWAHL -> auswahl()
            Ansicht.GEAENDERT -> Unit // steht schon als Hinweis da
            Ansicht.UNBEKANNT -> meldung(Satz("rundeUnbekannt"), "fehler")
            Ansicht.PUNKTE -> punkte(r!!)
            Ansicht.KREUZE -> { reiter(r!!); punktzeile(r); kreuze(r) }
            Ansicht.PLAETZE -> { reiter(r!!); punktzeile(r); plaetze(r) }
            Ansicht.AJS -> ajs(r!!)
            Ansicht.UEBERSICHT -> uebersicht(r!!)
            Ansicht.ABGESENDET -> abgesendet(r!!)
        }
        if (fuss.childCount > 0) {
            aussen.addView(View(context).apply { setBackgroundColor(s.linie) }, LinearLayout.LayoutParams(MATCH, maxOf(1, dp.toInt())))
            fuss.setPadding(s.e(0.8), s.e(0.5), s.e(0.8), s.e(0.5))
            aussen.addView(FrameLayout(context).apply { setBackgroundColor(s.flaeche); addView(begrenze(fuss)) }, LinearLayout.LayoutParams(MATCH, WRAP))
        }
        if (y > 0) neu.post { neu.scrollTo(0, y) }
        dialog = null
        dialogbau?.invoke()
    }

    /** Höchstens 56 em breit und mittig. */
    private fun begrenze(v: View) = object : FrameLayout(context) {
        override fun onMeasure(b: Int, h: Int) {
            val rand = maxOf(0, (MeasureSpec.getSize(b) - s.e(56.0)) / 2)
            if (paddingLeft != rand) setPadding(rand, 0, rand, 0)
            super.onMeasure(b, h)
        }
    }.apply { addView(v, LayoutParams(MATCH, WRAP)) }

    private fun kopf(r: Runde?): View {
        val wrText = w.wr?.let { t("angemeldetAls", it.kennung, it.name) }.orEmpty()
        val z1 = Kopfzeile(context).apply { schrift(this, 1.0, s.tinte, true); maxLines = 1 }
        val z2 = text(if (r != null) wrText else w.veranstaltung, 0.8, s.leise).apply { einzeilig() }
        if (r != null) z1.setze(texte.name(w.sprache, r.turnier, r.turnierEn), texte.name(w.sprache, r.name, r.nameEn)) else z1.setze(wrText, "")
        val punkt = View(context)
        val stand = text("", 0.78, s.leise).apply { einzeilig() }
        zeiten += {
            val v = w.verbindung
            val farbe = when (v) { Verbindung.AN -> s.gut; Verbindung.AUS -> s.fehler; Verbindung.UNKLAR -> s.leise }
            val neu = t(w.verbindungstext)
            if (stand.text.toString() != neu || stand.currentTextColor != (if (v == Verbindung.AUS) s.fehler else s.leise) || punkt.background == null) {
                stand.text = neu
                stand.setTextColor(if (v == Verbindung.AUS) s.fehler else s.leise)
                punkt.background = s.flaeche(farbe, radius = 1.0)
            }
        }
        val verbindung = zeile(punkt to festBreit(0.8, 0.8), stand to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.35) })
        val aa = Taste(context, s, 0.6, 1.0, 2.6).apply {
            text = "Aa"
            contentDescription = t("einstellungen")
            faerbe(Color.TRANSPARENT, s.linie, s.tinte, dick = 1f)
            setOnClickListener { zeigeEinstellungen() }
        }
        val titel = if (breit < 640) spalte(z1, zeile(z2 to LinearLayout.LayoutParams(0, WRAP, 1f), verbindung to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) }))
        else zeile(spalte(z1, z2) to LinearLayout.LayoutParams(0, WRAP, 1f), verbindung to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) })
        return zeile(titel to LinearLayout.LayoutParams(0, WRAP, 1f), aa to LinearLayout.LayoutParams(s.e(2.8), WRAP).apply { leftMargin = s.e(0.6) }).apply {
            setBackgroundColor(s.flaeche)
            setPadding(s.e(0.8), s.e(0.45), s.e(0.8), s.e(0.45))
        }
    }

    // --- Anmeldung, Auswahl, Quittung --------------------------------------------------------------
    /** Nur wenn die Sitzung endet, während hier noch Ungesendetes liegt; sonst fragt die Startseite nach der PIN. */
    private fun anmeldung() {
        gross(t("pinTitel"))
        leise(t("pinHinweis"), true)
        meldung(Satz("pinOffen"), "warn")
        val stellen = List(6) { mitte(text("", 1.6, s.tinte, true)) }
        dazu(zeile(*stellen.map { it to festBreit(2.6, 3.2).apply { setMargins(s.e(0.2), 0, s.e(0.2), 0) } }.toTypedArray()).apply { gravity = Gravity.CENTER }, 0.6)
        immer += { stellen.forEachIndexed { i, v -> v.text = if (i < w.pin.length) "•" else ""; v.background = s.flaeche(s.flaeche, if (i < w.pin.length) s.akzent else s.linie, 0.5) } }
        w.meldung?.let { meldung(it, "fehler") }
        val tasten = Raster(context, 3, 0, s.e(0.55))
        fun taste(x: String, hilfe: String? = null, tu: () -> Unit) = tasten.addView(Taste(context, s, 0.8, if (x.length > 1) 1.0 else 1.6, 3.6).apply {
            text = x
            contentDescription = hilfe
            faerbe(s.flaeche, s.linie, s.tinte, dick = 1f)
            setOnClickListener { tu() }
        })
        for (z in 1..9) taste("$z") { w.ziffer(z) }
        taste(t("leeren")) { w.loescheZiffer(true) }
        taste("0") { w.ziffer(0) }
        taste("⌫", t("loeschenHilfe")) { w.loescheZiffer(false) }
        dazu(tasten, 0.6)
    }

    private fun auswahl() {
        gross(t("rundeWaehlen"), false)
        for (r in w.runden) {
            val k = knopf("", NORMAL) { w.waehleRunde(r.freigabe) }
            k.frei(r.passt)
            immer += { k.beschrifte(if (r.passt) "${texte.name(w.sprache, r.turnier, r.turnierEn)} · ${texte.name(w.sprache, r.name, r.nameEn)}${r.tanz?.let { " · " + name(r.taenze[0]) }.orEmpty()}\n${t(if (r.bekannt && w.bogen(r).abgesendet) "abgesendet" else "offen")}" else t("rundeGeaendert")) }
            dazu(k, 0.6)
        }
    }

    private fun abgesendet(r: Runde) {
        val b = w.bogen(r)
        erledigt {
            dazu(mitte(text(if (b.abgesendet) "✓" else "…", 3.5, s.gut, true)))
            gross(if (b.abgesendet) t("gesendet") else t(w.wartetext))
            w.summe(r)?.let { summe ->
                leise(t("pruefsumme"), true)
                dazu(mitte(text("$summe", 2.6, s.tinte, true).apply { typeface = Typeface.create(Typeface.MONOSPACE, Typeface.BOLD) }))
                val anders = b.wdsf
                if (anders != null && anders >= 0 && anders != summe) meldung(Satz("pruefsummeAnders", anders), "fehler")
            }
            if (b.abgesendet && b.kurz.isNotEmpty()) dazu(mitte(text(t("vergleich", b.kurz), 1.0, s.tinte, true).apply { typeface = Typeface.create(Typeface.MONOSPACE, Typeface.BOLD) }), 0.4)
            if (b.abgesendet) leise(t("gesendetHinweis"), true)
            if (w.restBisRueckkehr != null) {
                dazu(knopf(t("fertig"), HAUPT) { w.kehreZurueck() }, 1.0)
                val rest = leise("", true)
                zeiten += { w.restBisRueckkehr?.let { n -> t("zurueckIn", n).let { if (rest.text.toString() != it) rest.text = it } } }
            } else if (w.andereRunden) dazu(knopf(t("naechste"), HAUPT) { w.naechsteRunde() }, 1.0)
            else leise(t("wartenHinweis"), true)
        }
    }

    // --- Kreuze und Plätze ------------------------------------------------------------------------------
    private fun reiter(r: Runde) {
        val b = w.bogen(r)
        val reihe = LinearLayout(context)
        var aktiv: View? = null
        r.taenze.forEachIndexed { i, tz ->
            val fest = Regeln.istFest(r, b, i)
            val k = Taste(context, s, 1.5, 1.0, 2.9, true).apply { setPadding(s.e(0.9), 0, s.e(0.9), 0); setOnClickListener { w.waehleTanz(i) } }
            if (fest) k.contentDescription = "${name(tz)}, ${t("bestaetigt")}"
            k.isEnabled = !fest
            immer += {
                k.beschrifte(name(tz) + if (fest) " ✓" else if (r.istKreuze && Regeln.kreuzStand(r, w.bogen(r), i).zuViele) " !" else "") // nur „zu viele“ markieren
                if (fest) k.faerbe(s.flaeche, s.linie, s.gut) else k.waehle(i == w.tanz)
            }
            if (i == w.tanz) aktiv = k
            reihe.addView(k, LinearLayout.LayoutParams(WRAP, WRAP).apply { rightMargin = s.e(0.4) })
        }
        val schieber = android.widget.HorizontalScrollView(context).apply { isHorizontalScrollBarEnabled = false; addView(reihe) }
        schieber.post { aktiv?.let { schieber.scrollTo(it.left - (schieber.width - it.width) / 2, 0) } } // der gewählte Tanz muss zu sehen sein
        dazu(schieber, 0.4)
        tanzkopf(r, w.tanz, null)
    }

    /** Tanz, daneben die Zahl der Paare und wie viele weiterkommen, bei AJS der Heat. */
    private fun tanzkopf(r: Runde, i: Int, heat: String?) {
        val n = r.startnummern.count { it !in r.taenze[i].ausgefallen }
        val rechts = heat ?: listOfNotNull(
            if (r.starter.isNotEmpty()) t("starter", n, texte.name(w.sprache, r.starter, r.starterEn)) else t("paare", n), if (r.taenze[i].solo) t("soloTanz") else null, if (r.kreuzvorgabe > 0) t("weiterkommen", r.kreuzvorgabe) else null,
        ).joinToString(" · ")
        val titel = ueberschrift(text(name(r.taenze[i]), if (heat == null) 1.35 else 1.2, s.tinte, true))
        val daneben = text(rechts, if (heat == null) 1.0 else 1.1, if (heat == null) s.leise else s.tinte, heat != null)
        dazu(if (width < s.e(18.0)) spalte(titel, daneben) else zeile(titel to LinearLayout.LayoutParams(0, WRAP, 1f), daneben to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) }), 0.3)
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

    /** Merkpunkte des gezeigten Tanzes als Punkte; leer = keine oder abgeschaltet. */
    private fun merk(r: Runde, nr: Int) = "●".repeat(if (r.merkpunkte) w.bogen(r).merkpunkte(w.tanz, nr) else 0)
    /** Vorgelesen wird die Nummer mit der Summe, nicht die Merkpunkte. */
    private fun nummerntext(r: Runde, nr: Int) = t("nr", nr) + if (r.gebiete.isEmpty()) "" else ", " + t("punkteSumme", punktsumme(r, nr))

    private fun kreuze(r: Runde) {
        val i = w.tanz
        val alle = Regeln.heats(r, i)
        val aus = r.taenze[i].ausgefallen
        fun an(nr: Int) = w.bogen(r).werte[i][r.spalte(nr)] == 1
        if (alle.size > 1) { // je Gruppe eine Seite; innerhalb des Tanzes frei hin und her
            val wahl = Raster(context, 0, s.e(6.5), s.e(0.4))
            wahl.fuellend = true
            alle.forEachIndexed { n, g ->
                val k = Taste(context, s, 0.6, 1.0, 2.9, true).apply { setOnClickListener { w.waehleHeat(n) } }
                immer += { k.beschrifte("${t("gruppe", n + 1)} ✕${g.count { an(it) }}"); if (n == w.heat) k.faerbe(s.flaeche, s.akzent, s.akzent, true, 4f) else k.faerbe(s.flaeche, s.linie, s.tinte) }
                wahl.addView(k)
            }
            dazu(wahl, 0.5)
        }
        val feld = Raster(context, 0, s.e(if (weit) 5.4 else 4.6), s.e(0.55))
        for (nr in alle[w.heat]) {
            val fehlt = nr in aus
            val k = Taste(context, s, 0.8, if (weit) 2.0 else 1.7, if (weit) 5.4 else 4.6, true).apply { text = "$nr"; eckzeichen = "✕"; setOnClickListener { w.kreuz(nr) } }
            if (fehlt) { k.paintFlags = k.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG; k.contentDescription = "$nr, ${t("ausgefallen")}" }
            else {
                if (r.gebiete.isNotEmpty() || r.merkpunkte) immer += {
                    val klein = listOfNotNull(if (r.gebiete.isEmpty()) null else punktsumme(r, nr), if (r.merkpunkte) merk(r, nr).ifEmpty { null } else null)
                    if (klein.isEmpty()) k.beschrifte("$nr") else k.beschrifte("$nr", klein.joinToString("\n"))
                    k.contentDescription = nummerntext(r, nr)
                }
                if (r.merkpunkte) k.setOnLongClickListener { w.merke(nr); true } // der Tipp danach zählt nicht mehr als Kreuz
            }
            immer += { if (fehlt && !an(nr)) k.faerbe(s.gesperrt, s.linie, s.leise) else k.waehle(an(nr)); k.isEnabled = !fehlt || an(nr) } // ein schon gesetztes Kreuz darf weg und neu vergeben werden
            feld.addView(k)
        }
        dazu(feld, 0.5)
        if (r.merkpunkte) leise(t("merkpunkte"), false)
        if (r.paarMelden) dazu(zeile(knopf(t("paarFehlt"), NORMAL) { w.paarFehlt() } to LinearLayout.LayoutParams(WRAP, WRAP)), 0.5)
        navigation(r, alle.size) {
            val st = Regeln.kreuzStand(r, w.bogen(r), i)
            Zaehler(
                if (st.v > 0) t("kreuze", st.n, st.v) else t("kreuzeOhneVorgabe", st.n), if (st.ok) s.gut else if (st.zuViele) s.warn else s.tinte,
                if (st.v == 0 || st.ok) "" else if (st.zuViele) t("kreuzeZuViel", st.n - st.v) else t("kreuzeZuWenig", st.v - st.n),
            )
        }
    }

    private fun plaetze(r: Runde) {
        val i = w.tanz
        val aus = r.taenze[i].ausgefallen
        fun stand() = Regeln.platzStand(r, w.bogen(r), i)
        val n = stand().n
        for (nr in r.startnummern.sorted()) {
            val zeile = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL; setPadding(s.e(0.3), s.e(0.3), s.e(0.3), s.e(0.3)) }
            val nummer = mitte(text("$nr", if (breit < 480) 1.35 else 1.5, s.tinte, true))
            val summe = mitte(text("", 0.85, s.leise, true))
            if (r.gebiete.isNotEmpty() && nr !in aus) immer += { summe.text = punktsumme(r, nr); summe.contentDescription = t("punkteSumme", summe.text) }
            var breite = nummernbreite(r, nummer, if (breit < 480) 2.3 else 2.9)
            val spalte = when {
                nr in aus -> nummer
                r.merkpunkte -> {
                    val punkte = mitte(text("", 0.7, s.tinte)).apply { maxLines = 1 }
                    breite = maxOf(breite, punkte.paint.measureText("●".repeat(Bogen.MERK_MAX)).toInt() + s.e(0.2))
                    val teile = if (r.gebiete.isEmpty()) spalte(nummer, punkte) else spalte(nummer, punkte, summe)
                    immer += { punkte.text = merk(r, nr); punkte.visibility = if (punkte.text.isEmpty()) GONE else VISIBLE; teile.contentDescription = nummerntext(r, nr) }
                    teile.apply { gravity = Gravity.CENTER_VERTICAL; minimumHeight = s.e(2.9); setOnClickListener { w.merke(nr) } }
                }
                r.gebiete.isEmpty() -> nummer
                else -> spalte(nummer, summe)
            }
            zeile.addView(spalte, LinearLayout.LayoutParams(breite, WRAP))
            if (nr in aus) {
                nummer.paintFlags = nummer.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
                nummer.setTextColor(s.leise)
                zeile.addView(text(t("ausgefallen"), 1.0, s.leise))
                zeile.minimumHeight = s.e(2.9)
                zeile.background = s.flaeche(s.flaeche, s.linie, 0.8)
                dazu(zeile, 0.4)
                continue
            }
            // Bis 7 Plätze in einer Zeile, sonst zwei gleich lange Zeilen.
            val knoepfe = Raster(context, if (n <= 7) n else (n + 1) / 2, 0, s.e(0.25))
            fun eigener() = w.bogen(r).werte[i][r.spalte(nr)]
            for (p in 1..n) {
                val k = Taste(context, s, 0.55, 1.15, 2.9, true).apply { text = "$p"; contentDescription = t("nrPlatz", nr, p); setOnClickListener { w.platz(nr, p) } }
                immer += { if (eigener() == p && p in stand().doppelt) k.faerbe(s.fehler, s.fehler, s.fehlerFlaeche, true) else k.waehle(eigener() == p, s.papier) }
                knoepfe.addView(k)
            }
            zeile.addView(knoepfe, LinearLayout.LayoutParams(0, WRAP, 1f))
            immer += { val doppelt = eigener() in stand().doppelt; zeile.background = s.flaeche(if (doppelt) s.fehlerFlaeche else s.flaeche, if (doppelt) s.fehler else s.linie, 0.8) }
            dazu(zeile, 0.4)
        }
        if (r.merkpunkte) leise(t("merkpunkteNr"), false)
        navigation(r, 1) {
            val st = stand()
            Zaehler(
                if (st.ok) t("plaetzeVoll") else t("plaetzeOffen", st.vergeben, st.n), if (st.ok) s.gut else if (st.doppelt.isNotEmpty()) s.fehler else s.tinte,
                (st.doppelt.map { t("platzDoppelt", it) } + if (st.vergeben > 0) st.fehlt.map { t("platzFehlt", it) } else emptyList()).joinToString(" · "),
            )
        }
    }

    /** So breit wie die längste Startnummer der Runde: Nummern brechen nie um und stehen untereinander. */
    private fun nummernbreite(r: Runde, v: TextView, mindest: Double): Int {
        v.maxLines = 1
        return maxOf(s.e(mindest), r.startnummern.maxOf { v.paint.measureText("$it").toInt() } + s.e(0.5))
    }

    private class Zaehler(val text: String, val farbe: Int, val klein: String)
    private fun zaehler(stand: () -> Zaehler): View {
        val gross = text("", 1.05, s.tinte, true)
        val klein = text("", 0.78, s.leise)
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

    /** Innerhalb des Tanzes geht es vor und zurück, aus ihm heraus nur über „Tanz bestätigen“. */
    private fun navigation(r: Runde, gruppen: Int, stand: () -> Zaehler) {
        val teile = mutableListOf<Pair<View, LinearLayout.LayoutParams>>()
        if (w.heat > 0) teile += knopf(t("zurueck"), NORMAL) { w.waehleHeat(w.heat - 1) }.apply { contentDescription = t("vorigeGruppe") } to LinearLayout.LayoutParams(WRAP, WRAP).apply { rightMargin = s.e(0.5) }
        val z = zaehler(stand)
        val eng = w.heat > 0 && width < s.e(18.0) // schmales Handy mit großer Schrift: der Zähler bekommt eine eigene Zeile
        if (eng) fuss.addView(z, LinearLayout.LayoutParams(MATCH, WRAP).apply { bottomMargin = s.e(0.4) }) else teile += z to LinearLayout.LayoutParams(0, WRAP, 1f)
        teile += (if (w.heat < gruppen - 1) knopf(t("weiter"), HAUPT) { w.waehleHeat(w.heat + 1) } else knopf(t("tanzBestaetigen"), HAUPT) { w.bestaetige() }.also { k -> immer += { k.frei(w.kannBestaetigen) } }) to
            (if (eng) LinearLayout.LayoutParams(0, WRAP, 1f) else LinearLayout.LayoutParams(WRAP, WRAP)).apply { leftMargin = s.e(0.5) }
        fuss.addView(zeile(*teile.toTypedArray()), LinearLayout.LayoutParams(MATCH, WRAP))
    }

    // --- Punkte je Wertungsgebiet (Formation) ----------------------------------------------------------------
    private fun punkte(r: Runde) {
        val aus = r.taenze[0].ausgefallen
        val anzahl = r.gebiete.size
        tanzkopf(r, 0, null)
        val namen = Raster(context, if (anzahl <= 2 || weit || quer) anzahl else 2, 0, s.e(0.5))
        for (g in r.gebiete) {
            val zeilen = mutableListOf<View>(text(g.kuerzel, 1.25, s.aufAkzent, true), text(g.name, 0.78, s.aufAkzent))
            if (g.nullErlaubt) zeilen += text(t("punkteLift"), 0.85, s.aufAkzent, true)
            namen.addView(spalte(*zeilen.toTypedArray()).apply { background = s.flaeche(s.akzent, radius = 0.6); setPadding(s.e(0.7), s.e(0.3), s.e(0.7), s.e(0.3)) })
        }
        dazu(namen, 0.4)

        val liste = Raster(context, if (quer && anzahl <= 2) 2 else 1, 0, s.e(0.35))
        for (nr in r.folge) {
            val nummer = mitte(text("$nr", 1.6, s.tinte, true))
            val teile = mutableListOf<Pair<View, LinearLayout.LayoutParams>>(nummer to LinearLayout.LayoutParams(nummernbreite(r, nummer, 2.6), WRAP))
            if (nr in aus) {
                nummer.paintFlags = nummer.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
                nummer.setTextColor(s.leise)
                teile += text(t("ausgefallen"), 1.0, s.leise) to LinearLayout.LayoutParams(0, WRAP, 1f)
            } else {
                r.gebiete.forEachIndexed { i, g ->
                    val f = Punktfeld(nr, i)
                    val k = Taste(context, s, 0.6, 1.5, 3.0, true).apply { setOnClickListener { w.waehlePunktfeld(f) } }
                    var war = false
                    immer += {
                        val v = Regeln.punkteVon(r, w.bogen(r))[i][r.spalte(nr)]
                        val an = w.punktfeld == f
                        k.beschrifte(if (v < 0) "–" else "$v")
                        k.contentDescription = "${t("nr", nr)}, ${g.kuerzel}: ${k.text}"
                        k.faerbe(s.flaeche, if (an) s.akzent else s.linie, if (v < 0) s.leise else s.tinte, an, if (an) 4f else 2f)
                        if (an && !war) k.post { rolle?.let { it.requestChildFocusSichtbar(k) } } // das gewählte Feld darf nicht verdeckt sein
                        war = an
                    }
                    teile += k to LinearLayout.LayoutParams(0, WRAP, 1f).apply { leftMargin = s.e(0.4) }
                }
                val summe = text("", 1.5, s.tinte, true).apply { maxLines = 1; gravity = Gravity.END }
                immer += { summe.text = punktsumme(r, nr); summe.contentDescription = t("punkteSumme", summe.text) }
                teile += summe to LinearLayout.LayoutParams(s.e(2.6), WRAP).apply { rightMargin = s.e(0.3) }
            }
            liste.addView(zeile(*teile.toTypedArray()).apply { minimumHeight = s.e(3.0) })
        }
        dazu(liste, 0.3)

        // Ein Tipp je Wert; die 0 (Lift) gibt es nur, wo sie erlaubt ist.
        val von = if (r.gebiete.any { it.nullErlaubt }) 0 else 1
        val tasten = r.punkteMax - von + 1
        val tastatur = Raster(context, if (weit || quer) tasten else (tasten + 1) / 2, 0, s.e(0.35))
        for (x in von..r.punkteMax) tastatur.addView(Taste(context, s, 0.8, if (quer && breit < 720) 1.05 else 1.35, if (quer) 2.5 else 3.0, true).apply {
            text = "$x"
            contentDescription = t("punkteTaste", x)
            maxLines = 1
            setPadding(0, 0, 0, 0)
            setOnClickListener { w.punkte(x) }
            immer += {
                val f = w.punktfeld
                frei(f != null && (x > 0 || r.gebiete[f.gebiet].nullErlaubt))
                waehle(f != null && Regeln.punkteVon(r, w.bogen(r))[f.gebiet][r.spalte(f.nr)] == x)
            }
        })
        val stand = zaehler { Regeln.punkteOffen(r, w.bogen(r)).size.let { if (it > 0) Zaehler(t("punkteFehlend", it), s.tinte, "") else Zaehler("✓", s.gut, "") } }
        val weiter = knopf(t(if (r.istPlaetze) "punkteWeiterPlaetze" else "punkteWeiterKreuze"), HAUPT) { w.punkteWeiter() }
        immer += { weiter.frei(w.punkteFertig) }
        eingabefuss(tastatur, stand, weiter, untereinander = width < s.e(21.0))
    }

    /** Tastatur und darunter Zähler und Knopf; Handy quer: beides rechts daneben; `untereinander`: für beides nebeneinander ist es zu schmal. */
    private fun eingabefuss(tastatur: View, stand: View, ok: View, untereinander: Boolean = false) {
        if (quer) fuss.addView(zeile(tastatur to LinearLayout.LayoutParams(0, WRAP, 1f), spalte(stand, ok) to LinearLayout.LayoutParams(s.e(11.0), WRAP).apply { leftMargin = s.e(0.7) }), LinearLayout.LayoutParams(MATCH, WRAP))
        else {
            fuss.addView(tastatur, LinearLayout.LayoutParams(MATCH, WRAP).apply { bottomMargin = s.e(0.55) })
            if (untereinander) fuss.addView(spalte(stand, ok), LinearLayout.LayoutParams(MATCH, WRAP))
            else fuss.addView(zeile(stand to LinearLayout.LayoutParams(0, WRAP, 1f), ok to LinearLayout.LayoutParams(WRAP, WRAP)), LinearLayout.LayoutParams(MATCH, WRAP))
        }
    }

    // --- Absolute Wertung ----------------------------------------------------------------------------------
    private fun zahl(v: Int) = if (v < 0) "–" else "${v / 100}${t("komma")}${"${v % 100}".padStart(2, '0')}"
    private fun komponente(a: AjsVorgabe, i: Int) = a.komponenten.getOrNull(i)?.joinToString(" + ") { it.kuerzel }?.ifEmpty { null } ?: t("ajsWert")

    private fun ajs(r: Runde) {
        val a = r.ajs ?: return
        val alle = Regeln.heats(r, 0)
        val heat = alle[w.heat]
        val aus = r.taenze[0].ausgefallen
        tanzkopf(r, 0, if (alle.size > 1) t("heatVon", w.heat + 1, alle.size) else null)

        val uhrText = text("", 1.0, s.tinte, true)
        val uhrZeit = text("", if (quer) 1.4 else 1.7, s.tinte, true)
        val uhr = zeile(uhrText to LinearLayout.LayoutParams(0, WRAP, 1f), uhrZeit to LinearLayout.LayoutParams(WRAP, WRAP)).apply { setPadding(s.e(0.8), s.e(0.15), s.e(0.8), s.e(0.15)) }
        var rot: Boolean? = null
        zeiten += {
            val u = w.uhr
            uhr.visibility = if (u == null) GONE else VISIBLE
            if (u != null) {
                if (rot != u.rot) {
                    rot = u.rot
                    uhr.background = if (u.rot) s.flaeche(s.alarm, s.alarm, 0.6) else s.flaeche(s.flaeche, s.linie, 0.6)
                    for (x in listOf(uhrText, uhrZeit)) x.setTextColor(if (u.rot) Color.WHITE else s.tinte)
                }
                uhrText.text = t(if (u.bestaetigen) "jetztBestaetigen" else "restzeit")
                uhrZeit.text = u.text
            }
        }
        dazu(uhr, 0.3)

        // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
        val anzahl = if (a.solo) 2 else 1
        val felder = Raster(context, anzahl, 0, s.e(0.5))
        for (i in 0 until anzahl) {
            val namen = a.komponenten.getOrNull(i).orEmpty().joinToString(" + ") { it.name }.trim()
            val zeilen = mutableListOf<View>(text(komponente(a, i), 1.25, s.aufAkzent, true))
            if (namen.isNotEmpty() && namen != "+") zeilen += text(namen, 0.78, s.aufAkzent)
            if (a.nurPraesentation && i == anzahl - 1) zeilen += text(t("nurPraesentation"), 0.85, s.aufAkzent, true)
            felder.addView(spalte(*zeilen.toTypedArray()).apply { background = s.flaeche(s.akzent, radius = 0.6); setPadding(s.e(0.7), s.e(0.3), s.e(0.7), s.e(0.3)) })
        }
        dazu(felder, 0.4)

        val gross = weit && hoch >= 850
        val liste = Raster(context, if (a.solo) (if (quer) 2 else 1) else if (quer) 3 else 2, 0, s.e(0.35))
        for (nr in heat) {
            val s0 = r.spalte(nr)
            val nummer = mitte(text("$nr", 1.6, s.tinte, true))
            val teile = mutableListOf<Pair<View, LinearLayout.LayoutParams>>(nummer to LinearLayout.LayoutParams(nummernbreite(r, nummer, 2.6), WRAP))
            if (nr in aus) {
                nummer.paintFlags = nummer.paintFlags or Paint.STRIKE_THRU_TEXT_FLAG
                nummer.setTextColor(s.leise)
                teile += text(t("ausgefallen"), 1.0, s.leise) to LinearLayout.LayoutParams(0, WRAP, 1f)
            } else for (i in 0 until anzahl) {
                val f = AjsFeld(nr, i == 1)
                val k = Taste(context, s, 0.6, 1.5, if (gross) 3.8 else 3.0, true).apply { setOnClickListener { w.waehleFeld(f) } }
                var war = false
                immer += {
                    val v = (if (i == 1) w.bogen(r).werte2 else w.bogen(r).werte)[0][s0]
                    val an = w.feld == f
                    k.beschrifte(zahl(v))
                    k.contentDescription = "${t("nr", nr)}, ${komponente(a, i)}: ${zahl(v)}"
                    k.faerbe(s.flaeche, if (an) s.akzent else s.linie, if (v < 0) s.leise else s.tinte, an, if (an) 4f else 2f)
                    if (an && !war) k.post { rolle?.let { it.requestChildFocusSichtbar(k) } } // das gewählte Feld darf nicht verdeckt sein
                    war = an
                }
                teile += k to LinearLayout.LayoutParams(0, WRAP, 1f).apply { leftMargin = s.e(0.4) }
            }
            liste.addView(zeile(*teile.toTypedArray()).apply { minimumHeight = s.e(if (gross) 3.8 else 3.0) })
        }
        dazu(liste, 0.3)

        val tastatur = ajsTastatur(r, a, gross)
        fun offen() = Regeln.ajsOffen(r, w.bogen(r), heat).size
        val stand = zaehler { offen().let { if (it > 0) Zaehler(t("ajsFehlend", it), s.tinte, "") else Zaehler("✓", s.gut, "") } }
        // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
        val ok = knopf(t(if (w.letzterHeat && !r.unterschrift) "bestaetigenAbsenden" else "heatBestaetigen"), HAUPT) { w.bestaetige() }
        immer += { ok.frei(w.kannBestaetigen) }
        eingabefuss(tastatur, stand, ok)
    }

    private fun ScrollView.requestChildFocusSichtbar(k: View) {
        if (!k.isAttachedToWindow) return // die Ansicht hat inzwischen gewechselt
        val o = android.graphics.Rect()
        k.getDrawingRect(o)
        offsetDescendantRectToMyCoords(k, o)
        if (o.top < scrollY || o.bottom > scrollY + height) smoothScrollTo(0, if (o.top < scrollY) o.top - s.e(0.5) else o.bottom - height + s.e(0.5))
    }

    /** Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil; der springt zum nächsten offenen Feld. */
    private fun ajsTastatur(r: Runde, a: AjsVorgabe, gross: Boolean): View {
        fun wert() = w.feld?.let { (if (it.zweiter) w.bogen(r).werte2 else w.bogen(r).werte)[0][r.spalte(it.nr)] } ?: -1
        val hoehe = if (quer) 2.5 else if (gross) 3.6 else 3.0
        fun taste(grund: Int, tu: () -> Unit) = Taste(context, s, 0.8, if (quer && breit < 720) 1.05 else 1.35, hoehe, true).apply { maxLines = 1; setPadding(0, 0, 0, 0); faerbe(grund, s.linie, s.tinte, dick = 1f); setOnClickListener { tu() } }
        fun Taste.stelle(ziel: Int, an: Boolean, grund: Int) {
            contentDescription = t("ajsTaste", zahl(ziel))
            frei(ziel in a.min..a.max)
            waehle(an, grund)
        }
        val teile = Regeln.ajsTeile(a)
        if (teile.isEmpty()) { // ungewöhnliches Raster: jeden Wert einzeln
            val alleWerte = Raster(context, 0, s.e(4.2), s.e(0.35))
            for (v in a.min..a.max step maxOf(1, a.schritt)) alleWerte.addView(taste(s.flaeche) { w.ajs(v, true) }.apply { text = zahl(v); immer += { stelle(v, v == wert(), s.flaeche) } })
            return object : ScrollView(context) {
                override fun onMeasure(b: Int, h: Int) = super.onMeasure(b, MeasureSpec.makeMeasureSpec((this@Maske.height * 0.4).toInt(), MeasureSpec.AT_MOST))
            }.apply { addView(alleWerte) }
        }
        val ganze = Raster(context, if (weit || quer) 10 else 5, 0, s.e(0.35))
        for (z in (a.min + 99) / 100..a.max / 100) ganze.addView(taste(s.flaeche) { w.ajs(z * 100, false) }.apply { text = "$z"; immer += { stelle(z * 100, wert() >= 0 && wert() / 100 == z, s.flaeche) } })
        val rest = Raster(context, teile.size, 0, s.e(0.35))
        for (teil in teile) rest.addView(taste(s.papier) { if (wert() >= 0) w.ajs(wert() / 100 * 100 + teil, true) }.apply {
            text = t("komma") + "$teil".padStart(2, '0')
            immer += { stelle(maxOf(0, wert()) / 100 * 100 + teil, wert() >= 0 && wert() % 100 == teil, s.papier); if (wert() < 0) frei(false) }
        })
        return spalte(ganze, rest).apply { (rest.layoutParams as LinearLayout.LayoutParams).topMargin = s.e(0.45) }
    }

    // --- Übersicht und Unterschrift -----------------------------------------------------------------------------
    private fun uebersicht(r: Runde) {
        val b = w.bogen(r)
        val alles = Regeln.allesBestaetigt(r, b)
        gross(t("uebersicht"), false)
        if (!r.istAjs) leise(t("uebersichtHinweis"), false)
        val tafel = spalte().apply { background = s.flaeche(s.flaeche) }
        r.taenze.forEachIndexed { i, tz ->
            val fest = if (r.istAjs) alles else Regeln.istFest(r, b, i)
            val (stand, farbe) = when {
                r.istAjs -> Regeln.maengel(r, b).let { m -> if (m.isEmpty()) "" to s.gut else t(m[0]) to s.fehler }
                r.istPlaetze -> Regeln.platzStand(r, b, i).let { st -> if (st.ok) "" to s.gut else (st.doppelt.map { t("platzDoppelt", it) } + st.fehlt.map { t("platzFehlt", it) }).joinToString(", ") to s.fehler }
                else -> Regeln.kreuzStand(r, b, i).let { st -> (if (st.v > 0) t("kreuze", st.n, st.v) else t("kreuzeOhneVorgabe", st.n)) to if (st.ok) s.gut else s.warn }
            }
            val zeile = zeile(
                text(name(tz), 1.0, s.tinte) to LinearLayout.LayoutParams(0, WRAP, 1f),
                text((if (fest) "✓ " else "") + stand.ifEmpty { t("bestaetigt") } + if (fest) "" else "  ›", 1.0, farbe, true).apply { gravity = Gravity.END } to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.5) },
            ).apply { setPadding(s.e(0.9), s.e(0.7), s.e(0.9), s.e(0.7)) }
            if (!fest) { zeile.setOnClickListener { w.waehleTanz(i) }; ViewCompat.setAccessibilityDelegate(zeile, null) }
            if (i > 0) tafel.addView(View(context).apply { setBackgroundColor(s.linie) }, LinearLayout.LayoutParams(MATCH, maxOf(1, dp.toInt())))
            tafel.addView(zeile, LinearLayout.LayoutParams(MATCH, WRAP))
        }
        dazu(tafel, 0.5)
        if (alles && r.unterschrift) {
            dazu(zeile(
                ueberschrift(text(t("unterschrift") + w.wr?.let { " – ${it.name}" }.orEmpty(), 1.1, s.tinte, true)) to LinearLayout.LayoutParams(0, WRAP, 1f),
                Taste(context, s, 0.7, 0.9, 2.6).apply { text = t("unterschriftNeu"); setPadding(s.e(0.8), 0, s.e(0.8), 0); faerbe(s.flaeche, s.akzent, s.akzent); setOnClickListener { w.unterschreibe(emptyList()) } } to LinearLayout.LayoutParams(WRAP, WRAP),
            ), 0.9)
            val feld = Unterschriftsfeld(context, s, w.striche, (height * 0.45).toInt()) { w.unterschreibe(it) }
            feld.contentDescription = t("unterschrift")
            immer += { feld.setze(w.striche) }
            dazu(FrameLayout(context).apply { addView(feld, LayoutParams(MATCH, WRAP, Gravity.CENTER_HORIZONTAL)) }, 0.4)
            leise(t("unterschriftHinweis"), false)
        }
        val senden = knopf(t("absenden"), HAUPT) { w.frageAbsenden() }
        immer += { senden.frei(w.kannAbsenden); senden.beschrifte(t(if (alles && w.unterschriftFehlt) "unterschriftFehlt" else "absenden")) }
        val teile = mutableListOf<Pair<View, LinearLayout.LayoutParams>>()
        if (!alles) teile += knopf(t("zurWertung"), NORMAL) { w.zeigeWertung() } to LinearLayout.LayoutParams(0, WRAP, 1f).apply { rightMargin = s.e(0.5) }
        teile += senden to LinearLayout.LayoutParams(0, WRAP, 1f)
        fuss.addView(zeile(*teile.toTypedArray()), LinearLayout.LayoutParams(MATCH, WRAP))
    }

    // --- Dialoge ----------------------------------------------------------------------------------------------------
    private class Dialogknopf(val text: String, val art: Int, val tu: () -> Unit)

    fun frage(f: Rueckfrage) {
        dialogbau = {
            val zeilen = f.zeilen.map { text(t(it), 1.0, s.tinte) }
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
        val anzeige = mitte(text(n.text, 1.6, s.tinte, true)).apply { background = s.flaeche(s.flaeche, s.akzent, 0.5); accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE }
        fun taste(x: String, tu: () -> Unit) = Taste(context, s, 0.8, 1.35, 2.9).apply {
            text = x
            faerbe(s.flaeche, s.linie, s.tinte, dick = 1f)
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
        val kopf = ueberschrift(text(titel, 1.1, s.tinte, true))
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
            background = s.flaeche(s.flaeche, radius = 1.0)
            setPadding(s.e(1.1), s.e(if (quer) 0.8 else 1.1), s.e(1.1), s.e(if (quer) 0.8 else 1.1))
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
            setBackgroundColor(Color.argb(140, 10, 14, 20))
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
                teile += text(titel, 1.0, s.leise)
                teile += Raster(context, moeglich.size, 0, s.e(0.4)).apply {
                    for ((x, name) in moeglich) addView(Taste(context, s, 0.6, 1.0, 2.8, true).apply { text = name; waehle(x == jetzt, s.papier); setOnClickListener { setze(x); zeichne(); dialogbau?.invoke() } })
                }
            }
            wahl(t("sprache"), w.sprache, listOf("de" to "Deutsch", "en" to "English")) { w.sprache = it }
            wahl(t("schrift"), e.schrift, listOf(1 to "A", 2 to "A+", 3 to "A++")) { e.schrift = it }
            wahl(t("farben"), e.schema, listOf("auto" to t("auto"), "hell" to t("hell"), "dunkel" to t("dunkel"))) { e.schema = it }
            val summen = w.summen
            if (summen.isNotEmpty()) teile += text(t("pruefsummen"), 1.0, s.leise)
            for (x in summen) teile += zeile(
                text("${texte.name(w.sprache, x.turnier, x.turnierEn)} · ${texte.name(w.sprache, x.name, x.nameEn)}", 1.0, s.tinte) to LinearLayout.LayoutParams(0, WRAP, 1f),
                text("${x.zahl}", 1.0, s.tinte, true) to LinearLayout.LayoutParams(WRAP, WRAP).apply { leftMargin = s.e(0.6) },
            )
            val knoepfe = mutableListOf(Dialogknopf(t("schliessen"), HAUPT) {})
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

    // --- Bausteine ---------------------------------------------------------------------------------------------------------
    private fun schrift(v: TextView, groesse: Double, farbe: Int, fett: Boolean) = v.apply {
        setTextSize(TypedValue.COMPLEX_UNIT_PX, s.e(groesse).toFloat())
        setTextColor(farbe)
        if (fett) typeface = Typeface.create(typeface, Typeface.BOLD)
    }
    private fun text(x: String, groesse: Double, farbe: Int, fett: Boolean = false): TextView = schrift(TextView(context), groesse, farbe, fett).apply { text = x }
    private fun TextView.einzeilig() { maxLines = 1; ellipsize = android.text.TextUtils.TruncateAt.END }
    private fun ueberschrift(v: TextView) = v.apply { ViewCompat.setAccessibilityHeading(this, true) }
    private fun knopf(x: String, art: Int, tu: () -> Unit) = Taste(context, s, 0.7, 1.0, 3.1).apply {
        text = x
        setPadding(s.e(0.9), s.e(0.4), s.e(0.9), s.e(0.4))
        when (art) { HAUPT -> faerbe(s.akzent, s.akzent, s.aufAkzent); GEFAHR -> faerbe(s.flaeche, s.fehler, s.fehler); else -> faerbe(s.flaeche, s.akzent, s.akzent) }
        setOnClickListener { tu() }
    }
    private fun spalte(vararg v: View) = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL; v.forEach { addView(it, LinearLayout.LayoutParams(MATCH, WRAP)) } }
    private fun zeile(vararg v: Pair<View, LinearLayout.LayoutParams>) = LinearLayout(context).apply { gravity = Gravity.CENTER_VERTICAL; isBaselineAligned = false; v.forEach { (x, p) -> addView(x, p) } }
    private fun festBreit(b: Double, h: Double) = LinearLayout.LayoutParams(s.e(b), s.e(h))
    private fun dazu(v: View, abstand: Double = 0.0) { inhalt.addView(v, LinearLayout.LayoutParams(MATCH, WRAP).apply { topMargin = s.e(abstand) }) }
    private fun gross(x: String, mittig: Boolean = true) = dazu(ueberschrift(text(x, 1.35, s.tinte, true)).apply { if (mittig) gravity = Gravity.CENTER }, 0.4)
    private fun leise(x: String, mittig: Boolean) = text(x, 1.0, s.leise).also { if (mittig) it.gravity = Gravity.CENTER; dazu(it, 0.4) }
    private fun erledigt(tu: () -> Unit) { dazu(View(context), 1.2); tu() }
    private fun meldung(x: Satz, art: String): TextView = text(t(x), 1.0, if (art == "fehler") s.fehler else s.tinte, art == "fehler").apply {
        background = if (art == "fehler") s.flaeche(s.fehlerFlaeche, s.fehler, 0.6, 1f) else s.flaeche(s.warnFlaeche, s.warn, 0.6, 1f)
        setPadding(s.e(0.9), s.e(0.6), s.e(0.9), s.e(0.6))
        accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE
    }.also { dazu(it, 0.4) }

    private companion object {
        const val MATCH = ViewGroup.LayoutParams.MATCH_PARENT
        const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT
        const val HAUPT = 0
        const val NORMAL = 1
        const val GEFAHR = 2
        const val DIALOGSPERRE_MS = 500L
    }
}
