// Regeln einer Wertung ohne Android und ohne Netz: Runde und Bogen wie in /api/digi/v1/auftrag, gültige Kreuzzahl, Plätze,
// Bestätigung, Punkte je Wertungsgebiet, AJS, Unterschrift, Prüfsumme (docs/digitale-wertung.md). Vorlage: src/server/web/digi/digi.js.
// Gegenstück: mobil/ios/Digi/Regeln.swift, gleiche Regeln; gemeinsame Testfälle: tests/digi-regeln.json.
package de.tanzturnier.digi

import java.security.MessageDigest
import kotlin.math.hypot

/** Ein Text der Wertungsmaske: Schlüssel aus mobil/gemeinsam/wertung.json, eingesetzte Werte, davor bei Bedarf der Tanz. */
class Satz(val schluessel: String, vararg w: Any) {
    val werte = w.toList()
    var tanz: Tanz? = null; private set
    fun bei(t: Tanz) = Satz(schluessel, *werte.toTypedArray()).also { it.tanz = t }
    override fun equals(other: Any?) = other is Satz && schluessel == other.schluessel && werte == other.werte && tanz == other.tanz
    override fun hashCode() = schluessel.hashCode()
}

// Lesen von JSON: Was fehlt oder nicht passt, wird leer.
internal fun zahl(x: Any?): Int? = (x as? Number)?.toInt()
internal fun wort(x: Any?): String = x as? String ?: ""
internal fun liste(x: Any?): List<Any?> = x as? List<*> ?: emptyList<Any?>()
internal fun zahlen(x: Any?): List<Int> = liste(x).mapNotNull { zahl(it) }
internal fun tafel(x: Any?): List<List<Int>> = liste(x).map { zahlen(it) }
@Suppress("UNCHECKED_CAST")
internal fun karte(x: Any?): Nachricht? = x as? Nachricht

data class Tanz(val name: String, val nameEn: String, val gruppen: List<List<Int>>, val ausgefallen: Set<Int>, val stand: Int?, val solo: Boolean = false) {
    constructor(n: Nachricht?) : this(wort(n?.get("name")), wort(n?.get("nameEn")), tafel(n?.get("gruppen")), zahlen(n?.get("ausgefallen")).toSet(), zahl(n?.get("stand")), n?.get("solo") == true)
}

/** Noten einzeln, gleiche erlaubt: AJS 3.0 und die Notensumme im Team Match der WDSF (G.2). */
private val EINFACHE_AJS = setOf("ajs-3", "notensumme@1")

class AjsVorgabe(n: Nachricht) {
    data class Komponente(val kuerzel: String, val name: String)
    val verfahren = wort(n["verfahren"])
    val min = zahl(n["min"]) ?: 0
    val max = zahl(n["max"]) ?: 0
    val schritt = zahl(n["schritt"]) ?: 0
    val solo = n["solo"] == true
    val nurPraesentation = n["nurPraesentation"] == true
    /** AJS 24: Kreuze oder Plätze statt einer Punktsumme; im Finale jeder Wert nur einmal, sonst [verlangt] Kreuze je Wert. */
    val skating = n["skating"] == true
    val finale = n["finale"] == true
    val verlangt = zahl(n["verlangt"]) ?: 0
    /** Werte je Paar, wie der Turnierrechner sie nennt: Team Match einer, AJS 24 einer bis vier, Vorträge bis fünf; ohne Angabe im Solotanz zwei. */
    val spalten = zahl(n["werte"])?.takeIf { it > 0 } ?: if (solo && !skating) 2 else 1
    /** Je Wert die Komponenten, die er umfasst. */
    val komponenten: List<List<Komponente>> = liste(n["komponentenNamen"]).map { w -> liste(w).mapNotNull { karte(it) }.map { Komponente(wort(it["kuerzel"]), wort(it["name"])) } }
        .ifEmpty { liste(n["komponenten"]).map { listOf(Komponente(wort(it), "")) } }
}

/** Wertungsgebiet einer Formationsrunde; [nullErlaubt] = 0 Punkte erlaubt (Lift). */
data class Gebiet(val kuerzel: String, val name: String, val nullErlaubt: Boolean) {
    constructor(n: Nachricht) : this(wort(n["kuerzel"]), wort(n["name"]), n["null"] == true)
}

/** Eine freigegebene Runde, bei absoluter Wertung ein einzelner Tanz. */
class Runde(n: Nachricht) {
    val freigabe = wort(n["freigabe"])
    val turnierId = zahl(n["turnierId"]) ?: 0
    val runde = zahl(n["runde"]) ?: 0
    val tanz = zahl(n["tanz"])
    val passt = n["passt"] == true
    val fertig = n["rundeFertig"] == true
    val art = wort(n["art"])
    val turnier = wort(n["turnier"])
    val turnierEn = wort(n["turnierEn"])
    val name = wort(n["rundenName"])
    val nameEn = wort(n["rundenNameEn"])
    val starter = wort(n["starter"])
    val starterEn = wort(n["starterEn"])
    val startnummern = zahlen(n["startnummern"])
    val taenze = liste(n["taenze"]).map { Tanz(karte(it)) }
    val kreuzvorgabe = zahl(n["kreuzvorgabe"]) ?: 0
    /** WDSF: Bestätigen und Absenden nur mit genau der verlangten Kreuzzahl. */
    val kreuzzahlFest = n["kreuzzahlFest"] == true
    /** Battle: Die Gruppen sind Paarungen, in jeder bekommt einer das Kreuz. */
    val begegnungen = n["begegnungen"] == true
    /** Paare, die aufgehört haben zu tanzen, teilen sich im Finale den letzten Platz (WDSF 7.20, TSO F I 6.7.5). */
    val mehrereLetzte = n["mehrereLetzte"] == true
    /** DTV, in jeder Runde: Der Wertungsrichter erkennt einen Lift und wertet „L“ (TSO F I 6.7.2), siehe [Bogen.lifts]. */
    val lift = n["lift"] == true
    val ajs = karte(n["ajs"])?.let { AjsVorgabe(it) }
    val unterschrift = n["unterschrift"] == true
    /** WDSF 7.17: Gedächtnisstütze je Paar und Tanz, siehe [Bogen.merk]. */
    val merkpunkte = n["merkpunkte"] == true
    /** Der Wertungsrichter darf Vorgemerkte auf einmal ankreuzen, auch bei der WDSF (7.7 verbietet nur das Umwandeln von selbst); nicht im Battle. */
    val merkKreuze = n["merkKreuze"] == true
    /** WDSF 7.21: Ein Paar, das auf dem Bogen fehlt, lässt sich melden. */
    val paarMelden = n["paarMelden"] == true
    /** Formation: Diese Gebiete bepunktet der Wertungsrichter vor den Kreuzen oder Plätzen; sonst leer. */
    val gebiete = liste(n["gebiete"]).mapNotNull { karte(it) }.map { Gebiet(it) }
    val punkteMax = zahl(n["punkteMax"]) ?: 10
    /** Startfolge der Punkteingabe. */
    val folge = zahlen(n["folge"]).filter { it in startnummern }.ifEmpty { startnummern }
    val taenzeGesamt = zahl(n["taenzeGesamt"]) ?: 0
    val uhrRest = zahl(karte(n["uhr"])?.get("restMs"))
    /** Stand des Bogens am Turnierrechner. */
    val bogen = karte(n["bogen"])

