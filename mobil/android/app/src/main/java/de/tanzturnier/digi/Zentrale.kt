// Regeln der Verbindung zu den Turnierrechnern, ohne Android und ohne Netz (docs/digitale-wertung.md,
// „Digi-App: Suche und Verbindung“). Gegenstück: mobil/ios/Digi/Zentrale.swift, gleiche Regeln, gleiche Testfälle.
package de.tanzturnier.digi

const val PULS_MS = 1_000L
const val GETRENNT_MS = 5_000L   // so lange darf ein Rechner schweigen
const val BINDUNG_MS = 60_000L   // so lange hält eine feste Bindung ohne Kontakt
const val PIN_FRIST_MS = 3_000L  // so lange wird auf die Antworten aller Rechner gewartet
const val NOCHMAL_MS = 2_000L

typealias Nachricht = Map<String, Any?>

data class Turnier(val name: String, val flaeche: String, val rechner: String)
data class Besitzer(val rechner: Rechner, val name: String)

/** Wem das Digi fest gehört. Der Rechner beansprucht es mit jedem Puls, entschieden wird hier: Der erste behält es. */
class Bindung(besitzer: Besitzer?, geloest: Set<String>, jetzt: Long) {
    var besitzer: Besitzer? = besitzer; private set
    /** Am Digi gelöst, der Rechner weiß es noch nicht. */
    val geloest = geloest.toMutableSet()
    private var kontakt = jetzt

    /** Ohne Kontakt ist das Digi nach einer Minute frei; die Bindung lebt wieder auf, wenn sie bis dahin niemand übernimmt. */
    fun gilt(jetzt: Long) = besitzer != null && jetzt - kontakt <= BINDUNG_MS

    /** true: Dem Rechner noch einmal sagen, dass die Bindung hier gelöst wurde. */
    fun puls(r: Rechner, name: String, fest: Boolean, jetzt: Long): Boolean {
        val b = besitzer
        val meiner = b?.rechner?.schluessel == r.schluessel
        if (!fest) {
            geloest.remove(r.schluessel)
            if (meiner) besitzer = null
            return false
        }
        if (r.schluessel in geloest) return true
        // Dasselbe Programm nach einem Neustart auf einem anderen Port: gleiches Zertifikat, der alte Port schweigt.
        val umgezogen = b?.rechner?.k == r.k && jetzt - kontakt > GETRENNT_MS
        if (!meiner && !umgezogen && gilt(jetzt)) return false
        besitzer = Besitzer(r, name)
        kontakt = jetzt
        return false
    }

    fun loese(): Rechner? {
        val r = besitzer?.rechner ?: return null
        geloest.add(r.schluessel)
        besitzer = null
        return r
    }
}

/** Ein Treffer auf eine PIN; der [schein] ersetzt sie bei der Anmeldung. */
data class Treffer(val rechner: Rechner, val name: String, val schein: String, val wr: String, val turniere: List<String>)

sealed class PinErgebnis {
    data class Einer(val t: Treffer) : PinErgebnis()
    data class Mehrere(val t: List<Treffer>) : PinErgebnis()
    data class Warten(val sekunden: Int) : PinErgebnis()
    object Falsch : PinErgebnis()
    object Niemand : PinErgebnis()
}

/** Eine PIN geht an alle verbundenen Rechner; hier laufen die Antworten zusammen. */
class PinFrage(val nr: Int, offen: Set<String>, private val beginn: Long) {
    private val offen = offen.toMutableSet()
    private val treffer = mutableListOf<Treffer>()
    private var sperre = 0
    private var geantwortet = false

    fun antwort(schluessel: String, t: Treffer?, sekunden: Int) {
        if (!offen.remove(schluessel)) return
        geantwortet = true
        if (t != null) treffer += t
        sperre = maxOf(sperre, sekunden)
    }
    fun weg(schluessel: String) { offen.remove(schluessel) }

    fun ergebnis(jetzt: Long): PinErgebnis? = when {
        offen.isNotEmpty() && jetzt - beginn < PIN_FRIST_MS -> null
        treffer.size == 1 -> PinErgebnis.Einer(treffer[0])
        treffer.size > 1 -> PinErgebnis.Mehrere(treffer.toList())
        sperre > 0 -> PinErgebnis.Warten(sperre)
        geantwortet -> PinErgebnis.Falsch
        else -> PinErgebnis.Niemand
    }
}

