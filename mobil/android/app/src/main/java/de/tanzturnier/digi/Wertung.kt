// Ablauf einer Wertung ohne Android und ohne Netz: Anmelden, Auftrag, Eingaben, Entwurf, Abgleich, Absenden, Korrektur,
// Ende der Runde (docs/digitale-wertung.md, „Verhalten des Geräts“). Vorlage: src/server/web/digi/digi.js.
// Gegenstück: mobil/ios/Digi/Wertung.swift, gleiche Regeln; gemeinsame Testfälle: tests/digi-ablauf.json.
package de.tanzturnier.digi

import java.security.SecureRandom

/** Schnittstelle /api/digi/v<N>, die diese App spricht. Meldet der Turnierrechner eine andere, ist eine Seite zu alt. */
const val SCHNITTSTELLE = 1
const val ABGLEICH_MS = 3_000L
const val KONTAKT_MS = 9_000L       // so lange gilt die Verbindung nach der letzten Antwort als da
const val RUECKKEHR_MS = 10_000L    // von der Quittung zur Startseite
const val DOPPELTIPP_MS = 600L

/** Antwort des Turnierrechners; Status 0 = keine. [fremd] = Zertifikat passt nicht zum Fingerabdruck. */
class Antwort(val status: Int, val json: Nachricht = emptyMap(), val fremd: Boolean = false) {
    val fehler get() = wort(json["fehler"])
    /** Später noch einmal: keine Antwort oder der Rechner ist gerade nicht in der Lage. */
    val spaeter get() = status == 0 || status >= 500
}

/** Rückfrage oder Hinweis über der Maske. Ohne Knopf [art] „haupt“ ist keiner vorbelegt. Darunter [nummer]: Ziffern für eine Startnummer. */
class Rueckfrage(val titel: Satz, val zeilen: List<Satz>, val knoepfe: List<Knopf>, val nummer: Nummernfeld? = null) {
    class Knopf(val text: Satz, val art: Art, val tu: () -> Unit)
    enum class Art { HAUPT, NORMAL, GEFAHR }
}

/** Eine getippte Startnummer, höchstens vier Stellen. */
class Nummernfeld {
    var text = ""; private set
    val zahl get() = text.toIntOrNull()
    fun ziffer(z: Int) { if (text.length < 4 && (z > 0 || text.isNotEmpty())) text += z }
    fun loesche() { text = text.dropLast(1) }
}

/** Dauerhafter Speicher; jeder Eintrag ist nach der Rückkehr geschrieben. false = ging nicht. */
interface Ablage {
    fun lies(name: String): Nachricht?
    fun schreib(name: String, inhalt: Nachricht): Boolean
    fun weg(name: String)
    fun namen(praefix: String): List<String>
}

interface Wertungsumgebung {
    fun jetzt(): Long
    fun anfrage(methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit)
    fun zeichne()
    fun frage(f: Rueckfrage)
    /** Diese Wertung ist zu Ende; das Objekt tut danach nichts mehr. */
    fun zurStartseite(text: Satz?)
}

data class Wertungsrichter(val id: Int, val kennung: String, val name: String, val sprache: String) {
    constructor(n: Nachricht) : this(zahl(n["id"]) ?: 0, wort(n["kennung"]), wort(n["name"]), wort(n["sprache"]))
    fun alsJson(): Nachricht = mapOf("id" to id, "kennung" to kennung, "name" to name, "sprache" to sprache)
}

data class Summe(val turnierId: Int, val runde: Int, val zahl: Int, val turnier: String, val turnierEn: String, val name: String, val nameEn: String) {
    constructor(n: Nachricht) : this(zahl(n["turnierId"]) ?: 0, zahl(n["runde"]) ?: 0, zahl(n["zahl"]) ?: 0, wort(n["turnier"]), wort(n["turnierEn"]), wort(n["name"]), wort(n["nameEn"]))
    fun alsJson(): Nachricht = mapOf("turnierId" to turnierId, "runde" to runde, "zahl" to zahl, "turnier" to turnier, "turnierEn" to turnierEn, "name" to name, "nameEn" to nameEn)
}

/** Was die Maske zeigt. */
enum class Ansicht { VERBINDET, ANMELDUNG, VERDRAENGT, VERSION, WARTEN, GEAENDERT, UNBEKANNT, START, PUNKTE, KREUZE, PLAETZE, AJS, UEBERSICHT, ABGESENDET }
enum class Verbindung { AN, AUS, UNKLAR }
data class Uhr(val sekunden: Int) {
    val text get() = "${sekunden / 60}:${"${sekunden % 60}".padStart(2, '0')}"
    val rot get() = sekunden <= 15
    val bestaetigen get() = sekunden <= 10
}

/**
 * Eine Wertung an einem Turnierrechner, vom Schein bis zur Rückkehr zur Startseite.
 * [rechner] trennt den Speicher: der Fingerabdruck, damit eine neue Adresse oder ein neuer Port nichts ändert.
 */