    val istAjs get() = art == "ajs"
    val istPlaetze get() = art == "plaetze"
    val istKreuze get() = art == "kreuze"

    /** false: Diese Fassung der App kann die Runde nicht richtig anzeigen und zeigt sie deshalb gar nicht. */
    val bekannt get() = startnummern.isNotEmpty() && taenze.isNotEmpty() && when (art) {
        "kreuze", "plaetze" -> true
        "ajs" -> ajs != null && (ajs.verfahren in EINFACHE_AJS || (ajs.verfahren == "ajs-skating@1" && ajs.skating)) && ajs.max > ajs.min && taenze.size == 1
        else -> false
    }

    /** Dieselben Starter und Tänze in derselben Reihenfolge? */
    val abdruck get() = "$art|${startnummern.joinToString(",")}|${taenze.joinToString(",") { it.name }}"
    /** Dieselbe Art und dieselben Tänze wie im [Bogen.abdruck] eines alten Bogens: Dann sind höchstens die Paare andere. */
    fun gleicheTaenze(alt: String): Boolean {
        val a = alt.split("|", limit = 3)
        val b = abdruck.split("|", limit = 3)
        return a.size == 3 && a[0] == b[0] && a[2] == b[2]
    }
    /** Die Tänze im [Bogen.abdruck] eines alten Bogens, wenn Art und Paare dieselben sind; sonst null. */
    fun alteTaenze(alt: String): List<String>? {
        val a = alt.split("|", limit = 3)
        val b = abdruck.split("|", limit = 3)
        return if (a.size == 3 && a[0] == b[0] && a[1] == b[1]) a[2].split(",") else null
    }
    val kuerzel get() = gebiete.map { it.kuerzel }
    fun spalte(nr: Int) = startnummern.indexOf(nr)
    fun leererBogen(): Bogen {
        val zeilen = if (istAjs) 1 else taenze.size
        fun leer(n: Int) = MutableList(n) { MutableList(startnummern.size) { if (istAjs) -1 else 0 } }
        return Bogen(leer(zeilen), leer(if (istAjs) (ajs?.spalten ?: 1) - 1 else 0))
    }
}

/** Die eigene Wertung einer Runde, wie sie auf dem Gerät liegt. */
class Bogen(var werte: MutableList<MutableList<Int>>, var werte2: MutableList<MutableList<Int>> = mutableListOf()) {
    var revision = 0
    var gesendet = 0            // zuletzt quittierte Revision
    var abgesendet = false      // vom Turnierrechner quittiert
    var ausstehend = false      // abgesendet, Quittung fehlt noch
    var bestaetigt = false      // trotz abweichender Kreuzzahl
    var verworfen = 0
    var fest = listOf<Int>()    // Kreuze, Plätze: je Tanz der bestätigte Stand; AJS: je Starter 1
    var unterschrift = listOf<List<Int>>()
    // Formation: punkte[Gebiet][Starter], -1 = offen; gebiete = Kürzel, zu denen sie gehören.
    var gebiete = listOf<String>()
    var punkte = listOf<List<Int>>()
    /** Je Tanz die Startnummern mit „L“, aufsteigend; leer = nirgends. In der Endrunde haben sie keinen Platz, sonst bleibt ihr Kreuz, wie es ist. */
    var lifts = listOf<List<Int>>()
    /** Merkpunkte, „Tanzindex:Startnummer“ → 1 bis [MERK_MAX]. Sie bleiben auf dem Gerät, werden nie gesendet und nie von selbst zu einem Kreuz (WDSF 7.7). */
    var merk = mapOf<String, Int>()
    var kurz = ""
    var wdsf: Int? = null       // Prüfsumme des Turnierrechners
    // Zu welcher Runde er gehört, falls sie unter neuer Kennung wiederkommt.
    var turnierId = 0
    var runde = 0
    var tanz: Int? = null
    var abdruck = ""

    /** Etwas, das der Turnierrechner noch nicht hat. */
    val offen get() = ausstehend || (!abgesendet && revision > gesendet)

    /** Absolute Wertung: die Zeile mit dem [k]-ten Wert je Starter, ab 0. */
    fun ajsZeile(k: Int) = if (k == 0) werte[0] else werte2[k - 1]
    fun liftsIn(tanz: Int) = lifts.getOrElse(tanz) { emptyList() }
    fun merkpunkte(tanz: Int, nr: Int) = merk["$tanz:$nr"] ?: 0
    /** 0, 1, 2, 3 und wieder 0. */
    fun merkeWeiter(tanz: Int, nr: Int) {
        val n = (merkpunkte(tanz, nr) + 1) % (MERK_MAX + 1)
        merk = if (n > 0) merk + ("$tanz:$nr" to n) else merk - "$tanz:$nr"
    }

    fun gehoertZu(r: Runde) { turnierId = r.turnierId; runde = r.runde; tanz = r.tanz; abdruck = r.abdruck }
    fun passtZu(r: Runde): Boolean {
        fun gleich(t: List<List<Int>>, zeilen: Int) = t.size == zeilen && t.all { it.size == r.startnummern.size }
        return gleich(werte, if (r.istAjs) 1 else r.taenze.size) && (r.ajs == null || r.ajs.spalten == 1 || gleich(werte2, r.ajs.spalten - 1))
    }

