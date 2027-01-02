package de.tanzturnier.digi

import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.io.File

/** Dateien aus tests/, die beide Apps und die Webseite teilen. */
fun gemeinsam(name: String): Nachricht = jsonKarte(File("../../../tests/$name").readText())!!

/** Gegenstück: mobil/ios/Tests/WertungTests.swift, gleiche Fälle aus denselben Dateien. Gespeichert wird in echten Dateien. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class WertungTest {
    @get:Rule val ordner = TemporaryFolder()

    @Test fun regeln() {
        val faelle = liste(gemeinsam("digi-regeln.json")["faelle"]).map { karte(it)!! }
        val texte = Texte(jsonKarte(File("../../gemeinsam/wertung.json").readText())!!)
        for (f in faelle) {
            fun runde(n: Any?) = Runde(karte(n)!!)
            fun bogen(n: Any?) = Bogen.lies(karte(n)!!)
            val r = f["runde"]?.let { runde(it) }
            val b = f["bogen"]?.let { bogen(it) }
            val tanz = zahl(f["tanz"]) ?: 0
            val ist: Any = when (f["op"]) {
                "pruefsumme" -> Regeln.pruefsumme(listOf(r!! to b!!)) ?: -1
                "pruefsummeAjs" -> {
                    val runden = liste(f["runden"]).map { runde(karte(it)!! + ("taenzeGesamt" to liste(f["runden"]).size)) }
                    Regeln.pruefsumme(runden.zip(liste(f["boegen"]).map { x -> bogen(x).apply { abgesendet = true } })) ?: -1
                }
                "kreuzStand" -> Regeln.kreuzStand(r!!, b!!, tanz).let { mapOf("n" to it.n, "v" to it.v, "ok" to it.ok) }
                "platzStand" -> Regeln.platzStand(r!!, b!!, tanz).let { mapOf("n" to it.n, "vergeben" to it.vergeben, "doppelt" to it.doppelt, "fehlt" to it.fehlt, "ok" to it.ok) }
                "platzAussage" -> texte.text("de", Regeln.platzStand(r!!, b!!, tanz).aussage)
                "fest" -> r!!.taenze.indices.map { Regeln.istFest(r, b!!, it) }
                "offenerTanz" -> Regeln.offenerTanz(r!!, b!!, zahl(f["ab"])!!)
                "ajsHeat" -> Regeln.ajsHeat(r!!, b!!)
                "ajsOffen" -> Regeln.ajsOffen(r!!, b!!, Regeln.heats(r, 0)[zahl(f["heat"])!!]).map { listOf(it.nr, it.k + 1) }
                "kreuz" -> { Regeln.wechsleKreuz(r!!, b!!, 0, zahl(f["nr"])!!); listOf(b.werte[0], b.lifts) }
                "lift" -> { Regeln.wechsleLift(r!!, b!!, 0, zahl(f["nr"])!!); listOf(b.werte[0], b.lifts) }
                "ajsUnklar" -> Regeln.ajsUnklar(r!!, b!!).map { listOf(it.k + 1, it.wert, it.nummern, it.waehlen) }
                "ajsWaehle" -> { Regeln.ajsWaehle(r!!, b!!, Regeln.ajsUnklar(r, b)[0], zahlen(f["nummern"])); listOf(b.werte, b.werte2) }
                "ajsBelegt" -> Regeln.ajsBelegt(r!!, b!!, AjsFeld(zahl(f["nr"])!!, zahl(f["spalte"])!! - 1), zahl(f["wert"])!!)
                "ajsAusreisser" -> Regeln.ajsAusreisser(r!!, b!!).map { listOf(it.nr, it.k + 1) }
                "ajsBekannt" -> r!!.bekannt
                "ajsTeile" -> Regeln.ajsTeile(r!!.ajs!!)
                "unterschrift" -> Regeln.unterschriftGueltig(tafel(f["striche"]))
                "punktsummen" -> Regeln.punktsummen(r!!, b!!)
                "punkteOffen" -> Regeln.punkteOffen(r!!, b!!).map { listOf(it.nr, it.gebiet) }
                "punktvorschlag" -> Regeln.punktvorschlag(r!!, b!!).let { mapOf("werte" to it.werte, "gleich" to it.gleich) }
                "punktmaengel" -> Regeln.punktmaengel(r!!, b!!).map { texte.text("de", it) }
                "abweichungen" -> Regeln.abweichungen(r!!, b!!).map { texte.text("de", it) }
                "kreuzhinweise" -> Regeln.kreuzhinweise(r!!, b!!, tanz).map { texte.text("de", it) }
                "absendefrage" -> Regeln.absendefrage(r!!, b!!, liste(f["warnungen"]).map { wort(it) }).let { (pruefen, zeilen) -> mapOf("pruefen" to pruefen, "zeilen" to zeilen.map { texte.text("de", it) }) }
                "maengel" -> Regeln.maengel(r!!, b!!).map { texte.text("de", it) }
                "uebernimmPunkte" -> { Regeln.uebernimmPunkte(r!!, b!!); b.werte }
                "uebernimmMerk" -> { Regeln.uebernimmMerk(r!!, b!!, tanz, zahl(f["punkte"])!!); b.werte[tanz] }
                "gleicheAb" -> {
                    val hinweis = b!!.gleicheAb(r!!) ?: ""
                    mapOf("hinweis" to hinweis, "werte" to b.werte, "revision" to b.revision, "abgesendet" to b.abgesendet,
                        "ausstehend" to b.ausstehend, "fest" to b.fest, "unterschrift" to b.unterschrift)
                }
                "auffuellbar" -> Regeln.auffuellbar(r!!, b!!, tanz)
                "merken" -> {
                    val nr = zahl(f["nr"])!!
                    val folge = listOf(b!!.merkpunkte(tanz, nr)) + List(zahl(f["mal"])!!) { b.merkeWeiter(tanz, nr); b.merkpunkte(tanz, nr) }
                    mapOf("folge" to folge, "merk" to b.merk, "werte" to b.werte, "revision" to b.revision)
                }
                else -> throw AssertionError("unbekannt: ${f["op"]}")
            }
            assertEquals("${f["op"]}: ${f["name"]}", f["erwartet"], ist)
        }
        assertTrue(faelle.size >= 63)
    }

    @Test fun ablauf() {
        val datei = gemeinsam("digi-ablauf.json")
        val faelle = liste(datei["faelle"]).map { karte(it)!! }
        val fehler = faelle.mapNotNull { f ->
            try { Spiel(karte(datei["runden"])!!, Dateiablage(ordner.newFolder()), f["name"] as String).spiele(liste(f["schritte"]).map { liste(it) }); null } catch (e: AssertionError) { e.message }
        }
        assertEquals("", fehler.joinToString("\n"))
        assertTrue(faelle.size >= 69)
    }

    @Test fun dateienUeberstehenSchaeden() {
        val w = ordner.newFolder()
        val a = Dateiablage(w)
        assertTrue(a.schreib("r/4/bogen//x..y", mapOf("n" to 1, "leer" to null, "t" to listOf(listOf(1, 2)))))
        assertTrue(a.schreib("r/4/bogen/v 1/k", mapOf("n" to 2)))
        assertEquals(mapOf("n" to 1, "leer" to null, "t" to listOf(listOf(1, 2))), a.lies("r/4/bogen//x..y"))
        assertEquals(listOf("r/4/bogen//x..y"), a.namen("r/4/bogen//"))
        assertEquals(listOf("r/4/bogen/v 1/k"), a.namen("r/4/bogen/v 1/"))
        assertNull(a.lies("r/4/bogen/v2/k"))
        // Abgerissen beim Schreiben: Der alte Inhalt gilt weiter.
        val datei = w.walk().first { it.name == "_k.json" }
        File(datei.path + ".new").writeText("{\"n\":")
        assertEquals(2, a.lies("r/4/bogen/v 1/k")!!["n"])
        datei.writeText("kein JSON")
        assertNull(a.lies("r/4/bogen/v 1/k"))
        // Kein Platz oder keine Rechte: Es wird gemeldet, nicht verschwiegen.
        val zu = File(w, "datei").apply { writeText("") }
        assertFalse(Dateiablage(zu).schreib("a", mapOf("n" to 1)))
    }

    @Test fun altesVerschwindetUngesendetesBleibt() {
        val w = ordner.newFolder()
        val a = Dateiablage(w)
        a.schreib("r/4/bogen/v/da", mapOf("revision" to 2, "gesendet" to 2))
        a.schreib("r/4/bogen/v/offen", mapOf("revision" to 2, "gesendet" to 1))
        a.schreib("r/sitzung", mapOf("sitzung" to "s"))
        val jetzt = System.currentTimeMillis()
        a.raeumeAuf(jetzt + 86_400_000L)
        assertEquals(2, a.namen("r/4/bogen/v/").size)
        a.raeumeAuf(jetzt + 40 * 86_400_000L)
        assertEquals(listOf("r/4/bogen/v/offen"), a.namen("r/4/bogen/v/"))
        assertNotNull(a.lies("r/sitzung"))
    }

    /** Entwürfe aus dem Speicher der alten Webseite: nur Ungesendetes, mit Runde und Veranstaltung. */
    @Test fun altbestand() {
        val a = Dateiablage(ordner.newFolder())
        val zu = "\"runde\":{\"veranstaltung\":\"v1\",\"turnierId\":7,\"runde\":0,\"tanz\":null,\"abdruck\":\"[\\\"kreuze\\\",[11,12,13],[\\\"Tango\\\",\\\"Quickstep\\\"]]\"}"
        val alt = mapOf(
            "tz-digi-bogen:4:k" to "{\"werte\":[[1,0,0],[0,0,0]],\"revision\":3,\"gesendet\":2,$zu}",
            "tz-digi-bogen:4:da" to "{\"werte\":[[1,0,0],[0,0,0]],\"revision\":3,\"gesendet\":3,$zu}",
            "tz-digi-bogen:4:kaputt" to "{", "tz-digi-schrift" to "2",
            "tz-digi-wr" to "{\"id\":4,\"kennung\":\"A\",\"name\":\"Erika Muster\"}", "tz-digi-sitzung" to "\"s\"", "tz-digi-aktiv" to "\"k\"",
        )
        assertEquals(1, Altbestand.uebernimm(alt, a, "r"))
        assertEquals(0, Altbestand.uebernimm(alt, a, "r"))
        val b = Bogen.lies(a.lies("r/4/bogen/v1/k")!!)
        assertEquals(listOf(listOf(1, 0, 0), listOf(0, 0, 0)), b.werte)
        assertEquals(Runde(karte(karte(gemeinsam("digi-ablauf.json")["runden"])!!["k"])!!).abdruck, b.abdruck)
        assertTrue(b.offen)
        assertEquals("s", a.lies("r/sitzung")!!["sitzung"])
        assertNull(a.lies("r/4/bogen/v1/da"))
    }

    /** Ein Bogen ohne Merkpunkte sieht gespeichert aus wie bisher; mit ihnen übersteht er Schreiben und Lesen. */
    @Test fun merkpunkteWerdenGespeichert() {
        val a = Dateiablage(ordner.newFolder())
        val b = Bogen(mutableListOf(mutableListOf(1, 0)))
        assertFalse("merk" in b.alsJson())
        repeat(3) { b.merkeWeiter(1, 12) }
        a.schreib("b", b.alsJson())
        val neu = Bogen.lies(a.lies("b")!!)
        assertEquals(mapOf("1:12" to 3), neu.merk)
        assertEquals(listOf(listOf(1, 0)), neu.werte)
        assertEquals(0, neu.revision)
        assertFalse("nichts zu senden", neu.offen)
        neu.merkeWeiter(1, 12)
        assertFalse("merk" in neu.alsJson())
    }

    /** Gleiche Texte in beiden Sprachen und dieselben Platzhalter. */
    @Test fun texte() {
        val alle = jsonKarte(File("../../gemeinsam/wertung.json").readText())!!
        val t = Texte(alle)
        assertEquals("Tango: 2 von 3 Kreuzen", t.text("de", Satz("kreuze", 2, 3).bei(Tanz("Tango", "Tango", emptyList(), emptySet(), null))))
        assertEquals("Error: The marks have already been submitted. Changes only after release at the competition computer.", t.text("en", Satz("fehlerAllgemein", Satz("f_abgesendet", "x"))))
        assertEquals("Fehler: vom Rechner \$1", t.text("de", Satz("fehlerAllgemein", Satz("f_neu", "vom Rechner \$1"))))
    }
}

