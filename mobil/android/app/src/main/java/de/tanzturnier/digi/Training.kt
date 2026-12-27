// Trainingsmodus: Übungsrunden aus mobil/gemeinsam/training.json und ein nachgestellter Turnierrechner dafür. Gewertet wird
// mit der echten Wertung und Maske, nichts geht ins Netz oder in den Speicher. Gegenstück: mobil/ios/Digi/Training.swift.
package de.tanzturnier.digi

/** Eine Übung je Wertungsmodus. */
class Uebung(n: Nachricht) {
    val name = wort(n["name"])
    val nameEn = wort(n["nameEn"])
    val hinweis = wort(n["hinweis"])
    val hinweisEn = wort(n["hinweisEn"])
    /** Wie im Auftrag des Turnierrechners; was immer gleich ist, kommt hier dazu. Absolute Wertung: ein Eintrag je Tanz. */
    val runden: List<Nachricht> = liste(n["runden"]).mapNotNull { karte(it) }.let { alle ->
        alle.mapIndexed { i, r ->
            r + mapOf(
                "freigabe" to "t$i", "turnierId" to 1, "runde" to 0, "passt" to true, "turnier" to "Training: $name", "turnierEn" to "Training: $nameEn",
                "unterschrift" to (i == alle.size - 1),
            ) + if (r["art"] == "ajs") mapOf("tanz" to i, "taenzeGesamt" to alle.size) else emptyMap()
        }
    }

    companion object {
        fun lies(n: Nachricht?): List<Uebung> = liste(n?.get("uebungen")).mapNotNull { karte(it) }.map { Uebung(it) }
    }
}

/** Beantwortet die Anfragen der [Wertung] wie ein Turnierrechner, der alles annimmt. */
class Uebungsrechner(private val uebung: Uebung) {
    private val boegen = HashMap<String, Nachricht>()
    private val beginn = HashMap<String, Long>()   // Countdown der Musik, ab dem ersten Zeigen des Tanzes

    fun antworte(pfad: String, koerper: Nachricht?, jetzt: Long): Antwort {
        val teile = pfad.substringBefore('?').split("/")
        return when (val was = teile.last()) {
            "anmelden" -> Antwort(200, mapOf("sitzung" to "training", "wertungsrichter" to mapOf("id" to 1, "kennung" to "A", "name" to "Erika Muster")))
            "auftrag" -> Antwort(200, auftrag(jetzt))
            "entwurf", "absenden" -> {
                boegen[teile[1]] = koerper.orEmpty() + ("abgesendet" to (was == "absenden"))
                Antwort(200, mapOf("revision" to koerper?.get("revision")))
            }
            "paar" -> Antwort(422, mapOf("fehler" to "training_paar"))
            else -> Antwort(200)
        }
    }

    private fun auftrag(jetzt: Long): Nachricht {
        val offen = uebung.runden.find { boegen[wort(it["freigabe"])]?.get("abgesendet") != true }
        val vorgabe = wort((offen ?: uebung.runden.last())["freigabe"])
        return mapOf(
            "version" to SCHNITTSTELLE, "veranstaltung" to "Training", "veranstaltungskennung" to "training", "vorgabe" to vorgabe,
            "runden" to uebung.runden.map { r ->
                val f = wort(r["freigabe"])
                val dauer = zahl(r["countdown"])?.takeIf { f == vorgabe && offen != null }
                r + mapOf("rundeFertig" to (offen == null), "bogen" to boegen[f]) +
                    if (dauer == null) emptyMap() else mapOf("uhr" to mapOf("restMs" to dauer * 1000 - (jetzt - beginn.getOrPut(f) { jetzt })))
            },
        )
    }
}

/** Speicher einer Übung: endet mit ihr. */
class Uebungsablage : Ablage {
    private val alle = HashMap<String, Nachricht>()
    override fun lies(name: String) = alle[name]
    override fun schreib(name: String, inhalt: Nachricht): Boolean { alle[name] = inhalt; return true }
    override fun weg(name: String) { alle.remove(name) }
    override fun namen(praefix: String) = alle.keys.filter { it.startsWith(praefix) }.sorted()
}