    fun alsJson(): Nachricht = mapOf(
        "werte" to werte, "werte2" to werte2, "revision" to revision, "gesendet" to gesendet, "abgesendet" to abgesendet, "ausstehend" to ausstehend,
        "bestaetigt" to bestaetigt, "verworfen" to verworfen, "fest" to fest, "unterschrift" to unterschrift, "kurz" to kurz, "wdsf" to wdsf,
        "turnierId" to turnierId, "runde" to runde, "tanz" to tanz, "abdruck" to abdruck,
    ) + (if (gebiete.isEmpty()) emptyMap() else mapOf("gebiete" to gebiete, "punkte" to punkte)) + (if (lifts.isEmpty()) emptyMap() else mapOf("lifts" to lifts)) + if (merk.isEmpty()) emptyMap() else mapOf("merk" to merk)

    companion object {
        const val MERK_MAX = 3
        fun lies(n: Nachricht): Bogen = Bogen(kopie(tafel(n["werte"])), kopie(tafel(n["werte2"]))).apply {
            revision = zahl(n["revision"]) ?: 0
            gesendet = zahl(n["gesendet"]) ?: 0
            abgesendet = n["abgesendet"] == true
            ausstehend = n["ausstehend"] == true
            bestaetigt = n["bestaetigt"] == true
            verworfen = zahl(n["verworfen"]) ?: 0
            fest = zahlen(n["fest"])
            unterschrift = tafel(n["unterschrift"])
            gebiete = liste(n["gebiete"]).map { wort(it) }
            punkte = tafel(n["punkte"])
            lifts = tafel(n["lifts"])
            merk = karte(n["merk"]).orEmpty().mapNotNull { (k, x) -> zahl(x)?.let { k to it } }.toMap()
            kurz = wort(n["kurz"])
            wdsf = zahl(n["wdsf"])
            turnierId = zahl(n["turnierId"]) ?: 0
            runde = zahl(n["runde"]) ?: 0
            tanz = zahl(n["tanz"])
            abdruck = wort(n["abdruck"])
        }
        private fun kopie(t: List<List<Int>>) = t.map { it.toMutableList() }.toMutableList()
    }

    fun vergissPunkte() { gebiete = emptyList(); punkte = emptyList() }

    /**
     * Gleicht mit dem Stand des Turnierrechners ab. Was hier neuer ist oder gerade abgesendet wird, bleibt.
     * Ergebnis ist der Hinweis dazu: „korrektur“ = abgesendeter Bogen wieder offen, „anderesGeraet“ = hier Ungesendetes ersetzt.
     */
    fun gleicheAb(r: Runde): String? {
        val s = r.bogen
        val sRevision = zahl(s?.get("revision")) ?: 0
        // Der Rechner weiß weniger, als er quittiert hat (Neustart, bevor der Stand auf der Platte war): noch einmal senden.
        if (!abgesendet && !ausstehend && gesendet > sRevision) gesendet = sRevision
        // Ging die Quittung verloren und ist der Bogen inzwischen zur Korrektur geöffnet (R4-WT-2), war die Abgabe angekommen:
        // nicht noch einmal senden, sondern unten wieder öffnen.
        if (ausstehend && s != null && s["abgesendet"] != true && s["korrektur"] == true && sRevision > revision) {
            ausstehend = false
            abgesendet = true
        }
        // Seit der letzten Quittung hat ein anderes Gerät weitergewertet (Tausch): Sein Stand gilt.
        var hinweis: String? = null
        if (s?.get("eigen") == false && sRevision > gesendet) {
            if (offen) hinweis = "anderesGeraet"
            ausstehend = false
            unterschrift = emptyList()
            revision = gesendet
        }
        if (s == null || ausstehend) return hinweis
        val sAbgesendet = s["abgesendet"] == true
        val sVerworfen = zahl(s["verworfen"]) ?: 0
        val neu = lies(s)
        val leer = r.leererBogen()
        fun nimm() {
            val passt = neu.passtZu(r)
            werte = if (passt) neu.werte else leer.werte // ohne Bogen schickt der Rechner bei AJS eine leere Zeile
            werte2 = if (passt && leer.werte2.isNotEmpty()) neu.werte2 else leer.werte2 // bei einem Wert je Paar bleibt sie leer, auch wenn der Rechner eine schickt
            lifts = if (passt) neu.lifts else emptyList()
            revision = sRevision
            gesendet = sRevision
            // Der Rechner schickt Punkte nur, wenn sie zu den Gebieten der Runde gehören.
            gebiete = if (r.gebiete.isNotEmpty() && s["punkte"] is List<*>) r.kuerzel else emptyList()
            punkte = if (gebiete.isEmpty()) emptyList() else neu.punkte
        }
        if (sRevision >= revision || sAbgesendet) { nimm(); if ("fest" in s) fest = neu.fest }
        if (sVerworfen > verworfen) { nimm(); fest = emptyList(); verworfen = sVerworfen; vergissPunkte() }
        if (sAbgesendet) { abgesendet = true; return hinweis }
        if (!abgesendet) return hinweis
        abgesendet = false // alles wieder offen, danach neu unterschreiben
        fest = emptyList()
        unterschrift = emptyList()
        return "korrektur"
    }
}

data class Kreuzstand(val n: Int, val v: Int) {
    val ok get() = if (v > 0) n == v else n > 0
    val abweichend get() = v > 0 && n != v
    val zuViele get() = v > 0 && n > v
}
/**
 * [letzte]: so viele Paare teilen sich zulässig den letzten Platz (sonst 0), Lifts mitgezählt.
 * [letzter]: der letzte Platz; neben einem „L“ (schlechteste Wertung, TSO F I 6.7.2) der letzte der Runde, sonst [n].
 */