/** Spielt die Schritte aus tests/digi-ablauf.json: Netz, Zeit und Bildschirm sind nachgestellt. */
private class Spiel(private val runden: Nachricht, private val ablage: Ablage, private val fall: String) : Wertungsumgebung {
    private class Anfrage(val was: String, val koerper: Nachricht?, val fertig: (Antwort) -> Unit)
    private var zeit = 0L
    private var an = true
    private val offen = mutableListOf<Anfrage>()
    private var dialog: Rueckfrage? = null
    private var start: Any? = "-"
    private var w = neu()

    private fun neu(): Wertung { start = "-"; dialog = null; offen.clear(); return Wertung(this, ablage, "r", "G", "de") }
    override fun jetzt() = zeit
    override fun zeichne() {}
    override fun frage(f: Rueckfrage) { dialog = f }
    override fun zurStartseite(text: Satz?) { assertEquals("$fall: einmal", "-", start); start = text?.schluessel }
    override fun anfrage(methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit) {
        assertEquals("$fall: $pfad braucht eine Sitzung", pfad != "anmelden", sitzung != null)
        // Auch der nachgestellte Rechner bekommt, was über das Netz ginge.
        offen += Anfrage("$methode ${pfad.substringBefore('?')}", koerper?.let { jsonKarte(org.json.JSONObject(it).toString()) }, fertig)
        if (!an) keineAntwort()
    }
    private fun keineAntwort() { while (offen.isNotEmpty()) offen.removeAt(0).fertig(Antwort(0)) }