class Wertung(
    private val u: Wertungsumgebung, private val ablage: Ablage, private val rechner: String, private val geraet: String, private val geraetesprache: String,
    /** Übung ohne Turnierrechner (Training.kt): Abmelden gibt es nicht, zurück geht es zur Übersicht. */
    val training: Boolean = false,
) {
    private var sitzung: String? = null
    private var filmsitzung: String? = null    // Schlüssel des QR-Films: die letzte Sitzung, auch wenn sie nicht mehr gilt
    var wr: Wertungsrichter? = null; private set
    var veranstaltung = ""; private set
    private var kennung = ""                    // der Veranstaltung; trennt gleiche Nummern verschiedener Turniere
    var runden = emptyList<Runde>(); private set
    private var auftrag: Nachricht? = null      // wie gespeichert
    private val boegen = HashMap<String, Bogen>()
    private var aktiv: String? = null           // Freigabe der gewählten Runde
    private var gesendet: Triple<Int, Int, String>? = null // zuletzt in dieser Sitzung abgesendet: Turnier, Runde, Freigabe
    private var sprachwahl: Pair<String, String>? = null   // wofür, Sprache
    var tanz = 0; private set
    var heat = 0; private set
    private var startseite = false              // Startseite der Runde, bis der erste Tanz geöffnet ist
    var feld: AjsFeld? = null; private set      // darein schreibt die AJS-Tastatur
    private val ganze = HashMap<AjsFeld, Int>() // ganze Zahl getippt, der Bruchteil fehlt noch: zählt nicht als Wert und wird nicht gesendet
    private var blatt: Pair<String, Int>? = null // AJS 24: Freigabe und Heat, zum Ändern noch einmal geöffnet
    /** Getroffene Wahl an der Grenze, bis zum Absenden zurückzunehmen, solange die Werte noch die der Wahl sind. */
    class Grenzrueck(val x: AjsUnklar, val gewaehlt: List<Int>, val vorher: List<Int>, val nachher: List<Int>)
    private val grenzrueck = mutableMapOf<Pair<String, Int>, Grenzrueck>()
    private var grenzwahl: Pair<AjsUnklar, List<Int>>? = null // AJS 24: an der Grenze schon angetippt, solange noch Paare fehlen
    private var punkteingabe: String? = null    // Formation: Freigabe, deren Punkteingabe offen ist
    var punktfeld: Punktfeld? = null; private set // darein schreibt die Punkttastatur
    var striche = listOf<List<Int>>(); private set
    private val hinweise = HashMap<String, String>()
    private val uhren = HashMap<String, Long>()
    private var vorgegeben = ""                 // Freigabe, die der Turnierrechner vorgibt
    private var rueckkehr = 0L
    private var verdraengt = false
    private var meldetAn = false
    var meldung: Satz? = null; private set      // auf der Anmeldeseite
    var pin = ""; private set
    private var versionsfehler: String? = null
    var fremd = false; private set
    var speicherfehler = false; private set
    private var online = false
    private var gescheitert = false             // letzte Anfrage blieb ohne Antwort
    private var kontakt = 0L
    private var naechster = 0L
    private var zu = false
    private var letzterTipp = -DOPPELTIPP_MS
    var akku: Pair<Int, Boolean>? = null

    // --- Beginn und Ende ---------------------------------------------------------------------
    /** Mit [schein] neu anmelden, sonst dort weiter, wo die App zuletzt war: auch ohne Turnierrechner. */
    fun starte(schein: String?) {
        if (schein != null) { melde(mapOf("schein" to schein), false); return }
        val s = ablage.lies("$rechner/sitzung")
        sitzung = wort(s?.get("sitzung")).ifEmpty { null }
        filmsitzung = wort(s?.get("filmsitzung")).ifEmpty { null } ?: sitzung // ältere Fassungen merken sie nicht getrennt
        wr = karte(s?.get("wr"))?.let { Wertungsrichter(it) }
        aktiv = wort(s?.get("aktiv")).ifEmpty { null }
        gesendet = karte(s?.get("gesendet"))?.let { Triple(zahl(it["turnierId"]) ?: 0, zahl(it["runde"]) ?: 0, wort(it["freigabe"])) }
        sprachwahl = karte(s?.get("sprachwahl"))?.let { wort(it["fuer"]) to wort(it["sprache"]) }
        verdraengt = s?.get("verdraengt") == true
        wr?.let { w -> ablage.lies("$rechner/${w.id}/auftrag")?.let { setzeAuftrag(it) } }
        startseite = unberuehrt
        zeige()
        gleicheAb()
    }

    /** Die Turnierleitung verlässt die Wertung. Alles bleibt gespeichert. */
    fun schliesse() { zu = true }

    private fun merkeSitzung() = schreib("$rechner/sitzung", mapOf(
        "sitzung" to sitzung, "filmsitzung" to filmsitzung, "wr" to wr?.alsJson(), "aktiv" to aktiv, "verdraengt" to verdraengt,
        "gesendet" to gesendet?.let { mapOf("turnierId" to it.first, "runde" to it.second, "freigabe" to it.third) },
        "sprachwahl" to sprachwahl?.let { mapOf("fuer" to it.first, "sprache" to it.second) },
    ))
    private fun schreib(name: String, inhalt: Nachricht) { speicherfehler = !ablage.schreib(name, inhalt) }

    fun takt() {
        if (zu) return
        if (u.jetzt() >= naechster) gleicheAb()
        pruefeRueckkehr()
        if (warntOhne != gezeigtOhne) zeige() // die Karenz läuft auch ohne Antwort ab
    }

    // --- Bögen ----------------------------------------------------------------------------------
    private fun ort(freigabe: String) = "$rechner/${wr?.id ?: 0}/bogen/$kennung/$freigabe"
    fun bogen(r: Runde): Bogen = boegen.getOrPut(r.freigabe) {
        ablage.lies(ort(r.freigabe))?.let { Bogen.lies(it) }?.takeIf { it.passtZu(r) } ?: r.leererBogen()
    }
    private fun speichere(r: Runde, b: Bogen) { b.gehoertZu(r); schreib(ort(r.freigabe), b.alsJson()) }

    /** Neu freigegeben, während hier noch etwas zu übertragen war: Der Bogen zieht zur neuen Kennung um. */
    private fun uebernimmAlte() {
        for (name in ablage.namen(ort(""))) {
            if (runden.any { ort(it.freigabe) == name }) continue
            val alt = ablage.lies(name)?.let { Bogen.lies(it) } ?: continue
            if (!alt.ausstehend && !alt.abgesendet && alt.revision == 0) continue
            val neu = runden.find { it.passt && it.turnierId == alt.turnierId && it.runde == alt.runde && it.tanz == alt.tanz } ?: continue
            if (ablage.lies(ort(neu.freigabe)) != null) continue
            if (alt.abdruck == neu.abdruck) {
                if (!alt.offen) continue
                alt.gesendet = 0
                boegen[neu.freigabe] = alt
                speichere(neu, alt)
            } else if ((alt.offen || neu.bogen == null) && behaeltTaenze(neu, alt)) {
                hinweise[neu.freigabe] = "taenzeGeaendert"
            } else {
                // Kam nur ein Paar dazu, hat der Turnierrechner den Bogen schon angepasst; die Merkpunkte kennt nur dieses Gerät.
                if (alt.offen || neu.bogen == null) hinweise[neu.freigabe] = "nichtUebertragen"
                else if (!neu.gleicheTaenze(alt.abdruck)) hinweise[neu.freigabe] = "taenzeGeaendert" // neu zu bestätigen
                if (alt.merk.isNotEmpty() && neu.gleicheTaenze(alt.abdruck)) {
                    val b = neu.leererBogen().apply { merk = alt.merk }
                    boegen[neu.freigabe] = b
                    speichere(neu, b)
                }
            }
            ablage.weg(name)
        }
    }
    /**
     * Nur die Tänze haben sich geändert: Was für die übrigen eingegeben ist, bleibt (wie am Turnierrechner). Zu bestätigen und zu
     * unterschreiben ist neu. Punkte je Gebiet und „L“ hängen an der Stelle des Tanzes, die gibt es dort nicht mehr.
     */
    private fun behaeltTaenze(neu: Runde, alt: Bogen): Boolean {
        val namen = neu.alteTaenze(alt.abdruck) ?: return false
        val stelle = neu.taenze.map { namen.indexOf(it.name) }
        if (neu.istAjs || neu.gebiete.isNotEmpty() || alt.lifts.any { it.isNotEmpty() } || stelle.all { it < 0 } || namen.toSet().size != namen.size || alt.werte.size != namen.size) return false
        val stand = neu.bogen
        if (stand != null && (stand["eigen"] == false || stand["abgesendet"] == true)) return false // ein anderes Gerät hat weitergewertet
        val b = neu.leererBogen()
        stelle.forEachIndexed { t, i -> if (i >= 0) b.werte[t] = alt.werte[i].toMutableList() }
        if (!b.passtZu(neu)) return false
        b.gesendet = zahl(stand?.get("revision")) ?: 0
        b.revision = maxOf(b.gesendet, alt.revision) + 1 // damit dieser Stand gilt und noch hinausgeht
        b.verworfen = zahl(stand?.get("verworfen")) ?: 0
        b.merk = alt.merk.mapNotNull { (k, n) ->
            val t = stelle.indexOf(k.substringBefore(":").toIntOrNull() ?: -2)
            if (t >= 0) "$t:${k.substringAfter(":")}" to n else null
        }.toMap()
        boegen[neu.freigabe] = b
        speichere(neu, b)
        return true
    }

    val aktiveRunde get() = runden.find { it.freigabe == aktiv }
    private val wertbar get() = runden.filter { it.passt && it.bekannt }
    private val ungesendet get() = wertbar.count { bogen(it).offen }
    /** Etwas, das nur dieses Gerät noch loswird. Freigaben, die es am Turnierrechner nicht mehr gibt, halten niemanden fest; ihr Bogen bleibt liegen. */
    private val haeltFest get() = wr != null && ungesendet > 0

    // --- Anmelden und abmelden --------------------------------------------------------------------
    private fun melde(daten: Nachricht, ersetzen: Boolean) {
        meldetAn = true
        meldung = Satz("pruefe")
        zeige()
        u.anfrage("POST", "anmelden", daten + mapOf("geraet" to geraet, "ersetzen" to ersetzen), null) { a ->
            if (zu) return@anfrage
            netz(a)
            val neu = karte(a.json["wertungsrichter"])?.let { Wertungsrichter(it) }
            if (a.status == 200 && neu != null) {
                meldetAn = false
                meldung = null
                pin = ""
                verdraengt = false
                versionsfehler = null
                if (wr?.id != neu.id) {
                    val s = ablage.lies("$rechner/sitzung")
                    val derselbe = zahl(karte(s?.get("wr"))?.get("id")) == neu.id
                    aktiv = if (derselbe) wort(s?.get("aktiv")).ifEmpty { null } else null
                    boegen.clear()
                    runden = emptyList()
                    auftrag = null
                }
                wr = neu
                holtStand = true
                geholt = false
                sitzung = wort(a.json["sitzung"])
                filmsitzung = sitzung
                gesendet = null
                sprachwahl = null
                merkeSitzung()
                zeige()
                gleicheAb()
                return@anfrage
            }
            if (a.fehler == "bereits_angemeldet") {
                meldung = null
                val w = listOf(neu?.kennung.orEmpty(), neu?.name.orEmpty()).filter { it.isNotEmpty() }.joinToString(" – ")
                val belegt = a.json["andererVerbunden"] == true // dort wertet gerade jemand: eher ist die PIN vertippt
                u.frage(Rueckfrage(
                    Satz("uebernehmenTitel"), listOfNotNull(Satz("uebernehmenText", w), Satz("uebernehmenAnderes").takeIf { belegt }),
                    listOf(
                        Rueckfrage.Knopf(Satz("uebernehmen"), if (belegt) Rueckfrage.Art.GEFAHR else Rueckfrage.Art.HAUPT) { melde(daten, true) },
                        Rueckfrage.Knopf(Satz("abbrechen"), if (belegt) Rueckfrage.Art.HAUPT else Rueckfrage.Art.NORMAL) { meldetAn = false; zeige() },
                    ),
                ))
                zeige()
                return@anfrage
            }
            meldetAn = false
            pin = ""
            meldung = when {
                a.fremd -> Satz("fremd")
                a.status == 0 -> Satz("keinServer")
                pruefeVersion(a) -> versionsfehler?.let { Satz(it) }.also { versionsfehler = null }
                else -> when (a.fehler) {
                    "pin_falsch" -> Satz("pinFalsch")
                    "schein_ungueltig" -> Satz("scheinUngueltig")
                    "zu_viele_versuche" -> Satz("zuViele", zahl(a.json["sekunden"]) ?: 30)
                    "geraet_gebunden" -> Satz("f_geraet_gebunden")
                    else -> Satz("fehlerAllgemein", a.status)
                }
            }
            zeige()
        }
    }

    fun ziffer(z: Int) {
        if (meldetAn || pin.length >= 6) return
        pin += z
        meldung = null
        if (pin.length == 6) melde(mapOf("pin" to pin), false) else zeige()
    }
    fun loescheZiffer(alle: Boolean) { pin = if (alle) "" else pin.dropLast(1); zeige() }
    fun neuAnmelden() { verdraengt = false; merkeSitzung(); zeige() }

    fun abmelden() {
        u.anfrage("POST", "abmelden", null, sitzung ?: return) {} // kommt es nicht an, beendet die Meldung der App die Sitzung
        sitzung = null
        filmsitzung = null
        filminhalt = null
        sprachwahl = null
        rueckkehr = 0
        merkeSitzung()
        zeige()
    }

    private fun sitzungVerloren(a: Antwort) {
        sitzung = null
        filminhalt = null
        verdraengt = a.fehler == "verdraengt"
        merkeSitzung()
        zeige()
    }

    // --- Netz -------------------------------------------------------------------------------------
    private fun netz(a: Antwort) {
        gescheitert = a.status == 0
        online = !gescheitert
        fremd = a.fremd
        if (online) kontakt = u.jetzt()
    }

    /** true: App und Turnierrechner sprechen nicht dieselbe Schnittstelle. */
    private fun pruefeVersion(a: Antwort): Boolean {
        if (a.status != 200 && a.fehler != "version" && a.status != 404) return false
        val v = zahl(a.json["version"]) ?: if (a.status == 200 || a.fehler.isEmpty()) 0 else return false
        versionsfehler = when { v == SCHNITTSTELLE -> null; v > SCHNITTSTELLE -> "versionApp"; else -> "versionRechner" }
        return versionsfehler != null
    }

    private var laeuft = false
    private var holtStand = false     // frisch angemeldet: erst den Stand des Turnierrechners holen, dann weiterwerten
    private var geholt = false        // seit Start und Anmeldung kam ein Auftrag: Erst dann sagt Runde.bogen, was der Turnierrechner hat
    private var rechnerfehler = false
    private var nochmal = false

    /** Holt den Auftrag und sendet Entwürfe und Abgaben nach. Läuft alle drei Sekunden und bei jeder Meldung über den WebSocket. */
    fun gleicheAb() {
        if (zu) return
        naechster = u.jetzt() + ABGLEICH_MS
        val s = sitzung ?: return
        if (laeuft) { nochmal = true; return }
        laeuft = true
        val film = filminhalt // kam vor dieser Anfrage: Ihre Antwort ist damit frisch genug
        val stand = akku?.let { "?akku=${it.first}&laedt=${if (it.second) 1 else 0}" }.orEmpty()
        u.anfrage("GET", "auftrag$stand", null, s) { a ->
            if (zu) return@anfrage
            netz(a)
            if (s == sitzung) holtStand = false
            when {
                s != sitzung -> fertig()
                a.status == 401 -> { sitzungVerloren(a); fertig() }
                pruefeVersion(a) || a.status != 200 -> {
                    if (film != null) { filminhalt = null; sageFilm(listOf(Satz("filmKeinNetz"))) }
                    zeige()
                    fertig()
                }
                else -> {
                    uebernimm(a.json)
                    geholt = true
                    if (film != null) { filminhalt = null; pruefeFilm(film) }
                    sendeNach(wertbar.filter { bogen(it).offen }, s) { pruefeRueckkehr(); fertig() }
                }
            }
        }
    }
    private fun fertig() {
        laeuft = false
        if (nochmal) { nochmal = false; gleicheAb() }
    }

    private fun sendeNach(offen: List<Runde>, s: String, danach: () -> Unit) {
        val r = offen.firstOrNull() ?: return danach()
        val weiter = { gut: Boolean -> if (gut && sitzung == s) sendeNach(offen.drop(1), s, danach) else danach() }
        if (bogen(r).ausstehend) sendeAb(r, weiter) else { sendeEntwurf(r); weiter(true) }
    }

    /** Runden und Namen aus einem Auftrag, frisch geholt oder gespeichert. */
    private fun setzeAuftrag(n: Nachricht) {
        val k = wort(n["veranstaltungskennung"])
        if (k != kennung) boegen.clear()
        kennung = k
        veranstaltung = wort(n["veranstaltung"])
        runden = liste(n["runden"]).mapNotNull { karte(it) }.map { Runde(it) }
        vorgegeben = wort(n["vorgabe"])
        fremdeSummen = liste(n["pruefsummen"]).mapNotNull { karte(it) }.map { Summe(it + ("name" to it["rundenName"]) + ("nameEn" to it["rundenNameEn"])) }
        for (r in runden) if (boegen[r.freigabe]?.passtZu(r) == false) boegen.remove(r.freigabe)
        auftrag = n
        ordne()
    }

    private fun uebernimm(n: Nachricht) {
        karte(n["wertungsrichter"])?.let { Wertungsrichter(it) }?.takeIf { it != wr && it.id == wr?.id }?.let { wr = it; merkeSitzung() }
        // Restzeit und Bogen ändern sich ständig; nach einem Neustart zählt der Bogen auf dem Gerät.
        val bleibt = n + mapOf("runden" to liste(n["runden"]).mapNotNull { karte(it) }.map { it - "uhr" - "bogen" })
        val vorher = auftrag
        setzeAuftrag(n)
        auftrag = bleibt
        if (vorher != bleibt || speicherfehler) schreib("$rechner/${wr?.id ?: 0}/auftrag", bleibt)
        uebernimmAlte()
        for (r in runden) {
            merkeUhr(r)
            if (!r.passt) { hinweise[r.freigabe] = "rundeGeaendert"; continue }
            if (hinweise[r.freigabe] == "rundeGeaendert") hinweise.remove(r.freigabe)
            if (!r.bekannt) continue
            val b = bogen(r)
            val alt = b.alsJson()
            b.gleicheAb(r)?.let {
                hinweise[r.freigabe] = it
                if (r.freigabe == aktiv) { striche = emptyList(); tanz = 0; heat = 0; startseite = false }
            }
            if (b.alsJson() != alt) speichere(r, b)
            if (b.abgesendet) merkeSumme(r)
        }
        folgeVorgabe()
        zeige()
    }

    /**
     * Zeigt die vorgegebene Runde. Eine begonnene bleibt bis zum Absenden, die Quittung dieser Sitzung
     * bis zur Rückkehr oder „Zur nächsten Runde“. Bei absoluter Wertung geht es gleich zum nächsten Tanz.
     */
    private fun folgeVorgabe() {
        val v = vorgabe ?: return
        val j = aktiveRunde
        if (v.freigabe == j?.freigabe) return
        if (j != null && j.passt && j.bekannt) {
            val b = bogen(j)
            if (b.ausstehend || (!b.abgesendet && b.revision > 0)) return
            if (b.abgesendet && (naechste == null || (gesendet?.third == j.freigabe && !(v.istAjs && v.turnierId == j.turnierId && v.runde == j.runde)))) return
        }
        waehle(v.freigabe)
    }

    /** Punkte je Wertungsgebiet und Lifts gehen nur bei Runden mit, die danach fragen. */
    private fun zusatz(r: Runde, b: Bogen): Nachricht =
        (if (r.gebiete.isEmpty()) emptyMap() else mapOf("gebiete" to b.gebiete, "punkte" to b.punkte)) + if (r.lift) mapOf("lifts" to b.lifts) else emptyMap()

    private fun sendeAb(r: Runde, danach: (Boolean) -> Unit) {
        val s = sitzung ?: return danach(false)
        val b = bogen(r)
        u.anfrage("POST", "runde/${r.freigabe}/absenden", mapOf(
            "revision" to b.revision, "werte" to b.werte, "werte2" to b.werte2, "verworfen" to b.verworfen, "bestaetigt" to b.bestaetigt, "fest" to b.fest,
            "unterschrift" to b.unterschrift,
        ) + zusatz(r, b), s) { a ->
            if (zu) return@anfrage
            netz(a)
            if (sitzung != s) return@anfrage danach(false)
            rechnerfehler = a.status >= 500 // nicht angenommen, aber auch nicht abgelehnt: Die Abgabe bleibt ausstehend
            if (a.spaeter) { zeige(); return@anfrage danach(false) }
            if (a.status == 401) { sitzungVerloren(a); return@anfrage danach(false) }
            b.ausstehend = false
            when {
                a.status == 200 || a.fehler == "abgesendet" -> {
                    b.abgesendet = true
                    if (a.status == 200) {
                        b.gesendet = b.revision
                        b.kurz = wort(a.json["kurz"])
                        b.wdsf = zahl(a.json["wdsf"])
                    }
                    gesendet = Triple(r.turnierId, r.runde, r.freigabe)
                    merkeSitzung()
                    striche = emptyList()
                    nochmal = true // ist damit die Runde fertig?
                }
                a.fehler == "entwurf_verworfen" -> {
                    val leer = r.leererBogen()
                    b.werte = leer.werte
                    b.werte2 = leer.werte2
                    b.verworfen++
                    b.fest = emptyList()
                    b.lifts = emptyList()
                    b.vergissPunkte()
                }
                a.fehler == "warnung" -> frageAbweichung(r, Regeln.absendefrage(r, b, liste(a.json["warnungen"]).map { wort(it) }))
                else -> {
                    if (a.fehler == "tanz_bestaetigt") { b.revision = 0; b.gesendet = 0 } // der bestätigte Stand am Turnierrechner gilt, der nächste Abgleich holt ihn
                    u.frage(Rueckfrage(
                        Satz("fehlerAllgemein", ablehnung(a)), Regeln.maengel(r, b).ifEmpty { liste(a.json["meldungen"]).map { Satz("roh", wort(it)) } },
                        listOf(Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {}),
                    ))
                }
            }
            speichere(r, b)
            if (b.abgesendet) merkeSumme(r)
            zeige()
            danach(true)
        }
    }
    /** Text zum Fehlercode; kennt die App ihn nicht, der deutsche Text des Turnierrechners. */
    private fun ablehnung(a: Antwort) = Satz("f_${a.fehler}", wort(a.json["text"]).ifEmpty { "${a.status}" })

    // Je Runde nur eine Übertragung gleichzeitig; nach der Quittung folgt sofort der jüngste Stand.
    private val laufend = HashSet<String>()
    private fun sendeEntwurf(r: Runde) {
        val s = sitzung ?: return
        val b = bogen(r)
        if (b.abgesendet || b.ausstehend || b.revision <= b.gesendet || !laufend.add("$s:${r.freigabe}")) return
        val revision = b.revision
        u.anfrage("PUT", "runde/${r.freigabe}/entwurf", mapOf(
            "revision" to revision, "werte" to b.werte.map { it.toList() }, "werte2" to b.werte2.map { it.toList() }, "verworfen" to b.verworfen, "fest" to b.fest,
        ) + zusatz(r, b), s) { a ->
            laufend.remove("$s:${r.freigabe}")
            if (zu) return@anfrage
            netz(a)
            if (sitzung != s) return@anfrage
            if (a.status == 401) return@anfrage sitzungVerloren(a)
            val jetziger = bogen(r)
            if (a.fehler == "tanz_bestaetigt") { jetziger.revision = 0; jetziger.gesendet = 0; speichere(r, jetziger) } // Stand des Turnierrechners gilt
            // Nur eine echte Quittung zählt. Ging sie verloren, bestätigt der nächste Auftrag den Stand.
            if (a.status == 200 && a.json["veraltet"] != true && zahl(a.json["revision"]) == revision) {
                jetziger.gesendet = maxOf(jetziger.gesendet, revision)
                speichere(r, jetziger)
                sendeEntwurf(r)
            }
            zeige()
        }
    }

    // --- QR-Film: Ungesendetes auf ein anderes Digi (digi-kommunikation.md 6.6a) -------------------------
    /** Alles, was nur dieses Gerät hat, nicht nur die gezeigte Runde. */
    val filmboegen: List<Pair<Runde, Bogen>> get() = if (training || wr == null) emptyList() else wertbar.map { it to bogen(it) }.filter { it.second.offen }
    /** Auch ohne Sitzung: Ein verdrängtes Gerät hat vielleicht noch Ungesendetes. */
    val kannFilmZeigen get() = filmsitzung != null && filmboegen.isNotEmpty()
    private var filmbilder: Pair<List<String>, List<String>>? = null // Sitzung und Inhalt, Bilder dazu
    /** Die Bilder des Films, leer = nichts offen. Gewürfelt wird nur einmal je Stand, sonst wechselte der Film beim Zeigen. */
    fun film(): List<String> {
        val s = filmsitzung
        val w = wr
        if (s == null || w == null || !kannFilmZeigen) return emptyList()
        val fuer = listOf(s, Film.text(Film.inhalt(kennung, w.id, filmboegen.map { it.first.freigabe to it.second })))
        filmbilder?.takeIf { it.first == fuer }?.let { return it.second }
        val nonce = ByteArray(Film.NONCE).also { SecureRandom().nextBytes(it) }
        return Film.bilder(Film.verschluessle(Film.packe(fuer[1]), s, nonce)).also { filmbilder = fuer to it }
    }

    val kannFilmHolen get() = sitzung != null && !training && versionsfehler == null
    private var filminhalt: Nachricht? = null // geöffnet, wartet auf den frischen Stand des Turnierrechners
    /** Lässt den gelesenen Film vom Turnierrechner öffnen und übernimmt ihn. Das Ergebnis kommt immer als Rückfrage oder Meldung. */
    fun holeFilm(film: String) {
        val s = sitzung ?: return
        if (!kannFilmHolen) return
        if (holtStand || !geholt) { sageFilm(listOf(Satz("filmKeinNetz"))); gleicheAb(); return }
        u.anfrage("POST", "film", mapOf("film" to film), s) { a ->
            if (zu) return@anfrage
            netz(a)
            if (sitzung != s) return@anfrage
            if (a.status == 401) return@anfrage sitzungVerloren(a)
            val inhalt = karte(a.json["inhalt"])
            when {
                a.status == 0 -> sageFilm(listOf(Satz("filmKeinNetz")))
                a.status == 200 && inhalt != null -> { filminhalt = inhalt; gleicheAb() } // der Auftrag kann älter sein als das zuletzt Gesendete
                a.fehler.startsWith("film_") -> sageFilm(listOf(ablehnung(a)))
                else -> sageFilm(listOf(Satz("fehlerAllgemein", ablehnung(a)))) // etwa ein Turnierrechner, der den Film nicht kennt
            }
            zeige()
        }
    }
    private fun sageFilm(zeilen: List<Satz>) = u.frage(Rueckfrage(Satz("filmHolen"), zeilen, listOf(Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {})))

    private fun pruefeFilm(n: Nachricht) {
        if (wort(n["v"]) != kennung || zahl(n["wr"]) != wr?.id) return sageFilm(listOf(Satz("filmPasstNicht")))
        uebernimmFilm(liste(n["boegen"]).mapNotNull { karte(it) }.map { wort(it["freigabe"]) to Film.bogen(it) })
    }
    /** [behalten]: Antwort auf die Rückfrage, diese Freigaben bleiben, wie sie sind; null = noch nicht gefragt. Bis dahin ändert sich nichts. */
    private fun uebernimmFilm(boegen: List<Pair<String, Bogen>>, behalten: Set<String>? = null) {
        val staende = boegen.map { (freigabe, x) ->
            val r = runden.find { it.freigabe == freigabe }
            Triple(r, x, Regeln.filmstand(r, r?.takeIf { it.passt && it.bekannt }?.let { bogen(it) }, x))
        }
        val fraglich = staende.filter { it.third == Filmstand.FRAGE }.mapNotNull { it.first?.freigabe }.toSet()
        if (behalten == null && fraglich.isNotEmpty()) {
            val s = sitzung
            // Der Stand wird danach neu geprüft, er kann sich inzwischen geändert haben.
            fun antwort(behalten: Set<String>) = { if (!zu && sitzung == s) { uebernimmFilm(boegen, behalten); gleicheAb() } }
            return u.frage(Rueckfrage(Satz("filmFrageTitel"), listOf(Satz("filmFrageText")), listOf(
                Rueckfrage.Knopf(Satz("filmErsetzen"), Rueckfrage.Art.GEFAHR, antwort(emptySet())), Rueckfrage.Knopf(Satz("filmBehalten"), Rueckfrage.Art.HAUPT, antwort(fraglich)),
            )))
        }
        val neu = staende.filter { (it.third == Filmstand.NEU || it.third == Filmstand.FRAGE) && it.first?.freigabe !in behalten.orEmpty() }
        for ((r, x, _) in neu) {
            val b = bogen(r!!)
            Regeln.uebernimmFilm(r, b, x)
            speichere(r, b)
            if (r.freigabe == aktiv) zeigeVonVorn()
        }
        val zeilen = (if (neu.isEmpty()) emptyList() else listOf(Satz("filmFertig"))) + staende.mapNotNull { it.third.satz }.distinct().map { Satz(it) }
        if (zeilen.isNotEmpty()) sageFilm(zeilen) else if (staende.all { it.third == Filmstand.GLEICH }) sageFilm(listOf(Satz("filmGleich")))
        zeige()
    }
    /** Der gezeigte Bogen ist ein anderer geworden: Nichts Angefangenes gilt mehr. */
    private fun zeigeVonVorn() {
        tanz = 0
        heat = 0
        startseite = false
        striche = emptyList()
        liftFuer = null
        feld = null
        ganze.clear()
        blatt = null
        grenzwahl = null
        grenzrueck.clear()
        punkteingabe = null
        punktfeld = null
    }

    // --- Eingaben ------------------------------------------------------------------------------------
    /** Ändert den Bogen der gewählten Runde, speichert und sendet ihn. */
    private fun aendere(tu: (Runde, Bogen) -> Unit) {
        val r = aktiveRunde?.takeIf { it.passt && it.bekannt } ?: return
        val b = bogen(r)
        if (sitzung == null || b.abgesendet || b.ausstehend) return
        startseite = false
        tu(r, b)
        b.revision++
        speichere(r, b)
        sendeEntwurf(r)
        zeige()
    }

    fun kreuz(nr: Int) { if (liftAn) lift(nr) else aendere { r, b -> Regeln.wechsleKreuz(r, b, tanz, nr) } }
    fun platz(nr: Int, p: Int) = aendere { r, b -> r.spalte(nr).let { b.werte[tanz][it] = if (b.werte[tanz][it] == p) 0 else p } }
    /** Nach „L“ in der Fußzeile gibt der nächste Tipp auf ein Paar ein „L“, danach wird wieder normal gewertet. */
    val liftAn get() = liftFuer != null && liftFuer == aktiv to tanz
    private var liftFuer: Pair<String?, Int>? = null
    fun liftWerten() {
        if (aktiveRunde?.takeIf { it.passt && it.bekannt && it.lift } == null) return
        liftFuer = if (liftAn) null else aktiv to tanz
        zeige()
    }
    /** „L“ für ein Paar im gezeigten Tanz, noch einmal nimmt es zurück. */
    fun lift(nr: Int) {
        liftFuer = null
        if (aktiveRunde?.lift == true) aendere { r, b -> Regeln.wechsleLift(r, b, tanz, nr) }
    }
    /** Merkpunkt für den gezeigten Tanz. Keine neue Revision: Es gibt nichts zu senden. */
    fun merke(nr: Int) {
        val r = aktiveRunde?.takeIf { it.passt && it.bekannt && it.merkpunkte } ?: return
        val b = bogen(r)
        if (sitzung == null || b.abgesendet || b.ausstehend || nr in r.taenze[tanz].ausgefallen) return
        startseite = false
        b.merkeWeiter(tanz, nr)
        speichere(r, b)
        zeige()
    }
    /** Alle mit [m] Merkpunkten im gezeigten Tanz ankreuzen. Anders als die Merkpunkte selbst sind das Wertungen. */
    fun merkKreuze(m: Int) {
        val r = aktiveRunde ?: return
        if (r.istKreuze && r.merkKreuze && Regeln.vorgemerkt(r, bogen(r), tanz, m).isNotEmpty()) aendere { x, b -> Regeln.uebernimmMerk(x, b, tanz, m) }
    }
    fun waehleFeld(f: AjsFeld) { feld = f; zeige() }
    private fun ajsWert(r: Runde, f: AjsFeld) = bogen(r).ajsZeile(f.k)[r.spalte(f.nr)]
    /** AJS 24: ein bestätigter Heat oder Auftritt, der zum Ändern offen ist. */
    val geoeffnet get() = blatt != null && blatt?.first == aktiveRunde?.freigabe
    fun oeffneHeat(h: Int, nr: Int? = null) {
        val r = aktiveRunde?.takeIf { it.ajs?.skating == true && h in Regeln.heats(it, 0).indices } ?: return
        blatt = r.freigabe to h
        feld = AjsFeld(nr ?: Regeln.heats(r, 0)[h].first())
        zeige()
    }
    fun grenzwahl(x: AjsUnklar) = grenzwahl?.takeIf { it.first == x }?.second.orEmpty()
    /** Gleichstand an der Grenze: Ein Tipp wählt ein Paar oder nimmt es zurück. Mit dem letzten ändern sich die Werte. */
    fun waehleAnGrenze(x: AjsUnklar, nr: Int) {
        if (!tippFrei()) return
        val neu = grenzwahl(x).let { if (nr in it) it - nr else it + nr }
        if (neu.size < x.waehlen) { grenzwahl = x to neu; zeige(); return }
        grenzwahl = null
        aendere { r, b ->
            if (x !in Regeln.ajsUnklar(r, b)) return@aendere
            val werte = { x.nummern.map { b.ajsZeile(x.k)[r.spalte(it)] } }
            val vorher = werte()
            Regeln.ajsWaehle(r, b, x, neu)
            grenzrueck[r.freigabe to x.k] = Grenzrueck(x, neu, vorher, werte())
        }
    }
    fun grenzrueck(k: Int): Grenzrueck? = aktiveRunde?.let { r -> grenzrueck[r.freigabe to k]?.takeIf { g -> g.x.nummern.map { bogen(r).ajsZeile(k)[r.spalte(it)] } == g.nachher } }
    fun nimmWahlZurueck(k: Int) {
        if (!tippFrei()) return
        val g = grenzrueck(k) ?: return
        aendere { r, b ->
            g.x.nummern.forEachIndexed { i, nr -> b.ajsZeile(k)[r.spalte(nr)] = g.vorher[i] }
            grenzrueck.remove(r.freigabe to k)
        }
    }
    /** Die ganze Zahl eines Felds, auch solange der Bruchteil fehlt; -1 = noch nichts getippt. */
    fun ajsGanze(f: AjsFeld): Int = aktiveRunde?.takeIf { it.istAjs && f.nr in it.startnummern }?.let { r -> ajsWert(r, f).let { if (it >= 0) it / 100 else ganze[f] } } ?: -1
    /** Erster Tipp: Der Bruchteil ist nie vorbelegt, bis er getippt ist, fehlt der Wert. Nur wo es keine Wahl gibt (10), steht er gleich fest. */
    fun ajsTippeGanze(z: Int) {
        val f = feld ?: return
        val r = aktiveRunde ?: return
        val a = r.ajs ?: return
        if (z == ajsGanze(f)) return
        val teile = Regeln.ajsTeile(a).filter { z * 100 + it in a.min..a.max && Regeln.ajsBelegt(r, bogen(r), f, z * 100 + it) == 0 }
        if (teile.size == 1) return ajs(z * 100 + teile[0])
        ganze[f] = z
        if (ajsWert(r, f) >= 0) aendere { _, b -> b.ajsZeile(f.k)[r.spalte(f.nr)] = -1 } else zeige()
    }
    /** Zweiter Tipp. */
    fun ajsTippeTeil(teil: Int) { feld?.let { f -> ajsGanze(f).let { if (it >= 0) ajs(it * 100 + teil) } } }
    /** Ein vollständiger Wert; es geht zum nächsten offenen Feld. */
    fun ajs(wert: Int) {
        val f = feld ?: return
        if (aktiveRunde?.takeIf { it.istAjs }?.let { Regeln.ajsBelegt(it, bogen(it), f, wert) > 0 } == true) return
        ganze.remove(f)
        aendere { r, b ->
            b.ajsZeile(f.k)[r.spalte(f.nr)] = wert
            val h = Regeln.heats(r, 0)[heat]
            fun ort(x: AjsFeld) = h.indexOf(x.nr) * (r.ajs?.spalten ?: 1) + x.k
            val offen = Regeln.ajsOffen(r, b, h)
            (offen.find { ort(it) > ort(f) } ?: offen.firstOrNull())?.let { feld = it }
        }
    }
    fun waehlePunktfeld(f: Punktfeld) { punktfeld = f; zeige() }
    /** Ein Tipp je Wert, danach springt die Eingabe zum nächsten offenen Feld. */
    fun punkte(wert: Int) {
        val f = punktfeld ?: return
        aendere { r, b ->
            b.punkte = Regeln.punkteVon(r, b).mapIndexed { g, z -> if (g == f.gebiet) z.toMutableList().also { it[r.spalte(f.nr)] = wert } else z }
            b.gebiete = r.kuerzel
            fun ort(x: Punktfeld) = r.folge.indexOf(x.nr) * r.gebiete.size + x.gebiet
            val offen = Regeln.punkteOffen(r, b)
            (offen.find { ort(it) > ort(f) } ?: offen.firstOrNull())?.let { punktfeld = it }
        }
    }
    val punkteFertig: Boolean get() = aktiveRunde?.let { Regeln.punkteOffen(it, bogen(it)).isEmpty() } == true
    /** Von den Punkten zu den Kreuzen oder Plätzen, aus den Summen vorbelegt. */
    fun punkteWeiter() {
        if (ansicht != Ansicht.PUNKTE || !punkteFertig || !tippFrei()) return
        aendere { r, b -> Regeln.uebernimmPunkte(r, b); punkteingabe = null; punktfeld = null }
    }
    fun aenderePunkte() { punkteingabe = aktiv; zeige() }
    fun waehleTanz(i: Int) { liftFuer = null; tanz = i; heat = 0; startseite = false; zeige() }
    fun waehleHeat(h: Int) { heat = h; startseite = false; zeige() }
    fun zeigeStart() { liftFuer = null; startseite = true; zeige() }
    /** Der Turnierrechner gibt genau eine Runde vor, ausgewählt wird hier nie. Ein älterer Rechner nennt keine: dann die erste offene. */
    private val vorgabe: Runde? get() = runden.find { it.freigabe == vorgegeben } ?: wertbar.find { !bogen(it).abgesendet } ?: runden.lastOrNull()
    /** Was nach der Quittung folgt; null = nichts mehr offen. */
    private val naechste: Runde? get() = vorgabe?.takeIf { it.freigabe != gezeigteRunde?.freigabe && !(it.passt && it.bekannt && bogen(it).abgesendet) }
    val hatNaechste get() = naechste != null
    fun naechsteRunde() { naechste?.let { waehle(it.freigabe) }; zeige() }
    /** Eine neue Runde beginnt mit ihrer Startseite; wer schon gewertet hat, landet gleich im Tanz. */
    private val unberuehrt get() = aktiveRunde?.let { it.passt && it.bekannt && !it.istAjs && bogen(it).revision == 0 } == true
    private fun waehle(freigabe: String) {
        aktiv = freigabe
        merkeSitzung()
        tanz = 0
        heat = 0
        startseite = unberuehrt
        feld = null
        ganze.clear()
        punktfeld = null
        striche = emptyList()
    }

    /** Ein Doppeltipp auf „Bestätigen“ darf nicht gleich den nächsten Tanz bestätigen. */
    private fun tippFrei(): Boolean {
        if (u.jetzt() - letzterTipp < DOPPELTIPP_MS) return false
        letzterTipp = u.jetzt()
        return true
    }

    fun bestaetige() {
        val r = aktiveRunde ?: return
        val b = bogen(r)
        if (!kannBestaetigen || !tippFrei()) return
        if (r.istAjs) {
            val h = Regeln.heats(r, 0)[heat]
            val senden = gleichSenden
            blatt = null
            aendere { _, x -> x.fest = r.startnummern.mapIndexed { s, nr -> if (nr in h || x.fest.getOrElse(s) { 0 } != 0) 1 else 0 }; feld = null }
            if (senden) sendeAb(false)
            return
        }
        val i = tanz
        val st = Regeln.kreuzStand(r, b, i)
        val mehr = if (r.istKreuze) Regeln.auffuellbar(r, b, i) else emptyList() // auffüllen anbieten, bestätigt wird danach
        val vorschlag = if (mehr.isEmpty()) emptyList() else listOf(Satz("auffuellenText", mehr.joinToString(", ")))
        val zurWertung = Rueckfrage.Knopf(Satz("zurWertung"), if (mehr.isEmpty()) Rueckfrage.Art.HAUPT else Rueckfrage.Art.NORMAL) {}
        val fuelle = if (mehr.isEmpty()) null else Rueckfrage.Knopf(Satz("auffuellen"), Rueckfrage.Art.HAUPT) { if (aktiv == r.freigabe) aendere { x, y -> Regeln.kreuzeAn(x, y, i, mehr) } }
        if (r.istKreuze && r.kreuzzahlFest && !st.ok) {
            u.frage(Rueckfrage(
                Satz("abweichungTitel"), listOf(Satz("kreuze", st.n, st.v).bei(r.taenze[i]), Satz("kreuzzahlFest")) + vorschlag,
                listOfNotNull(zurWertung, fuelle),
            ))
            return
        }
        val zuPunkten = Regeln.punktmaengel(r, b).isEmpty() // Wertung und Punkte widersprechen sich nicht
        val letzte = r.istPlaetze && Regeln.platzStand(r, b, i).letzte > 0 // WDSF 7.20: nachfragen
        if (zuPunkten && !letzte && (r.istPlaetze || st.ok)) { bestaetigeTanz(i); return }
        u.frage(Rueckfrage(
            Satz(if (zuPunkten && !letzte) "abweichungTitel" else "wertungPruefen"),
            (if (zuPunkten && !letzte) listOf(Satz("abweichungText")) else emptyList()) + Regeln.abweichungen(r, b).filter { it.tanz == null || it.tanz == r.taenze[i] } +
                vorschlag + Satz("bestaetigenText"),
            listOfNotNull(
                Rueckfrage.Knopf(Satz("trotzdemBestaetigen"), Rueckfrage.Art.GEFAHR) { if (aktiv == r.freigabe) bestaetigeTanz(i) },
                zurWertung, fuelle,
            ),
        ))
    }
    private fun bestaetigeTanz(i: Int) = aendere { r, b ->
        b.fest = r.taenze.mapIndexed { n, t -> if (n == i) (t.stand ?: 0).takeIf { it != 0 } ?: 1 else b.fest.getOrElse(n) { 0 } }
        val offen = Regeln.offenerTanz(r, b, i)
        if (offen >= 0) tanz = offen
        heat = 0
    }
    val kannBestaetigen: Boolean get() {
        val r = aktiveRunde ?: return false
        return when { r.istAjs -> Regeln.ajsOffen(r, bogen(r), Regeln.heats(r, 0)[heat]).isEmpty(); r.istPlaetze -> Regeln.platzStand(r, bogen(r), tanz).ok; else -> true }
    }
    /** AJS: Mit diesem Bestätigen geht die Wertung hinaus. AJS 24: Ein Gleichstand an der Grenze kommt vorher in der Übersicht. */
    val gleichSenden: Boolean get() = aktiveRunde?.let { r -> letzterHeat && !r.unterschrift && !geoeffnet && Regeln.ajsUnklar(r, bogen(r)).isEmpty() } == true
    /** AJS: Danach ist kein Heat mehr offen. */
    val letzterHeat: Boolean get() = aktiveRunde?.let { r -> Regeln.heats(r, 0).drop(heat + 1).none { Regeln.ajsHeatOffen(r, bogen(r), it) } } == true

    // --- Training -----------------------------------------------------------------------------------------
    /** Eine Übung mittendrin beenden: zurück zur Übersicht der Übungen. */
    fun trainingBeenden() {
        if (!training) return
        u.frage(Rueckfrage(Satz("trainingBeenden"), listOf(Satz("trainingBeendenText")), listOf(
            Rueckfrage.Knopf(Satz("trainingBeenden"), Rueckfrage.Art.GEFAHR) { if (!zu) { zu = true; u.zurStartseite(null) } },
            Rueckfrage.Knopf(Satz("weiterUeben"), Rueckfrage.Art.HAUPT) {},
        )))
    }

    // --- Fehlendes Paar melden (WDSF 7.21) ---------------------------------------------------------------
    fun paarFehlt() {
        val r = aktiveRunde?.takeIf { it.passt && it.bekannt && it.paarMelden } ?: return
        val feld = Nummernfeld()
        u.frage(Rueckfrage(Satz("paarFehlt"), listOf(Satz("paarFehltText")), listOf(
            Rueckfrage.Knopf(Satz("paarMelden"), Rueckfrage.Art.HAUPT) { feld.zahl?.let { meldePaar(r, it) } },
            Rueckfrage.Knopf(Satz("abbrechen"), Rueckfrage.Art.NORMAL) {},
        ), feld))
    }
    private fun meldePaar(r: Runde, nr: Int) {
        val s = sitzung ?: return
        u.anfrage("POST", "runde/${r.freigabe}/paar", mapOf("startnummer" to nr), s) { a ->
            if (zu) return@anfrage
            netz(a)
            if (sitzung != s) return@anfrage
            if (a.status == 401) return@anfrage sitzungVerloren(a)
            val antwort = when {
                a.status == 200 && a.json["gemeldet"] == true -> Satz("paarGemeldet", nr)
                a.status == 422 -> ablehnung(a)
                else -> Satz("paarNichtGemeldet", nr)
            }
            u.frage(Rueckfrage(Satz("paarFehlt"), listOf(antwort), listOf(Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {})))
            zeige()
        }
    }

    // --- Übersicht, Unterschrift, Absenden ---------------------------------------------------------------
    fun unterschreibe(neu: List<List<Int>>) { striche = neu; zeige() }
    val unterschriftFehlt get() = aktiveRunde?.unterschrift == true && !Regeln.unterschriftGueltig(striche)
    val kannAbsenden get() = aktiveRunde?.let { Regeln.allesBestaetigt(it, bogen(it)) && Regeln.ajsUnklar(it, bogen(it)).isEmpty() } == true && !unterschriftFehlt

    fun frageAbsenden() {
        val r = aktiveRunde ?: return
        if (!kannAbsenden) return
        val b = bogen(r)
        val maengel = Regeln.maengel(r, b)
        if (maengel.isNotEmpty()) {
            u.frage(Rueckfrage(
                Satz("absendenTitel"), (if (r.istPlaetze) listOf(Satz("plaetzeUnvollstaendig")) else if (r.istKreuze) listOf(Satz("kreuzzahlFest")) else emptyList()) + maengel,
                listOf(Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {}),
            ))
            return
        }
        // Abweichende Kreuzzahlen sind beim Bestätigen des Tanzes schon ausdrücklich bestätigt, ein Kreuz für ein ausgefallenes Paar nicht.
        val bestaetigt = Regeln.abweichungen(r, b).isNotEmpty() && Regeln.kreuzeOhnePaar(r, b).isEmpty()
        if (r.unterschrift) { sendeAb(bestaetigt); return } // die Unterschrift ist die Rückfrage
        u.frage(Rueckfrage(Satz("absendenTitel"), listOf(Satz("absendenText")), listOf(
            Rueckfrage.Knopf(Satz("absenden"), Rueckfrage.Art.HAUPT) { sendeAb(bestaetigt) },
            Rueckfrage.Knopf(Satz("abbrechen"), Rueckfrage.Art.NORMAL) {},
        )))
    }
    private fun frageAbweichung(r: Runde, frage: Pair<Boolean, List<Satz>>) = u.frage(Rueckfrage(
        Satz(if (frage.first) "wertungPruefen" else "abweichungTitel"), (if (frage.first) emptyList() else listOf(Satz("abweichungText"))) + frage.second + Satz("absendenText"),
        listOf(
            // „Zurück“ unten: Dort lag eben „Wertung absenden“, ein zweiter Tipp darf nicht senden.
            Rueckfrage.Knopf(Satz("trotzdem"), Rueckfrage.Art.GEFAHR) { if (aktiv == r.freigabe) sendeAb(true) },
            Rueckfrage.Knopf(Satz("zurWertung"), Rueckfrage.Art.HAUPT) {},
        ),
    ))
    private fun sendeAb(bestaetigt: Boolean) {
        val r = aktiveRunde ?: return
        val b = bogen(r)
        if (b.abgesendet || b.ausstehend) return
        b.ausstehend = true
        b.bestaetigt = bestaetigt
        if (r.unterschrift && striche.isNotEmpty()) b.unterschrift = striche
        speichere(r, b)
        zeige()
        gleicheAb()
    }

    // --- Ende der Runde ------------------------------------------------------------------------------------
    /** Die abgesendete Runde, wenn sie laut Turnierrechner fertig ist und hier nichts Ungesendetes liegt. */
    private fun fertigeRunde(): Runde? {
        val g = gesendet ?: return null
        if (sitzung == null || haeltFest) return null
        val diese = runden.filter { it.turnierId == g.first && it.runde == g.second && it.fertig }
        return diese.find { it.freigabe == g.third } ?: diese.firstOrNull()
    }
    private fun pruefeRueckkehr() {
        if (zu) return
        val war = rueckkehr
        if (fertigeRunde() == null) rueckkehr = 0
        else if (rueckkehr == 0L) rueckkehr = u.jetzt() + RUECKKEHR_MS
        else if (u.jetzt() >= rueckkehr) return kehreZurueck()
        if (war != 0L || rueckkehr != 0L) zeige()
    }
    /** Sekunden bis zur Rückkehr zur Startseite; null = noch nicht fertig. */
    val restBisRueckkehr: Int? get() = if (rueckkehr == 0L) null else maxOf(0, (rueckkehr - u.jetzt() + 999) / 1000).toInt()
    fun kehreZurueck() {
        if (fertigeRunde() == null) return
        verlasse()
    }
    /**
     * Hier gibt es nichts (mehr) zu werten, und keine Rückkehr läuft von selbst: angemeldet, bevor eine Runde frei ist,
     * oder noch einmal, nachdem alles abgesendet war. Dann steht der Weg zur Startseite gleich da und nicht nur unter „Aa“.
     */
    val kannZurueck: Boolean get() = kannAbmelden && !haeltFest && rueckkehr == 0L && !hatNaechste && when (ansicht) {
        Ansicht.WARTEN, Ansicht.GEAENDERT -> true
        Ansicht.ABGESENDET -> gezeigteRunde?.fertig == true // bei absoluter Wertung kommt sonst noch ein Tanz
        else -> false
    }
    fun geheZurueck() { if (kannZurueck) verlasse() }
    private fun verlasse() {
        gesendet = null
        aktiv = null
        abmelden()
    }

    // --- Prüfsummen -----------------------------------------------------------------------------------------
    fun summe(r: Runde): Int? = Regeln.pruefsumme(
        (if (r.istAjs) wertbar.filter { it.istAjs && it.turnierId == r.turnierId && it.runde == r.runde } else listOf(r)).map { it to bogen(it) },
    )
    private val summenort get() = "$rechner/${wr?.id ?: 0}/summen/$kennung"
    /** Vom Turnierrechner: Runden, die auf einem anderen Gerät abgegeben wurden (WDSF 7.23). Eigene Zahlen gehen vor. */
    private var fremdeSummen: List<Summe> = emptyList()
    val summen: List<Summe> get() = if (wr == null) emptyList() else eigeneSummen.let { e ->
        e + fremdeSummen.filter { x -> e.none { it.turnierId == x.turnierId && it.runde == x.runde } }
    }
    /** Bleiben bis zum Ende der Veranstaltung auf dem Gerät, zum Abgleich mit dem Ausdruck. */
    private val eigeneSummen: List<Summe> get() = if (wr == null) emptyList() else liste(ablage.lies(summenort)?.get("summen")).mapNotNull { karte(it) }.map { Summe(it) }
    private fun merkeSumme(r: Runde) {
        val neu = Summe(r.turnierId, r.runde, summe(r) ?: return, r.turnier, r.turnierEn, r.name, r.nameEn)
        val alt = eigeneSummen
        if (neu in alt) return
        val i = alt.indexOfFirst { it.turnierId == r.turnierId && it.runde == r.runde }
        val liste = if (i < 0) alt + neu else alt.toMutableList().also { it[i] = neu }
        schreib(summenort, mapOf("summen" to liste.map { it.alsJson() }))
    }

    // --- Countdown der Musik (AJS) -----------------------------------------------------------------------------
    /** Der Turnierrechner schickt die Restzeit; das Gerät zählt selbst weiter, auch ohne Verbindung. */
    private fun merkeUhr(r: Runde) {
        val rest = r.uhrRest ?: run { uhren.remove(r.freigabe); return }
        val ende = u.jetzt() + rest
        val alt = uhren[r.freigabe]
        if (alt == null || kotlin.math.abs(alt - ende) > 400) uhren[r.freigabe] = ende // sonst springt die Anzeige
    }
    val uhr: Uhr? get() = aktiv?.let { uhren[it] }?.let { it - u.jetzt() }?.takeIf { it >= -20_000 }?.let { Uhr(maxOf(0, (it + 999) / 1000).toInt()) }

    // --- Anzeige -------------------------------------------------------------------------------------------------
    private fun sprachlage(): Pair<String, String> {
        val w = wr?.takeIf { it.sprache in SPRACHEN }
        val vorgabe = w?.sprache ?: geraetesprache.takeIf { it in SPRACHEN } ?: "de"
        return (if (w != null) "wr${w.id}:$vorgabe" else "anmeldung:$vorgabe") to vorgabe
    }
    /** Sprache des Wertungsrichters; wer am Gerät umstellt, behält seine Wahl bis zur nächsten Anmeldung oder bis der Rechner eine andere schickt. */
    var sprache: String
        get() { val (fuer, vorgabe) = sprachlage(); return sprachwahl?.takeIf { it.first == fuer }?.second ?: vorgabe }
        set(s) { sprachwahl = sprachlage().first to s; merkeSitzung(); zeige() }

    /** Rückt die Auswahl zurecht: bestätigte Tänze und Heats sind nicht mehr wählbar. */
    private fun ordne() {
        val r = aktiveRunde?.takeIf { it.passt && it.bekannt } ?: return
        val b = bogen(r)
        if (r.istAjs) {
            blatt = blatt?.takeIf { it.first == r.freigabe && it.second in Regeln.heats(r, 0).indices }
            heat = blatt?.second ?: maxOf(0, Regeln.ajsHeat(r, b))
            val h = Regeln.heats(r, 0)[heat]
            val aus = r.taenze[0].ausgefallen
            val f = feld
            if (f == null || f.nr !in h || f.nr in aus || f.k >= (r.ajs?.spalten ?: 1))
                feld = Regeln.ajsOffen(r, b, h).firstOrNull() ?: h.find { it !in aus }?.let { AjsFeld(it) }
            return
        }
        tanz = tanz.coerceIn(r.taenze.indices)
        if (Regeln.istFest(r, b, tanz)) { val offen = Regeln.offenerTanz(r, b, tanz); if (offen >= 0) { tanz = offen; heat = 0 } }
        heat = heat.coerceIn(0, Regeln.seiten(r, tanz) - 1)
    }

    /** Die Punkteingabe bleibt offen, bis „Weiter“ getippt ist; gewählt ist immer ein gültiges Feld. */
    private fun ordnePunkte() {
        val r = aktiveRunde
        if (ansicht != Ansicht.PUNKTE || r == null) return
        punkteingabe = r.freigabe
        val aus = r.taenze[0].ausgefallen
        val f = punktfeld
        if (f == null || f.nr !in r.folge || f.nr in aus || f.gebiet >= r.gebiete.size)
            punktfeld = Regeln.punkteOffen(r, bogen(r)).firstOrNull() ?: r.folge.find { it !in aus }?.let { Punktfeld(it, 0) }
    }

    /** Die gezeigte Runde: bei der Rückkehr die fertige, sonst die gewählte. */
    val gezeigteRunde: Runde? get() = (if (rueckkehr != 0L) fertigeRunde() else null) ?: aktiveRunde

    val ansicht: Ansicht get() {
        if (sitzung == null) return if (verdraengt) Ansicht.VERDRAENGT else if (meldetAn) Ansicht.VERBINDET else Ansicht.ANMELDUNG
        if (versionsfehler != null) return Ansicht.VERSION
        if (auftrag == null || holtStand) return Ansicht.VERBINDET
        val r = gezeigteRunde
        if (r == null) return Ansicht.WARTEN
        if (!r.passt) return Ansicht.GEAENDERT
        if (!r.bekannt) return Ansicht.UNBEKANNT
        val b = bogen(r)
        if (b.abgesendet || b.ausstehend) return Ansicht.ABGESENDET
        if (Regeln.allesBestaetigt(r, b) && !geoeffnet) return Ansicht.UEBERSICHT
        if (startseite && !r.istAjs) return Ansicht.START
        // Formation: erst die Punkte je Wertungsgebiet, dann Kreuze oder Plätze.
        if (r.gebiete.isNotEmpty() && !r.istAjs && (punkteingabe == r.freigabe || Regeln.punkteOffen(r, b).isNotEmpty())) return Ansicht.PUNKTE
        return if (r.istAjs) Ansicht.AJS else if (r.istPlaetze) Ansicht.PLAETZE else Ansicht.KREUZE
    }
    val kannAbmelden get() = sitzung != null && !training
    val versionstext: Satz? get() = versionsfehler?.let { Satz(it) }
    /** Überschrift, solange die Abgabe noch nicht quittiert ist. */
    val wartetext: Satz get() = Satz(if (rechnerfehler) "nichtGespeichert" else "ausstehend")
    fun hinweis(r: Runde): Satz? = hinweise[r.freigabe]?.let { Satz(it) }

    /** Was über der Maske steht, weil es alle Eingaben betrifft. */
    /** R2-WT-1: Die Maske ist eben gerückt; der Tipp, der schon unterwegs war, träfe das falsche Feld. */
    val tippGesperrt get() = u.jetzt() - verschobenUm < 350
    private var verschobenUm = Long.MIN_VALUE / 2
    private var gezeigtOhne = false
    private val warntOhne get() = warnung?.schluessel == "ohneVerbindung"
    /** Wie digi.js (ohneKontakt): Ein einzelner Aussetzer beim Abfragen lässt die Maske in Ruhe. */
    private val ohneKontakt get() = (u.jetzt() - kontakt).let { seit -> if (gescheitert) seit >= 5_000 else kontakt > 0 && seit >= KONTAKT_MS }
    val warnung: Satz? get() = when {
        speicherfehler -> Satz("speicherVoll")
        fremd -> Satz("fremd")
        ohneKontakt && ansicht in listOf(Ansicht.START, Ansicht.PUNKTE, Ansicht.KREUZE, Ansicht.PLAETZE, Ansicht.AJS, Ansicht.UEBERSICHT, Ansicht.VERBINDET) -> Satz("ohneVerbindung")
        else -> null
    }
    val verbindung: Verbindung get() = when {
        online && u.jetzt() - kontakt < KONTAKT_MS -> Verbindung.AN
        !online && !gescheitert -> Verbindung.UNKLAR // noch keine Antwort und kein Fehler
        else -> Verbindung.AUS
    }
    val verbindungstext: Satz get() {
        val b = aktiveRunde?.takeIf { it.passt && it.bekannt }?.let { bogen(it) }
        return when (verbindung) {
            Verbindung.UNKLAR -> Satz("verbindet")
            Verbindung.AUS -> if (wr != null && ungesendet > 0) Satz("ungesendet", ungesendet) else Satz("getrennt")
            Verbindung.AN -> if (sitzung == null || b == null || b.revision == 0 || b.abgesendet) Satz("verbunden") else Satz(if (b.gesendet < b.revision) "uebertragung" else "gesichert")
        }
    }

    private fun zeige() {
        if (zu) return
        if (sitzung == null && !verdraengt && !meldetAn && !haeltFest) {
            zu = true
            u.zurStartseite(meldung)
            return
        }
        ordne()
        ordnePunkte()
        if (warntOhne != gezeigtOhne) { gezeigtOhne = warntOhne; verschobenUm = u.jetzt() }
        u.zeichne()
    }

    companion object { val SPRACHEN = listOf("de", "en") }
}