/**
 * Eigenes Protokoll des Geräts (docs/diagnose.md): Verbindungen, Abbrüche, Fehler. Nie PINs oder Wertungen.
 * Jeder verbundene Turnierrechner bekommt es; was noch keiner hat, überlebt auch einen Neustart der App.
 * [beginn] muss höher sein als jede Nummer eines früheren Starts, sonst hielte der Rechner die Zeilen für bekannt.
 */
class Geraeteprotokoll(beginn: Long, alt: List<String> = emptyList(), private val uhrzeit: () -> String = { "" }) {
    private val zeilen = ArrayDeque(alt.takeLast(ZEILEN))
    private var erste = beginn
    private var bestaetigt = beginn - 1
    var stand = 0; private set  // ändert sich mit jeder Zeile und Quittung: Anlass zum Speichern

    fun vermerke(text: String) {
        zeilen += (uhrzeit() + " " + text).trim().take(250)
        if (zeilen.size > ZEILEN) { zeilen.removeFirst(); erste++ }
        stand++
    }

    /** Die nächsten Zeilen nach [bis], höchstens so viele, wie in eine Nachricht passen. */
    fun nach(bis: Long): Pair<Long, List<String>>? {
        val ab = maxOf(bis + 1, erste)
        var platz = ZEICHEN
        val teil = zeilen.drop((ab - erste).toInt()).takeWhile { platz -= it.length + 3; platz >= 0 }
        return if (teil.isEmpty()) null else ab to teil
    }

    /** Nummer der letzten Zeile. Mehr kann kein Rechner bestätigen; die Nummer kommt aus dem Netz. */
    val letzte get() = erste + zeilen.size - 1

    fun quittiert(bis: Long) { if (bis > bestaetigt) { bestaetigt = bis; stand++ } }
    fun ungesendet(): List<String> = zeilen.drop((bestaetigt + 1 - erste).coerceAtLeast(0).toInt())

    companion object {
        const val ZEILEN = 300
        const val ZEICHEN = 3500  // der Rechner nimmt 8 KB je Nachricht, Umlaute zählen doppelt
        const val NOCHMAL_MS = 10_000L
        const val VERSUCHE = 3    // ältere Turnierrechner antworten nie
    }
}

/** Was die Startseite zeigt. */
data class Startbild(
    val wr: String?,              // fest zugeordneter Wertungsrichter
    val turniere: List<Turnier>,
    val rechner: List<String>,    // verbundene Turnierrechner
    val fest: String?,            // fest gebunden an
    val name: String,
)

/** Netz, Speicher und Bildschirm; in den Tests ein Merkzettel. */
interface Umgebung {
    fun verbinde(r: Rechner)
    fun trenne(r: Rechner)
    fun sende(r: Rechner, n: Nachricht)
    /** Angaben zum Gerät für `stand`: system, app, ip, wlan, signal, akku, laedt. */
    fun geraet(): Nachricht
    fun merkeBindung(b: Besitzer?, geloest: Set<String>)
    fun merkeName(name: String)
    fun merkeWertung(r: Rechner?)
    fun oeffneWertung(r: Rechner, schein: String?)
    fun zeigeStart()
    fun holeAuftrag()
    fun pinErgebnis(e: PinErgebnis)
}