data class Platzstand(val n: Int, val vergeben: Int, val doppelt: List<Int>, val fehlt: List<Int>, val letzte: Int = 0, val letzter: Int = n) {
    /** Diese Plätze lassen sich vergeben. */
    val auswahl get() = (1..n).toList() + if (letzter > n) listOf(letzter) else emptyList()
    val ok get() = doppelt.isEmpty() && fehlt.isEmpty()
    /** Für Zählleiste und Tanzliste. Ein geteilter letzter Platz ist zulässig, kann aber ein Vertipper sein: nie „alle vergeben“. */
    val aussage get() = if (letzte > 0) Satz("geteilterLetzter", letzter, letzte) else if (ok) Satz("plaetzeVoll") else Satz("plaetzeOffen", vergeben, n)
}
/** Ein Eingabefeld der absoluten Wertung; [k] = der wievielte Wert des Paars, ab 0. */
data class AjsFeld(val nr: Int, val k: Int = 0)
/** AJS 24: Werte, die der Wertungsrichter noch klären muss; [waehlen] = so viele der Paare kommen weiter, 0 = im Finale doppelt vergeben. */
data class AjsUnklar(val k: Int, val wert: Int, val nummern: List<Int>, val waehlen: Int)
/** Ein Eingabefeld der Punkte je Wertungsgebiet; [gebiet] zählt ab 0. */
data class Punktfeld(val nr: Int, val gebiet: Int)
/** Kreuze oder Plätze aus den Summen; [gleich]: Startnummern, zwischen denen die Summe nicht entscheidet. */
data class Punktvorschlag(val werte: List<Int>, val gleich: List<Int>)

/** Was mit einem Bogen aus dem QR-Film geschieht; [satz] = warum er nicht übernommen wird. */
enum class Filmstand(val satz: String? = null) {
    NEU, GLEICH, FRAGE, ABGESENDET("filmAbgesendet"), VERWORFEN("filmVerworfen"), BESTAETIGT("filmBestaetigt"), PASST_NICHT("filmPasstNicht")
}

object Regeln {
    const val FELD_B = 1000 // Unterschriftsfeld wie am Turnierrechner geprüft
    const val FELD_H = 300
    const val MAX_STRICHE = 150
    const val MAX_ZAHLEN = 7000

    fun kreuzStand(r: Runde, b: Bogen, i: Int) = Kreuzstand(b.werte[i].count { it == 1 }, r.kreuzvorgabe)

    /** Kreuz setzen oder zurücknehmen. Je Paar gilt eine Wertung: Ein Kreuz löst „L“ ab. */
    fun wechsleKreuz(r: Runde, b: Bogen, i: Int, nr: Int) {
        if (nr in b.liftsIn(i)) wechsleLift(r, b, i, nr)
        b.werte[i][r.spalte(nr)] = 1 - b.werte[i][r.spalte(nr)]
        if (r.begegnungen && b.werte[i][r.spalte(nr)] == 1) // das neue Kreuz löst das des Gegners ab
            r.taenze[i].gruppen.firstOrNull { nr in it }?.forEach { if (it != nr && it in r.startnummern) b.werte[i][r.spalte(it)] = 0 }
    }

    /** Wer im Finale in diesem Tanz keinen Platz bekommt: ausgefallen oder mit „L“ gewertet. */
    fun ohnePlatz(r: Runde, b: Bogen, i: Int): Set<Int> = r.taenze[i].ausgefallen + b.liftsIn(i)
    /**
     * „L“ setzen oder zurücknehmen. In der Endrunde gibt das Paar seinen Platz frei, wer dahinter lag, rückt auf:
     * Die Reihenfolge des Wertungsrichters bleibt. In den anderen Runden steht „L“ an der Stelle des Kreuzes.
     */
    fun wechsleLift(r: Runde, b: Bogen, i: Int, nr: Int) {
        if (!r.lift || nr !in r.startnummern || nr in r.taenze[i].ausgefallen) return
        val neu = nr !in b.liftsIn(i)
        val lifts = r.taenze.indices.map { t -> b.liftsIn(t).let { if (t != i) it else if (neu) (it + nr).sorted() else it - nr } }
        val w = b.werte[i]
        val vorher = if (r.istPlaetze) platzStand(r, b, i).letzter else 0
        val hatte = lifte(r, b, i) > 0
        b.lifts = if (lifts.all { it.isEmpty() }) emptyList() else lifts
        val platz = w[r.spalte(nr)]
        if (neu) w[r.spalte(nr)] = 0
        if (!r.istPlaetze) return
        val stand = platzStand(r, b, i)
        // Wer sich den letzten Platz schon teilte (auch mit einem Lift), bleibt dort; ein einzelner Letzter rückt auf wie die übrigen.
        val auf = w.indices.filter { w[it] == vorher && r.startnummern[it] !in r.taenze[i].ausgefallen }
        val geteilt = if (r.mehrereLetzte && auf.size + (if (neu && platz == vorher) 1 else 0) >= (if (hatte) 1 else 2)) auf else emptyList()
        for (s in geteilt) w[s] = stand.letzter
        if (!neu) return
        if (platz > 0) for (s in w.indices) if (w[s] > platz && s !in geteilt) w[s]--
        val frei = w.none { it == stand.n } // sonst wäre der letzte Platz unbemerkt doppelt
        for (s in w.indices) if (w[s] > stand.n && s !in geteilt) w[s] = if (frei) stand.n else 0
    }
    private fun lifte(r: Runde, b: Bogen, i: Int) = b.liftsIn(i).count { it !in r.taenze[i].ausgefallen }

    /** Paare mit genau [m] Merkpunkten, die noch ein Kreuz bekommen können. */
    fun vorgemerkt(r: Runde, b: Bogen, i: Int, m: Int) =
        r.startnummern.filter { b.werte[i][r.spalte(it)] != 1 && b.merkpunkte(i, it) == m && it !in r.taenze[i].ausgefallen && it !in b.liftsIn(i) }
    fun kreuzeAn(r: Runde, b: Bogen, i: Int, nummern: List<Int>) { for (nr in nummern) if (nr !in r.taenze[i].ausgefallen) b.werte[i][r.spalte(nr)] = 1 }
    fun uebernimmMerk(r: Runde, b: Bogen, i: Int, m: Int) { if (r.merkKreuze) kreuzeAn(r, b, i, vorgemerkt(r, b, i, m)) }
    /** Vorschlag bei zu wenigen Kreuzen: von drei Merkpunkten abwärts, nur ganze Gruppen. Passt eine nicht mehr ganz, entscheidet der Wertungsrichter. */
    fun auffuellbar(r: Runde, b: Bogen, i: Int): List<Int> {
        if (!r.merkKreuze) return emptyList()
        val st = kreuzStand(r, b, i)
        val liste = ArrayList<Int>()
        for (m in Bogen.MERK_MAX downTo 1) {
            val gruppe = vorgemerkt(r, b, i, m)
            if (st.n + liste.size + gruppe.size > st.v) break
            liste += gruppe
        }
        return liste.sorted()
    }