    private fun runde(x: Any?): Nachricht = if (x is List<*>) karte(runden[x[0]])!! + karte(x[1])!! else karte(runden[x])!!
    private fun antworte(teil: String, status: Int, json: Nachricht) {
        val a = offen.firstOrNull { it.was.endsWith(teil) } ?: throw AssertionError("$fall: keine Anfrage $teil offen, nur ${offen.map { it.was }}")
        offen.remove(a)
        a.fertig(if (status < 0) Antwort(0, fremd = true) else Antwort(status, if ("runden" in json) json + ("runden" to liste(json["runden"]).map { runde(it) }) else json))
    }

    fun spiele(schritte: List<List<Any?>>) = schritte.forEachIndexed { i, s ->
        try { schritt(s) } catch (e: Throwable) { throw AssertionError("$fall, Schritt ${i + 1} $s: ${e.message}", e) }
    }
    private fun schritt(s: List<Any?>) {
        fun n(i: Int) = zahl(s[i])!!
        when (s[0]) {
            "start" -> w.starte(s[1] as String?)
            "neu" -> w = neu()
            "neustart" -> { w = neu(); w.starte(null) }
            "schliesse" -> w.schliesse()
            "antwort" -> antworte(s[1] as String, n(2), karte(s[3])!!)
            "netz" -> { an = s[1] == "an"; if (!an) keineAntwort() }
            "zeit" -> { zeit += n(1); w.takt() }
            "kreuz" -> w.kreuz(n(1))
            "platz" -> w.platz(n(1), n(2))
            "merke" -> w.merke(n(1))
            "merkKreuze" -> w.merkKreuze(n(1))
            "paarFehlt" -> w.paarFehlt()
            "nummer" -> (s[1] as String).forEach { dialog!!.nummer!!.ziffer(it.digitToInt()) }
            "ajsGanze" -> w.ajsTippeGanze(n(1))
            "ajsTeil" -> w.ajsTippeTeil(n(1))
            "liftWerten" -> w.liftWerten()
            "lift" -> w.lift(n(1))
            "feld" -> w.waehleFeld(AjsFeld(n(1), if (s[2] as Boolean) 1 else 0))
            "punktfeld" -> w.waehlePunktfeld(Punktfeld(n(1), n(2)))
            "punkte" -> liste(s[1]).forEach { w.punkte(zahl(it)!!) }
            "punkteWeiter" -> w.punkteWeiter()
            "punkteAendern" -> w.aenderePunkte()
            "heat" -> w.waehleHeat(n(1))
            "bestaetige" -> w.bestaetige()
            "unterschreibe" -> w.unterschreibe(tafel(s[1]))
            "absenden" -> w.frageAbsenden()
            "fertig" -> w.kehreZurueck()
            "zurueck" -> w.geheZurueck()
            "knopf" -> { val d = dialog!!; dialog = null; d.knoepfe.first { it.text.schluessel == s[1] }.tu() }
            "pin" -> (s[1] as String).forEach { w.ziffer(it.digitToInt()) }
            "neuAnmelden" -> w.neuAnmelden()
            "abmelden" -> w.abmelden()
            "tanz" -> w.waehleTanz(n(1))
            "zumStart" -> w.zeigeStart()
            "naechste" -> w.naechsteRunde()
            "sprache" -> w.sprache = s[1] as String
            "soll" -> karte(s[1])!!.forEach { (k, soll) -> pruefe(k, soll) }
            else -> throw AssertionError("unbekannter Schritt")
        }
    }