class Zentrale(
    private val u: Umgebung, private val geheimnis: String, name: String, besitzer: Besitzer?, geloest: Set<String>,
    laufend: Rechner?, jetzt: Long, private val protokoll: Geraeteprotokoll = Geraeteprotokoll(1),
) {
    private class Verbindung(var adressen: List<Rechner>) {
        var nr = 0
        var offen = false
        var verbindet = false
        var gefunden = true         // antwortet noch auf die Suche
        var kontakt = 0L
        var naechster = 0L
        var name = ""
        var turniere = emptyList<Turnier>()
        var wr: String? = null
        var bereit = false
        var freigaben: Any? = null
        var gesendet: Nachricht? = null
        var protokollBis = 0L       // letzte bestätigte Zeile
        var protokollUm = 0L        // unbeantwortet seit, 0 = nichts unterwegs
        var protokollVersuche = 0
        val rechner get() = adressen[nr % adressen.size]
    }

    val digi = digiId(geheimnis)
    var name = name; private set
    /** Rechner der laufenden Wertung; null = Startseite. */
    var wertung: Rechner? = laufend; private set
    val bindung = Bindung(besitzer, geloest, jetzt)
    private val v = LinkedHashMap<String, Verbindung>()
    private var frage: PinFrage? = null
    private var ohnePin = false      // die laufende Frage kommt vom fest zugeordneten Digi selbst
    private var naechsteOhnePin = 0L
    private var nummer = 0

    init {
        listOfNotNull(laufend, besitzer?.rechner).forEach { v[it.schluessel] = Verbindung(listOf(it)).apply { gefunden = false } }
    }

    val verbunden: Boolean get() = v.values.any { it.offen }
    /** Android: Bei diesen Rechnern darf die App ein Update laden. Leer, sobald eine Wertung läuft oder bevorsteht. */
    fun fuerUpdate(): List<Rechner> = v.values.filter { it.offen }.let { o -> if (wertung != null || o.any { it.turniere.isNotEmpty() || it.bereit }) emptyList() else o.map { it.rechner } }
    /** Unter welcher Adresse der Rechner zuletzt antwortete; sie kann sich während der Wertung ändern. */
    fun aktuell(r: Rechner): Rechner = v[r.schluessel]?.rechner ?: r

    // --- Suche ----------------------------------------------------------------------
    fun gefunden(r: Rechner, jetzt: Long) {
        val x = v.getOrPut(r.schluessel) { Verbindung(listOf(r)) }
        x.gefunden = true
        if (r !in x.adressen) x.adressen = x.adressen + r
        verbindeFaellige(jetzt)
    }

    /** Meldet sich auf die Suche nicht mehr. Eine stehende Verbindung bleibt, sie weiß es besser. */
    fun verschwunden(r: Rechner) { v[r.schluessel]?.gefunden = false; raeumeAuf() }

    private fun raeumeAuf() {
        val bleibt = setOfNotNull(wertung?.schluessel, bindung.besitzer?.rechner?.schluessel)
        v.entries.removeAll { !it.value.gefunden && !it.value.offen && !it.value.verbindet && it.key !in bleibt }
    }

    // --- Verbindungen ------------------------------------------------------------------
    private fun verbindeFaellige(jetzt: Long) {
        for ((s, x) in v) {
            if (x.offen || x.verbindet || jetzt < x.naechster || wertung.let { it != null && it.schluessel != s }) continue
            x.verbindet = true
            x.kontakt = jetzt
            u.verbinde(x.rechner)
        }
    }

    fun offen(r: Rechner, jetzt: Long) {
        val x = v[r.schluessel] ?: return
        if (!x.verbindet || x.rechner != r) return
        x.verbindet = false
        x.offen = true
        x.kontakt = jetzt
        x.protokollUm = 0
        x.protokollVersuche = 0
        protokoll.vermerke("Verbunden mit ${r.adresse}")
        val stand = stand(jetzt)
        x.gesendet = stand
        u.sende(r, stand + mapOf("art" to "hallo", "version" to 1, "geraet" to kennungFuer(geheimnis, r.k)))
    }

    fun getrennt(r: Rechner, jetzt: Long) {
        val x = v[r.schluessel] ?: return
        if (x.rechner != r || (!x.offen && !x.verbindet)) return
        if (x.offen) protokoll.vermerke("Verbindung zu ${r.adresse} (${x.name}) verloren${if (wertung == null) "" else ", während der Wertung"}")
        else if (x.protokollVersuche >= 0) { x.protokollVersuche = -1; protokoll.vermerke("${r.adresse} nicht erreichbar") } // einmal, nicht im Takt der Versuche
        if (!x.offen) x.nr++ // nächste Adresse desselben Rechners versuchen
        beende(r.schluessel, x)
        x.naechster = jetzt + NOCHMAL_MS
        raeumeAuf()
        pruefeFrage(jetzt)
        if (wertung == null) u.zeigeStart()
    }

    private fun beende(s: String, x: Verbindung) {
        x.offen = false
        x.verbindet = false
        x.turniere = emptyList()
        x.bereit = false
        x.gesendet = null
        frage?.weg(s)
    }

    private fun stand(jetzt: Long): Nachricht = u.geraet() + mapOf(
        "art" to "stand", "digi" to digi, "name" to name, "zustand" to if (wertung == null) "start" else "wertung",
        "fest" to bindung.besitzer?.takeIf { bindung.gilt(jetzt) }?.let { mapOf("kennung" to it.rechner.k, "rechner" to it.name) },
    )

    /** Meldet jede Änderung allen verbundenen Rechnern, auch bei fester Bindung: Jeder sieht alle Digis. */
    private fun meldeStand(jetzt: Long) {
        val stand = stand(jetzt)
        for (x in v.values) if (x.offen && x.gesendet != stand) { x.gesendet = stand; u.sende(x.rechner, stand) }
    }

    fun takt(jetzt: Long) {
        for ((_, x) in v.entries.toList()) {
            if ((x.offen || x.verbindet) && jetzt - x.kontakt > GETRENNT_MS) {
                val r = x.rechner
                if (x.offen) protokoll.vermerke("${r.adresse}: ${(jetzt - x.kontakt) / 1000} s keine Antwort")
                u.trenne(r)
                getrennt(r, jetzt)
            } else if (x.offen) {
                u.sende(x.rechner, mapOf("art" to "puls"))
                sendeProtokoll(x, jetzt)
            }
        }
        verbindeFaellige(jetzt)
        meldeStand(jetzt)
        pruefeFrage(jetzt)
        beginneOhnePin(jetzt)
        if (wertung == null) u.zeigeStart()
    }

    private fun sendeProtokoll(x: Verbindung, jetzt: Long) {
        if (x.protokollVersuche >= Geraeteprotokoll.VERSUCHE) return
        if (x.protokollUm != 0L && jetzt - x.protokollUm < Geraeteprotokoll.NOCHMAL_MS) return
        val (ab, zeilen) = protokoll.nach(x.protokollBis) ?: return
        x.protokollUm = jetzt
        x.protokollVersuche++
        u.sende(x.rechner, mapOf("art" to "protokoll", "ab" to ab, "zeilen" to zeilen))
    }

    // --- Nachrichten ---------------------------------------------------------------------
    fun nachricht(r: Rechner, n: Nachricht, jetzt: Long) {
        val x = v[r.schluessel] ?: return
        if (!x.offen || x.rechner != r) return
        x.kontakt = jetzt
        when (n["art"]) {
            "hallo" -> x.name = (n["rechner"] as? String).orEmpty().ifEmpty { r.adresse }
            "stand" -> uebernimm(x, n, jetzt)
            "puls" -> {
                val vorher = bindung.besitzer
                val offene = bindung.geloest.size
                if (bindung.puls(r, x.name, n["fest"] == true, jetzt)) u.sende(r, mapOf("art" to "loesen"))
                if (bindung.besitzer != vorher || bindung.geloest.size != offene) {
                    u.merkeBindung(bindung.besitzer, bindung.geloest)
                    meldeStand(jetzt)
                }
            }
            "protokoll" -> {
                x.protokollBis = maxOf(x.protokollBis, minOf((n["bis"] as? Number)?.toLong() ?: 0, protokoll.letzte))
                x.protokollUm = 0
                x.protokollVersuche = 0
                protokoll.quittiert(x.protokollBis)
            }
            "pin" -> {
                val f = frage ?: return
                if (zahl(n["nr"]) != f.nr) return
                val schein = n["schein"] as? String
                val t = if (n["gefunden"] == true && !schein.isNullOrEmpty())
                    Treffer(r, x.name, schein, wrText(n["wr"]).orEmpty(), liste(n["turniere"]).mapNotNull { turnierName(it) }) else null
                f.antwort(r.schluessel, t, zahl(n["sekunden"]) ?: 0)
                pruefeFrage(jetzt)
            }
        }
        if (wertung == null) u.zeigeStart()
    }

    private fun uebernimm(x: Verbindung, n: Nachricht, jetzt: Long) {
        x.turniere = liste(n["turniere"]).mapNotNull { t ->
            turnierName(t)?.let { Turnier(it, ((t as? Map<*, *>)?.get("flaeche") as? String).orEmpty(), x.name) }
        }
        x.wr = wrText(n["wr"])
        x.bereit = n["bereit"] == true
        val neuerName = n["name"] as? String
        if (!neuerName.isNullOrEmpty() && neuerName != name) {
            name = neuerName
            u.merkeName(name)
            meldeStand(jetzt)
        }
        val alt = x.freigaben
        x.freigaben = n["freigaben"]
        if (wertung?.schluessel == x.rechner.schluessel && alt != x.freigaben) u.holeAuftrag()
        beginneOhnePin(jetzt)
    }

    // --- Startseite ------------------------------------------------------------------------
    /** Rechner, deren Turniere dieses Digi zeigt: der Besitzer oder, ohne Bindung, alle. */
    private fun zustaendige(jetzt: Long): List<Map.Entry<String, Verbindung>> {
        val nur = bindung.besitzer?.takeIf { bindung.gilt(jetzt) }?.rechner?.schluessel
        return v.entries.filter { it.value.offen && (nur == null || it.key == nur) }
    }

    fun startbild(jetzt: Long): Startbild {
        val b = bindung.besitzer?.takeIf { bindung.gilt(jetzt) }
        return Startbild(
            b?.let { v[it.rechner.schluessel]?.wr }, zustaendige(jetzt).flatMap { it.value.turniere },
            v.values.filter { it.offen && it.name.isNotEmpty() }.map { it.name }, b?.name, name,
        )
    }

    fun pin(pin: String, jetzt: Long) {
        if (wertung != null || (frage != null && !ohnePin)) return
        stelle(zustaendige(jetzt).filter { it.value.turniere.isNotEmpty() }.map { it.value }, mapOf("art" to "pin", "pin" to pin), false, jetzt)
    }

    private fun beginneOhnePin(jetzt: Long) {
        if (wertung != null || frage != null || jetzt < naechsteOhnePin) return
        val b = bindung.besitzer?.takeIf { bindung.gilt(jetzt) } ?: return
        val x = v[b.rechner.schluessel] ?: return
        if (!x.offen || x.wr == null || !x.bereit) return
        naechsteOhnePin = jetzt + GETRENNT_MS
        stelle(listOf(x), mapOf("art" to "werten"), true, jetzt)
    }

    private fun stelle(an: List<Verbindung>, n: Nachricht, selbst: Boolean, jetzt: Long) {
        ohnePin = selbst
        frage = PinFrage(++nummer, an.map { it.rechner.schluessel }.toSet(), jetzt)
        an.forEach { u.sende(it.rechner, n + mapOf("nr" to nummer)) }
        pruefeFrage(jetzt)
    }

    private fun pruefeFrage(jetzt: Long) {
        val e = frage?.ergebnis(jetzt) ?: return
        frage = null
        if (e !is PinErgebnis.Einer) protokoll.vermerke("Anmeldung gescheitert: " + e.javaClass.simpleName)
        if (e is PinErgebnis.Einer) beginne(e.t, jetzt)
        else if (!ohnePin) u.pinErgebnis(e)
    }

    /** Ab hier spricht die App nur noch mit diesem Rechner, bis die Runde fertig ist. */
    fun beginne(t: Treffer, jetzt: Long) {
        if (wertung != null) return
        val x = v[t.rechner.schluessel] ?: return
        frage = null
        wertung = t.rechner
        protokoll.vermerke("Wertung begonnen bei ${t.rechner.adresse} (${t.name})")
        u.merkeWertung(t.rechner)
        for ((s, y) in v) {
            if (y === x || (!y.offen && !y.verbindet)) continue
            if (y.offen) u.sende(y.rechner, mapOf("art" to "tschuess", "bei" to t.name))
            u.trenne(y.rechner)
            beende(s, y)
        }
        meldeStand(jetzt)
        u.oeffneWertung(t.rechner, t.schein)
    }

    /** Die Wertung ist fertig (oder die Turnierleitung verlässt sie): wieder mit allen sprechen. */
    fun zurueck(jetzt: Long) {
        if (wertung == null) return
        wertung = null
        protokoll.vermerke("Wertung beendet")
        u.merkeWertung(null)
        v.values.forEach { it.naechster = 0 }
        naechsteOhnePin = jetzt + NOCHMAL_MS // der Rechner braucht einen Moment, bis er die Runde als fertig kennt
        meldeStand(jetzt)
        verbindeFaellige(jetzt)
        u.zeigeStart()
    }

    fun loeseBindung(jetzt: Long) {
        val r = bindung.loese() ?: return
        u.merkeBindung(null, bindung.geloest)
        if (v[r.schluessel]?.offen == true) u.sende(r, mapOf("art" to "loesen"))
        meldeStand(jetzt)
        if (wertung == null) u.zeigeStart()
    }

    private fun zahl(x: Any?): Int? = (x as? Number)?.toInt()
    private fun liste(x: Any?): List<Any?> = (x as? List<*>).orEmpty()
    private fun turnierName(x: Any?): String? = ((x as? Map<*, *>)?.get("name") ?: x) as? String
    private fun wrText(x: Any?): String? = (x as? Map<*, *>)?.let { m ->
        listOfNotNull(m["kennung"] as? String, m["name"] as? String).filter { it.isNotEmpty() }.joinToString(" – ").ifEmpty { null }
    }
}