    /** Wer keinen Platz bekommt, zählt nicht; die übrigen teilen sich 1 bis n (wie am Turnierrechner). */
    fun platzStand(r: Runde, b: Bogen, i: Int): Platzstand {
        val aus = ohnePlatz(r, b, i)
        val werte = b.werte[i].filterIndexed { s, _ -> r.startnummern[s] !in aus }
        val alle = 1..r.startnummern.size
        val n = werte.size
        val lifte = lifte(r, b, i)
        if (r.mehrereLetzte && lifte > 0) { // neben „L“ gibt es den letzten Platz der Runde weiter, auch für mehrere
            val letzter = r.startnummern.size
            val hinten = werte.count { it == letzter }
            val doppelt = alle.filter { p -> p < letzter && werte.count { it == p } > 1 }
            val fehlt = (1..minOf(n, maxOf(1, n - hinten))).filter { it !in werte }
            return Platzstand(n, werte.count { it in 1..n || it == letzter }, doppelt, fehlt, if (hinten > 0 && doppelt.isEmpty() && fehlt.isEmpty()) hinten + lifte else 0, letzter)
        }
        val k = werte.count { it == n }
        if (r.mehrereLetzte && k in 2 until n && werte.filter { it != n }.sorted() == (1..n - k).toList()) return Platzstand(n, n, emptyList(), emptyList(), k)
        return Platzstand(n, werte.count { it in 1..n }, alle.filter { p -> werte.count { it == p } > 1 }, (1..n).filter { it !in werte })
    }

    /** Bestätigte Tänze sind fest. Ändert sich der Stand des Tanzes am Rechner (Ausfall, andere Kreuzzahl), ist er wieder offen. */
    fun istFest(r: Runde, b: Bogen, i: Int): Boolean {
        val f = b.fest.getOrElse(i) { 0 }
        return f != 0 && (r.taenze[i].stand == null || f == r.taenze[i].stand)
    }
    /** Nächster offener Tanz ab [ab], von vorn weiter; -1 = alle bestätigt. */
    fun offenerTanz(r: Runde, b: Bogen, ab: Int): Int = r.taenze.indices.map { (ab + it) % r.taenze.size }.firstOrNull { !istFest(r, b, it) } ?: -1

    /** WDSF 7.9: je Heat eine eigene Seite; sonst stehen alle Gruppen untereinander. */
    fun seiten(r: Runde, i: Int) = if (r.istAjs || (r.istKreuze && r.kreuzzahlFest)) heats(r, i).size else 1
    fun heats(r: Runde, i: Int): List<List<Int>> =
        r.taenze[i].gruppen.map { g -> g.filter { it in r.startnummern } }.filter { it.isNotEmpty() }.ifEmpty { listOf(r.startnummern) }
            .let { if (r.ajs?.solo == true) it.flatten().map { nr -> listOf(nr) } else it } // Solotanz: einer nach dem anderen, gewertet wird nach jedem Auftritt

    /** AJS: Paare, die in diesem Heat noch unbestätigt sind. */
    fun ajsHeatOffen(r: Runde, b: Bogen, heat: List<Int>) = heat.any { it !in r.taenze[0].ausgefallen && b.fest.getOrElse(r.spalte(it)) { 0 } == 0 } ||
        (r.ajs?.skating == true && ajsOffen(r, b, heat).isNotEmpty()) // AJS 24: Bestätigte Paare bleiben änderbar, ohne Wert ist der Heat wieder offen
    fun ajsHeat(r: Runde, b: Bogen) = heats(r, 0).indexOfFirst { ajsHeatOffen(r, b, it) }
    /** Leere Felder eines Heats in Zeilenreihenfolge. */
    fun ajsOffen(r: Runde, b: Bogen, heat: List<Int>): List<AjsFeld> = heat.filter { it !in r.taenze[0].ausgefallen }.flatMap { nr ->
        val s = r.spalte(nr)
        List(r.ajs?.spalten ?: 1) { AjsFeld(nr, it) }.filter { b.ajsZeile(it.k)[s] < 0 }
    }
    /** AJS 24: Wer hat diesen Wert im Finale schon? 0 = niemand. */
    fun ajsBelegt(r: Runde, b: Bogen, f: AjsFeld, wert: Int): Int {
        if (r.ajs?.skating != true || !r.ajs.finale) return 0
        return r.startnummern.withIndex().find { (s, nr) -> nr != f.nr && nr !in r.taenze[0].ausgefallen && b.ajsZeile(f.k)[s] == wert }?.value ?: 0
    }
    /** AJS 24, wie src/kern/ajs24.cpp: im Finale doppelte Werte, sonst je Wert ein Gleichstand an der Grenze. Ausgefallene zählen in der Auswahlrunde mit, wenn sie schon einen Wert haben. */
    fun ajsUnklar(r: Runde, b: Bogen): List<AjsUnklar> {
        val a = r.ajs?.takeIf { it.skating && (it.finale || it.verlangt > 0) } ?: return emptyList()
        return (0 until a.spalten).flatMap { k ->
            val reihe = r.startnummern.mapIndexed { s, nr -> nr to b.ajsZeile(k)[s] }
                .filter { (nr, w) -> nr !in r.taenze[0].ausgefallen || (!a.finale && w >= 0) }.sortedWith(compareBy({ -it.second }, { it.first }))
            fun mit(w: Int) = reihe.filter { it.second == w }.map { it.first }
            when {
                a.finale -> reihe.map { it.second }.distinct().filter { it >= 0 && mit(it).size > 1 }.map { AjsUnklar(k, it, mit(it), 0) }
                a.verlangt >= reihe.size || reihe.any { it.second < 0 } || reihe[a.verlangt - 1].second != reihe[a.verlangt].second -> emptyList()
                else -> reihe[a.verlangt].second.let { w -> listOf(AjsUnklar(k, w, mit(w), a.verlangt - reihe.count { it.second > w })) }
            }
        }
    }
    /** Die Gewählten steigen um einen Schritt; steht der Wert schon ganz oben, sinken die anderen. */
    fun ajsWaehle(r: Runde, b: Bogen, u: AjsUnklar, gewaehlt: List<Int>) {
        val a = r.ajs ?: return
        val hoch = u.wert + a.schritt <= a.max
        for (nr in u.nummern) if ((nr in gewaehlt) == hoch) b.ajsZeile(u.k)[r.spalte(nr)] += if (hoch) a.schritt else -a.schritt
    }
    /** AJS 24: Werte, die mindestens 3,0 neben der Mitte der eigenen Wertung liegen, meist ein Tippfehler. */
    fun ajsAusreisser(r: Runde, b: Bogen): List<AjsFeld> {
        val a = r.ajs?.takeIf { it.skating } ?: return emptyList()
        return (0 until a.spalten).flatMap { k ->
            val z = r.startnummern.mapIndexed { s, nr -> nr to b.ajsZeile(k)[s] }.filter { (nr, w) -> w >= 0 && nr !in r.taenze[0].ausgefallen }
            val da = z.map { it.second }.sorted()
            if (da.size < 3) return@flatMap emptyList()
            val mitte2 = da[(da.size - 1) / 2] + da[da.size / 2]
            z.filter { kotlin.math.abs(2 * it.second - mitte2) >= 600 }.map { AjsFeld(it.first, k) }
        }
    }
    /** AJS 24 wertet in Zehnteln: 8,5. */
    fun zehntel(v: Int) = Satz("dezimal", v / 100, v % 100 / 10)
    fun ajsUnklarSatz(r: Runde, u: AjsUnklar): Satz {
        val x = Satz(if (u.waehlen > 0) "grenzeOffen" else "wertMehrfach", zehntel(u.wert), u.nummern.joinToString(", "))
        val was = r.ajs?.komponenten?.getOrNull(u.k)?.joinToString(" + ") { it.kuerzel }.orEmpty()
        return if (r.ajs?.spalten == 1 || was.isEmpty()) x else Satz("mitKriterium", was, x)
    }
    /** Bruchteile der AJS-Tastatur (0, 25, 50, 75), leer = Raster passt nicht zu zwei Tippern. */
    fun ajsTeile(a: AjsVorgabe): List<Int> =
        if (a.schritt <= 0 || 100 % a.schritt != 0 || a.min % a.schritt != 0 || 100 / a.schritt > 10) emptyList() else List(100 / a.schritt) { it * a.schritt }