    private fun pruefe(k: String, soll: Any?) {
        val r = w.gezeigteRunde
        val b = r?.takeIf { it.bekannt }?.let { w.bogen(it) }
        if (k == "koerper") { val ist = offen.last().koerper!!; for ((f, x) in karte(soll)!!) assertEquals("koerper.$f", x, ist[f]); return }
        assertEquals(k, soll, when (k) {
            "ansicht" -> w.ansicht.name.lowercase()
            "offen" -> offen.map { it.was }
            "start" -> start
            "freigabe" -> r?.freigabe
            "naechste" -> w.hatNaechste
            "tanz" -> w.tanz
            "heat" -> w.heat
            "feld" -> w.feld?.let { listOf(it.nr, it.k == 1) }
            "punktfeld" -> w.punktfeld?.let { listOf(it.nr, it.gebiet) }
            "punkte" -> b?.punkte
            "werte" -> b?.werte
            "merk" -> b?.merk
            "lifts" -> b?.lifts
            "ajsGanze" -> w.feld?.let { w.ajsGanze(it) }
            "liftAn" -> w.liftAn
            "fest" -> b?.fest
            "revision" -> b?.revision
            "gesendet" -> b?.gesendet
            "abgesendet" -> b?.abgesendet
            "rest" -> w.restBisRueckkehr
            "kannZurueck" -> w.kannZurueck
            "summe" -> r?.let { w.summe(it) } != null
            "uhr" -> w.uhr?.text
            "dialog" -> dialog?.titel?.schluessel
            "hauptknopf" -> dialog?.knoepfe?.firstOrNull { it.art == Rueckfrage.Art.HAUPT }?.text?.schluessel
            "dialogzeilen" -> dialog?.zeilen?.map { it.schluessel }
            "dialogtexte" -> dialog?.zeilen?.map { TEXTE.text("de", it) }
            "hinweis" -> r?.let { w.hinweis(it) }?.schluessel
            "warnung" -> w.warnung?.schluessel
            "tippGesperrt" -> w.tippGesperrt
            "wartetext" -> w.wartetext.schluessel
            "verbindung" -> w.verbindungstext.schluessel
            "meldung" -> w.meldung?.schluessel
            "version" -> w.versionstext?.schluessel
            "sprache" -> w.sprache
            "wr" -> w.wr?.name
            "kannBestaetigen" -> w.kannBestaetigen
            "kannAbsenden" -> w.kannAbsenden
            "letzterHeat" -> w.letzterHeat
            "unterschriftFehlt" -> w.unterschriftFehlt
            else -> throw AssertionError("unbekannte Prüfung")
        })
    }
    private companion object { val TEXTE = Texte(jsonKarte(File("../../gemeinsam/wertung.json").readText())!!) }
}