    fun allesBestaetigt(r: Runde, b: Bogen) = (if (r.istAjs) ajsHeat(r, b) else offenerTanz(r, b, 0)) < 0

    /** Was dem Absenden entgegensteht. */
    fun maengel(r: Runde, b: Bogen): List<Satz> = when {
        r.istAjs -> ajsOffen(r, b, r.startnummern).size.let { if (it > 0) listOf(Satz("ajsFehlend", it)) else emptyList() } + ajsUnklar(r, b).map { ajsUnklarSatz(r, it) }
        r.istPlaetze -> r.taenze.flatMapIndexed { i, t ->
            val st = platzStand(r, b, i)
            st.doppelt.map { Satz("platzDoppelt", it).bei(t) } + st.fehlt.map { Satz("platzFehlt", it).bei(t) }
        }
        r.kreuzzahlFest -> kreuzabweichungen(r, b)
        else -> emptyList()
    }
    /** Tänze, deren Kreuzzahl von der Vorgabe abweicht, und was nicht zu den Punkten passt: Warnung, nur mit [Runde.kreuzzahlFest] ein Hindernis. */
    fun abweichungen(r: Runde, b: Bogen): List<Satz> =
        (if (r.istKreuze) kreuzabweichungen(r, b) else if (r.istPlaetze) geteilteLetzte(r, b) else emptyList()) + punktmaengel(r, b)
    /** Hinweise über den Kreuzen eines Tanzes: Kreuz für ein ausgefallenes Paar, zwei Kreuze in einer Begegnung. */
    fun kreuzhinweise(r: Runde, b: Bogen, i: Int): List<Satz> {
        val aus = r.taenze[i].ausgefallen
        fun an(nr: Int) = b.werte[i][r.spalte(nr)] == 1
        // Zwei Kreuze kommen von einem Gerät mit älterem Programmstand: Der Turnierrechner nimmt so keine Bestätigung an.
        val beide = if (r.begegnungen) heats(r, i).map { g -> g.filter { it !in aus && an(it) } }.filter { it.size > 1 } else emptyList()
        return r.startnummern.filter { it in aus && an(it) }.map { Satz("kreuzAusgefallen", it) } + beide.map { Satz("beideKreuz", it[0], it[1]) }
    }
    /** Kreuze für Paare, die schon zum ersten Tanz ausgefallen sind: Danach fragt der Turnierrechner beim Absenden. */
    fun kreuzeOhnePaar(r: Runde, b: Bogen): List<Satz> = if (!r.istKreuze) emptyList() else r.startnummern.filter { it in r.taenze[0].ausgefallen }.mapNotNull { nr ->
        val n = b.werte.count { it[r.spalte(nr)] == 1 }
        if (n == 0) null else if (n == 1) Satz("kreuzTanztNicht", nr) else Satz("kreuzeTanztNicht", nr, n)
    }
    /**
     * Zeilen der Rückfrage nach der Warnung des Turnierrechners. true: Es geht nicht nur um die Kreuzzahl, die Überschrift bleibt allgemein.
     * Kennt nur der Turnierrechner den Grund, beginnen seine Zeilen zu einzelnen Paaren mit „Nr.“.
     */
    fun absendefrage(r: Runde, b: Bogen, warnungen: List<String>): Pair<Boolean, List<Satz>> {
        val ohnePaar = kreuzeOhnePaar(r, b)
        val eigene = abweichungen(r, b) + ohnePaar
        val pruefen = r.istPlaetze || ohnePaar.isNotEmpty() || punktmaengel(r, b).isNotEmpty() || (eigene.isEmpty() && warnungen.any { it.startsWith("Nr. ") })
        return pruefen to eigene.ifEmpty { warnungen.map { Satz("roh", it) } }
    }
    /** Mehrere Paare auf dem letzten Platz: zulässig, aber nur mit Rückfrage. */
    private fun geteilteLetzte(r: Runde, b: Bogen) = r.taenze.mapIndexedNotNull { i, t ->
        platzStand(r, b, i).let { st -> if (st.letzte > 0) Satz(if (st.letzter > st.n) "mehrereLetzteLift" else "mehrereLetzte", st.letzter, st.letzte).bei(t) else null }
    }
    private fun kreuzabweichungen(r: Runde, b: Bogen) = r.taenze.mapIndexedNotNull { i, t ->
        val st = kreuzStand(r, b, i)
        if (st.ok) null else if (st.v > 0) Satz("kreuze", st.n, st.v).bei(t) else Satz("kreuzeOhneVorgabe", st.n).bei(t)
    }

    // --- Punkte je Wertungsgebiet (Formation, wie src/kern/punktzettel.cpp) -----------------
    // Die Summe bestimmt Kreuz oder Platz, bei gleicher Summe entscheidet der Wertungsrichter selbst.
    /** Alle offen, wenn die Punkte zu anderen Gebieten gehören (WR-Gruppen neu gelost). */
    fun punkteVon(r: Runde, b: Bogen): List<List<Int>> =
        if (b.gebiete == r.kuerzel && b.punkte.size == r.gebiete.size && b.punkte.all { it.size == r.startnummern.size }) b.punkte
        else r.gebiete.map { r.startnummern.map { -1 } }
    /** Je Starter die Summe; -1 = noch nicht vollständig. */
    fun punktsummen(r: Runde, b: Bogen): List<Int> {
        val p = punkteVon(r, b)
        return r.startnummern.indices.map { s -> if (p.any { it[s] < 0 }) -1 else p.sumOf { it[s] } }
    }
    private class Punktzeile(val nr: Int, val s: Int, val summe: Int, val wert: Int)
    private fun punktzeilen(r: Runde, b: Bogen): List<Punktzeile> {
        val summen = punktsummen(r, b)
        return r.startnummern.mapIndexed { s, nr -> Punktzeile(nr, s, summen[s], b.werte[0][s]) }.filter { it.nr !in r.taenze[0].ausgefallen }
    }
    /** Offene Felder in Startfolge. */
    fun punkteOffen(r: Runde, b: Bogen): List<Punktfeld> {
        val p = punkteVon(r, b)
        return r.folge.filter { it !in r.taenze[0].ausgefallen }.flatMap { nr -> p.indices.filter { p[it][r.spalte(nr)] < 0 }.map { Punktfeld(nr, it) } }
    }
    /** Fehlende Punkte, und Kreuze oder Plätze, die den Summen widersprechen. */
    fun punktmaengel(r: Runde, b: Bogen): List<Satz> {
        if (r.gebiete.isEmpty()) return emptyList()
        val (offen, l) = punktzeilen(r, b).partition { it.summe < 0 }
        val fehlen = if (offen.isEmpty()) emptyList() else listOf(Satz("punkteFehlenBei", offen.joinToString(", ") { "${it.nr}" }))
        if (r.istPlaetze) return fehlen + l.filter { it.wert > 0 }.sortedBy { it.wert }.zipWithNext()
            .filter { (x, y) -> y.summe > x.summe && y.wert > x.wert }.map { (x, y) -> Satz("punktePlatz", x.nr, x.summe, x.wert, y.nr, y.summe, y.wert) }
        val ohne = l.filter { it.wert == 0 }.maxByOrNull { it.summe } ?: return fehlen
        return fehlen + l.filter { it.wert != 0 && it.summe < ohne.summe }.map { Satz("punkteKreuz", it.nr, it.summe, ohne.nr, ohne.summe) }
    }
    fun punktvorschlag(r: Runde, b: Bogen): Punktvorschlag {
        val werte = MutableList(r.startnummern.size) { 0 }
        val gleich = mutableListOf<Int>()
        val l = punktzeilen(r, b).filter { it.summe >= 0 }.sortedByDescending { it.summe }
        val v = r.kreuzvorgabe
        if (r.istPlaetze) l.forEachIndexed { i, z -> if (l.count { it.summe == z.summe } == 1) werte[z.s] = i + 1 else gleich += z.nr }
        else if (v > 0) {
            val grenze = if (l.size > v && l[v - 1].summe == l[v].summe) l[v].summe else -1
            l.forEachIndexed { i, z -> if (z.summe == grenze) gleich += z.nr else if (i < v) werte[z.s] = 1 }
        }
        return Punktvorschlag(werte, gleich)
    }
    /** Nach der Punkteingabe: Was schon vollständig ist und zu den Summen passt, bleibt. */
    fun uebernimmPunkte(r: Runde, b: Bogen) {
        val fertig = if (r.istPlaetze) platzStand(r, b, 0).ok else kreuzStand(r, b, 0).ok
        if (!fertig || punktmaengel(r, b).isNotEmpty()) b.werte[0] = punktvorschlag(r, b).werte.toMutableList()
    }

    /** Ein einzelner Tipper ist keine Unterschrift. */
    fun unterschriftGueltig(striche: List<List<Int>>) =
        striche.flatMap { s -> (2 until s.size step 2).map { hypot((s[it] - s[it - 2]).toDouble(), (s[it + 1] - s[it - 1]).toDouble()) } }.sum() >= 150

    // --- QR-Film von Digi zu Digi (Film.kt) ---------------------------------------------
    /** [lokal] liegt auf diesem Gerät, abgeglichen mit [Runde.bogen], dem Stand des Turnierrechners. */
    fun filmstand(r: Runde?, lokal: Bogen?, film: Bogen): Filmstand {
        if (r == null || lokal == null || !r.passt || !r.bekannt || !film.passtZu(r)) return Filmstand.PASST_NICHT
        val rechner = r.bogen?.let { Bogen.lies(it) }
        if (lokal.abgesendet || lokal.ausstehend || rechner?.abgesendet == true) return Filmstand.ABGESENDET
        if (film.verworfen < (rechner?.verworfen ?: 0)) return Filmstand.VERWORFEN
        fun fest(b: Bogen) = List(if (r.istAjs) r.startnummern.size else r.taenze.size) { b.fest.getOrElse(it) { 0 } }
        fun lifts(b: Bogen) = r.taenze.indices.map { b.liftsIn(it) }
        // Abgesendet heißt dort: alles bestätigt. Was der Turnierrechner davon noch nicht weiß, macht den Bogen nicht anders.
        if (film.werte == lokal.werte && (r.ajs?.spalten == 1 || film.werte2 == lokal.werte2) && lifts(film) == lifts(lokal) && punkteVon(r, film) == punkteVon(r, lokal)) {
            if (film.ausstehend) return Filmstand.NEU
            if (fest(film) == fest(lokal)) return Filmstand.GLEICH
        }
        if (rechner != null && rechner.passtZu(r) && andersBestaetigt(r, rechner, film)) return Filmstand.BESTAETIGT
        return if (lokal.offen || (rechner?.revision ?: 0) > film.gesendet) Filmstand.FRAGE else Filmstand.NEU
    }
    /** Ist am Turnierrechner etwas bestätigt, das im Film anders steht? Er nähme es nicht an („tanz_bestaetigt“). */
    private fun andersBestaetigt(r: Runde, rechner: Bogen, film: Bogen): Boolean = when {
        r.ajs?.skating == true -> false // bis zum Absenden bleibt dort alles änderbar
        r.istAjs -> r.startnummern.indices.any { s -> rechner.fest.getOrElse(s) { 0 } != 0 && (0 until r.ajs!!.spalten).any { film.ajsZeile(it)[s] != rechner.ajsZeile(it)[s] } }
        else -> r.taenze.indices.any { i -> istFest(r, rechner, i) && (film.werte[i] != rechner.werte[i] || film.liftsIn(i) != rechner.liftsIn(i) || (rechner.punkte.isNotEmpty() && punkteVon(r, film) != punkteVon(r, rechner))) }
    }
    /** Die Revision liegt über allen bekannten, damit dieser Stand gilt und noch hinausgeht. Die eigenen Merkpunkte bleiben. */
    fun uebernimmFilm(r: Runde, lokal: Bogen, film: Bogen) {
        val rechner = r.bogen?.let { Bogen.lies(it) }
        lokal.revision = maxOf(rechner?.revision ?: 0, lokal.revision, film.revision) + 1
        lokal.gesendet = rechner?.revision ?: 0 // genau diese: Sonst hielte der nächste Abgleich den Stand am Rechner für neuer
        lokal.verworfen = rechner?.verworfen ?: 0
        lokal.werte = film.werte
        lokal.werte2 = if (r.ajs?.spalten == 1) mutableListOf() else film.werte2
        lokal.ausstehend = film.ausstehend
        lokal.bestaetigt = film.bestaetigt
        lokal.fest = film.fest
        lokal.unterschrift = film.unterschrift
        lokal.gebiete = film.gebiete
        lokal.punkte = film.punkte
        lokal.lifts = film.lifts
    }
    /** Die Werte zum Abschreiben auf den Papierzettel, je Tanz eine Zeile, am Ende die Nummern mit „L“. Werte trennt das [komma] der Sprache. */
    fun klartext(r: Runde, b: Bogen, komma: String): List<Pair<Tanz, String>> {
        fun wert(v: Int) = if (v < 0) "–" else "${v / 100}$komma" + "${v % 100}".padStart(2, '0').let { if (r.ajs?.skating == true) it.take(1) else it }
        return r.taenze.mapIndexed { i, t ->
            val w = b.werte[i]
            val zeile = when {
                r.istAjs -> r.startnummern.mapIndexed { s, nr -> "$nr: " + List(r.ajs?.spalten ?: 1) { wert(b.ajsZeile(it)[s]) }.joinToString(" / ") }.joinToString("   ")
                r.istPlaetze -> w.indices.filter { w[it] > 0 }.sortedBy { w[it] }.joinToString("   ") { "${w[it]}: ${r.startnummern[it]}" }
                else -> r.startnummern.filterIndexed { s, _ -> w[s] == 1 }.joinToString(", ")
            }
            t to (listOf(zeile).filter { it.isNotEmpty() } + b.liftsIn(i).let { if (it.isEmpty()) emptyList() else listOf("L: " + it.joinToString(", ")) }).joinToString("   ").ifEmpty { "–" }
        }
    }

    // --- WDSF-Prüfsumme -----------------------------------------------------------------
    /** „Scoring checksum“: je Tanz SHA-1 über den Text der Wertung, dann SHA-1 darüber in der Reihenfolge der englischen Tanznamen. */
    private fun pruefsumme(taenze: List<Pair<String, String>>): Int {
        fun sha1(b: ByteArray) = MessageDigest.getInstance("SHA-1").digest(b)
        val h = sha1(taenze.sortedBy { it.first }.map { sha1(it.second.toByteArray()) }.fold(ByteArray(0)) { a, x -> a + x })
        return ((h[18].toInt() and 255) * 256 + (h[19].toInt() and 255)) % 10000
    }
    /** 875 wird „8.75“, 850 „8.5“, 900 „9“: so schreibt es das Beispiel der WDSF. */
    private fun ajsText(v: Int) = "${v / 100}" + "${v % 100}".padStart(2, '0').trimEnd('0').let { if (it.isEmpty()) "" else ".$it" }
    private fun textDesTanzes(r: Runde, b: Bogen, i: Int): String {
        val spalten = r.startnummern.indices.sortedBy { r.startnummern[it] }
        val w = b.werte[i]
        return when {
            r.istPlaetze -> spalten.filter { w[it] > 0 }.sortedBy { w[it] }.joinToString("") { "${r.startnummern[it]}" }
            r.istKreuze -> spalten.filter { w[it] == 1 }.joinToString("") { "${r.startnummern[it]}" }
            else -> spalten.filter { w[it] >= 0 && r.startnummern[it] !in r.taenze[0].ausgefallen }.joinToString("") {
                "${r.startnummern[it]}${ajsText(w[it])}" + b.werte2.map { z -> z.getOrElse(it) { -1 } }.filter { v -> v >= 0 }.joinToString("") { v -> ajsText(v) }
            }
        }
    }
    /** Prüfsumme der Runde; null, solange nicht alles abgesendet ist. AJS: [boegen] aller Tänze, jeder eine eigene Freigabe. */
    fun pruefsumme(boegen: List<Pair<Runde, Bogen>>): Int? {
        val r = boegen.firstOrNull()?.first ?: return null
        if (boegen.any { !it.second.abgesendet } || (r.istAjs && boegen.size != r.taenzeGesamt)) return null
        return pruefsumme(boegen.flatMap { (x, b) -> x.taenze.mapIndexed { i, t -> t.nameEn.ifEmpty { t.name } to textDesTanzes(x, b, i) } })
    }
}
