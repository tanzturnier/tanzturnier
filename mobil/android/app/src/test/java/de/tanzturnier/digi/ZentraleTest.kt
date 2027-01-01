package de.tanzturnier.digi

import org.junit.Assert.*
import org.junit.Test

/** Gegenstück: mobil/ios/Tests/ZentraleTests.swift, gleiche Fälle. */
class ZentraleTest {
    private class Zettel : Umgebung {
        val log = mutableListOf<String>()
        val post = mutableListOf<Pair<String, Nachricht>>()
        var besitzer: Besitzer? = null
        var geloest = emptySet<String>()
        var wertung: Rechner? = null
        var pin: PinErgebnis? = null
        override fun verbinde(r: Rechner) { log += "verbinde ${r.adresse}" }
        override fun trenne(r: Rechner) { log += "trenne ${r.adresse}" }
        override fun sende(r: Rechner, n: Nachricht) { post += r.adresse to n }
        override fun geraet(): Nachricht = mapOf("akku" to 80)
        override fun merkeBindung(b: Besitzer?, geloest: Set<String>) { besitzer = b; this.geloest = geloest.toSet() }
        override fun merkeName(name: String) { log += "name $name" }
        override fun merkeWertung(r: Rechner?) { wertung = r }
        override fun oeffneWertung(r: Rechner, schein: String?) { log += "seite ${r.adresse} $schein" }
        override fun zeigeStart() {}
        override fun holeAuftrag() { log += "auftrag" }
        override fun pinErgebnis(e: PinErgebnis) { pin = e }
        fun an(r: Rechner, art: String) = post.filter { it.first == r.adresse && it.second["art"] == art }.map { it.second }
        fun nr(r: Rechner, art: String = "pin") = an(r, art).last()["nr"]
    }

    private val a = Rechner("a".repeat(64), 8190, "10.0.0.1")
    private val b = Rechner("b".repeat(64), 8190, "10.0.0.2")
    private val u = Zettel()
    private fun zentrale(besitzer: Besitzer? = null, geloest: Set<String> = emptySet(), laufend: Rechner? = null) =
        Zentrale(u, "geheimnis-eins-123", "", besitzer, geloest, laufend, 0)

    private fun Zentrale.da(r: Rechner, name: String, t: Long = 0, turnier: String? = "T $name") {
        gefunden(r, t)
        offen(r, t)
        nachricht(r, mapOf("art" to "hallo", "rechner" to name), t)
        nachricht(r, stand(turnier), t)
    }
    private fun stand(turnier: String?, wr: String? = null, bereit: Boolean = false, freigaben: String = "") = mapOf(
        "art" to "stand", "turniere" to listOfNotNull(turnier).map { mapOf("name" to it, "flaeche" to "") },
        "wr" to wr?.let { mapOf("kennung" to it, "name" to "Muster") }, "bereit" to bereit, "freigaben" to freigaben, "name" to "",
    )
    private fun treffer(nr: Any?, schein: String) =
        mapOf("art" to "pin", "nr" to nr, "gefunden" to true, "schein" to schein, "turniere" to listOf("T"))
    private fun puls(fest: Boolean) = mapOf("art" to "puls", "fest" to fest)

    @Test fun zeigtNurFreigegebenesAllerRechner() {
        val z = zentrale()
        z.da(a, "Saal 1")
        z.da(b, "Saal 2", turnier = null)
        assertEquals(listOf(Turnier("T Saal 1", "", "Saal 1")), z.startbild(0).turniere)
        assertEquals(listOf("Saal 1", "Saal 2"), z.startbild(0).rechner)
        z.nachricht(b, stand("X"), 0)
        assertEquals(2, z.startbild(0).turniere.size)
        assertEquals("start", u.an(a, "hallo").single()["zustand"])
        assertEquals("je Rechner eine andere Kennung", "2b313fcbd2e56902333288556371e8a00064ff952019446e84439f35d7d25b09", u.an(a, "hallo").single()["geraet"])
        assertEquals("9d55be0b4f3f242a66de9528a376768cf78f89377cb7586e1501ee35507c74bf", u.an(b, "hallo").single()["geraet"])
        assertFalse("das Geheimnis bleibt im Gerät", u.post.any { "geheimnis-eins-123" in it.second.toString() })
        assertFalse("nur im Hallo", u.an(a, "stand").any { "geraet" in it })
    }

    @Test fun getrenntErstNachFuenfSekunden() {
        val z = zentrale()
        z.da(a, "Saal 1")
        z.takt(5_000)
        assertTrue(z.verbunden)
        assertEquals(1, u.an(a, "puls").size)
        z.takt(5_001)
        assertFalse(z.verbunden)
        assertTrue(z.startbild(5_001).turniere.isEmpty())
        u.log.clear()
        z.takt(7_000)
        assertTrue(u.log.isEmpty())
        z.takt(7_001)
        assertEquals(listOf("verbinde 10.0.0.1"), u.log)
    }

    @Test fun zweiteAdresseDesselbenRechners() {
        val z = zentrale()
        val kabel = a.copy(adresse = "10.9.9.9")
        z.gefunden(a, 0)
        z.gefunden(kabel, 0)
        assertEquals("nur eine Verbindung je Rechner", listOf("verbinde 10.0.0.1"), u.log)
        z.getrennt(a, 100)
        z.takt(2_100)
        assertEquals("verbinde 10.9.9.9", u.log.last())
    }

    @Test fun verschwundenBleibtBisZurTrennung() {
        val z = zentrale()
        z.da(a, "Saal 1")
        z.verschwunden(a)
        assertTrue(z.verbunden)
        z.getrennt(a, 10)
        u.log.clear()
        z.takt(60_000)
        assertTrue("vergessen", u.log.isEmpty())
    }

    /** Nur Android: geladen wird, solange nichts freigegeben ist, nie neben einer Wertung. */
    @Test fun updateNurOhneFreigabe() {
        val z = zentrale()
        assertTrue(z.fuerUpdate().isEmpty())
        z.gefunden(a, 0)
        z.offen(a, 0)
        assertEquals(listOf(a), z.fuerUpdate())
        z.nachricht(a, mapOf("art" to "stand", "turniere" to listOf("Hgr S Standard")), 0)
        assertTrue(z.fuerUpdate().isEmpty())
        z.nachricht(a, mapOf("art" to "stand", "turniere" to emptyList<Any>()), 0)
        assertEquals(listOf(a), z.fuerUpdate())
        z.beginne(Treffer(a, "Saal 1", "S", "", emptyList()), 0)
        assertTrue(z.fuerUpdate().isEmpty())
    }

    @Test fun pinFindetDenZustaendigen() {
        val z = zentrale()
        z.da(a, "Saal 1"); z.da(b, "Saal 2")
        z.pin("4711", 0)
        assertEquals("4711", u.an(b, "pin").single()["pin"])
        z.nachricht(a, mapOf("art" to "pin", "nr" to u.nr(a), "gefunden" to false), 0)
        assertNull(z.wertung)
        z.nachricht(b, treffer(u.nr(b), "S2"), 0)
        assertEquals(b, z.wertung)
        assertEquals(b, u.wertung)
        assertTrue("seite 10.0.0.2 S2" in u.log)
        assertEquals("Saal 2", u.an(a, "tschuess").single()["bei"])
        assertTrue("trenne 10.0.0.1" in u.log)
        assertEquals("wertung", u.an(b, "stand").last()["zustand"])
        // Während der Wertung nur dieser eine Rechner.
        u.log.clear()
        z.gefunden(a, 9_000)
        assertTrue(u.log.isEmpty())
        z.zurueck(9_000)
        assertEquals("verbinde 10.0.0.1", u.log.single())
        assertEquals("start", u.an(b, "stand").last()["zustand"])
        assertNull(u.wertung)
    }

    @Test fun pinMehrfachFalschGesperrtStumm() {
        val z = zentrale()
        z.pin("1", 0)
        assertEquals(PinErgebnis.Niemand, u.pin)
        z.da(a, "Saal 1"); z.da(b, "Saal 2")
        z.pin("1", 0)
        z.nachricht(a, treffer(u.nr(a), "S1"), 0)
        z.nachricht(b, treffer(u.nr(b), "S2"), 0)
        assertEquals(listOf("S1", "S2"), (u.pin as PinErgebnis.Mehrere).t.map { it.schein })
        assertNull("erst auswählen", z.wertung)

        z.pin("2", 0)
        z.nachricht(a, treffer(1, "alt"), 0) // Antwort auf eine frühere Frage zählt nicht
        z.nachricht(a, mapOf("art" to "pin", "nr" to u.nr(a), "gefunden" to false), 0)
        z.nachricht(b, mapOf("art" to "pin", "nr" to u.nr(b), "gefunden" to false), 0)
        assertEquals(PinErgebnis.Falsch, u.pin)

        z.pin("3", 0)
        z.nachricht(a, mapOf("art" to "pin", "nr" to u.nr(a), "gefunden" to false, "sekunden" to 12), 0)
        z.nachricht(b, mapOf("art" to "pin", "nr" to u.nr(b), "gefunden" to false), 0)
        assertEquals(PinErgebnis.Warten(12), u.pin)

        z.pin("4", 0)
        z.nachricht(a, treffer(u.nr(a), "S4"), 0)
        assertNull("wartet noch auf Saal 2", z.wertung)
        z.takt(3_000)
        assertEquals(a, z.wertung)
    }

    @Test fun ersterBehaeltDasDigi() {
        val z = zentrale()
        z.da(a, "Saal 1"); z.da(b, "Saal 2")
        z.nachricht(a, puls(true), 0)
        z.nachricht(b, puls(true), 0)
        assertEquals("Saal 1", z.startbild(0).fest)
        assertEquals(listOf("T Saal 1"), z.startbild(0).turniere.map { it.name })
        assertEquals("der zweite erfährt, wem es gehört", mapOf("kennung" to a.k, "rechner" to "Saal 1"), u.an(b, "stand").last()["fest"])
        z.pin("1", 0)
        assertTrue("fragt nur den Besitzer", u.an(b, "pin").isEmpty())
        z.nachricht(a, puls(false), 0)
        assertNull(z.startbild(0).fest)
        assertNull(u.besitzer)
    }

    @Test fun bindungNachEinerMinuteFreiUndWiederDa() {
        val x = Bindung(Besitzer(a, "Saal 1"), emptySet(), 0)
        assertTrue(x.gilt(60_000))
        assertFalse(x.gilt(60_001))
        assertFalse(x.puls(a, "Saal 1", true, 90_000))
        assertTrue("wieder da", x.gilt(90_000))
        x.puls(b, "Saal 2", true, 120_000)
        assertEquals(a, x.besitzer?.rechner)
        x.puls(b, "Saal 2", true, 150_001)
        assertEquals("frei, der nächste bekommt es", b, x.besitzer?.rechner)
        x.puls(a, "Saal 1", true, 150_002)
        assertEquals(b, x.besitzer?.rechner)
    }

    @Test fun bindungNachPortwechsel() {
        val neu = a.copy(p = 8192)
        val x = Bindung(Besitzer(a, "Saal 1"), emptySet(), 0)
        x.puls(neu, "Saal 1", true, 1_000)
        assertEquals("zweites Programm auf demselben Rechner", a, x.besitzer?.rechner)
        x.puls(neu, "Saal 1", true, 5_001)
        assertEquals(neu, x.besitzer?.rechner)
    }

    @Test fun amDigiGeloest() {
        val z = zentrale(besitzer = Besitzer(a, "Saal 1"))
        z.loeseBindung(0) // Rechner gerade nicht da
        assertEquals(setOf(a.schluessel), u.geloest)
        z.da(a, "Saal 1")
        z.nachricht(a, puls(true), 0)
        assertNull(z.startbild(0).fest)
        assertEquals(1, u.an(a, "loesen").size)
        z.nachricht(a, puls(false), 0)
        assertTrue(u.geloest.isEmpty())
        z.nachricht(a, puls(true), 0)
        assertEquals("neu gebunden", "Saal 1", z.startbild(0).fest)
    }

    @Test fun festerWertungsrichterOhnePin() {
        val z = zentrale()
        z.da(a, "Saal 1")
        z.nachricht(a, puls(true), 0)
        z.nachricht(a, stand("T", "A"), 0)
        assertEquals("A – Muster", z.startbild(0).wr)
        assertTrue(u.an(a, "werten").isEmpty())
        z.nachricht(a, stand("T", "A", bereit = true), 0)
        z.nachricht(a, mapOf("art" to "pin", "nr" to u.nr(a, "werten"), "gefunden" to false), 0)
        assertNull("kein Fehlertext für etwas, das niemand eingegeben hat", u.pin)
        z.takt(1_000)
        assertEquals("nicht im Sekundentakt", 1, u.an(a, "werten").size)
        z.nachricht(a, puls(true), 5_000)
        z.takt(5_000)
        z.nachricht(a, treffer(u.nr(a, "werten"), "W"), 5_000)
        assertTrue("seite 10.0.0.1 W" in u.log)
    }

    @Test fun laufendeWertungNachNeustart() {
        val z = zentrale(laufend = a)
        z.takt(0)
        z.gefunden(b, 0)
        assertEquals(listOf("verbinde 10.0.0.1"), u.log)
        z.offen(a, 0)
        assertEquals("nie „start“, solange die Seite offen ist", "wertung", u.an(a, "hallo").single()["zustand"])
        z.nachricht(a, stand("T", freigaben = "1+"), 0)
        z.nachricht(a, stand("T", freigaben = "1+ 2+"), 0)
        assertEquals(2, u.log.count { it == "auftrag" })
    }

    @Test fun nameVomRechner() {
        val z = zentrale()
        z.da(a, "Saal 1"); z.da(b, "Saal 2")
        z.nachricht(a, stand(null) + ("name" to "Tablet 3"), 0)
        assertEquals("Tablet 3", z.name)
        assertEquals("Tablet 3", u.an(b, "stand").last()["name"])
    }

    @Test fun protokollGehtAnJedenRechnerEinmal() {
        val p = Geraeteprotokoll(100, listOf("alt"))
        val z = Zentrale(u, "geheimnis-eins-123", "", null, emptySet(), null, 0, p)
        z.da(a, "Saal 1")
        z.takt(1_000)
        assertEquals(100L, u.an(a, "protokoll").single()["ab"])
        assertEquals(listOf("alt", "Verbunden mit 10.0.0.1"), u.an(a, "protokoll").single()["zeilen"])
        z.nachricht(a, puls(false), 2_000)
        z.takt(2_000)
        assertEquals("erst auf die Quittung warten", 1, u.an(a, "protokoll").size)
        z.nachricht(a, mapOf("art" to "protokoll", "bis" to 101), 2_000)
        z.takt(3_000)
        assertEquals("nichts Neues", 1, u.an(a, "protokoll").size)
        assertTrue(p.ungesendet().isEmpty())
        z.pin("4711", 3_000)
        z.nachricht(a, mapOf("art" to "pin", "nr" to u.nr(a), "gefunden" to false, "sekunden" to 0), 3_000)
        z.takt(4_000)
        assertEquals(listOf("Anmeldung gescheitert: Falsch"), u.an(a, "protokoll").last()["zeilen"])
    }

    @Test fun aeltererRechnerWirdNichtEndlosGefragt() {
        val z = zentrale()
        z.da(a, "Saal 1")
        for (t in 1..60) { z.nachricht(a, puls(false), t * 1_000L); z.takt(t * 1_000L) }
        assertEquals(Geraeteprotokoll.VERSUCHE, u.an(a, "protokoll").size)
    }

    @Test fun falscheQuittungSchadetNicht() {
        for (bis in listOf(Long.MAX_VALUE, Long.MIN_VALUE, 100L + Int.MAX_VALUE + 1)) {
            val p = Geraeteprotokoll(100, listOf("alt"))
            val z = Zentrale(u, "geheimnis-eins-123", "", null, emptySet(), null, 0, p)
            z.da(a, "Saal 1")
            z.nachricht(a, mapOf("art" to "protokoll", "bis" to bis), 1_000)
            p.vermerke("neu")
            z.takt(1_500)
            assertEquals("neu", p.ungesendet().last())
        }
    }

    @Test fun protokollBleibtKlein() {
        val p = Geraeteprotokoll(1)
        for (i in 0 until 1000) p.vermerke("Zeile $i " + "x".repeat(400))
        assertEquals(Geraeteprotokoll.ZEILEN, p.ungesendet().size)
        val (ab, zeilen) = p.nach(0)!!
        assertEquals(701L, ab)
        assertTrue(zeilen.isNotEmpty() && zeilen.sumOf { it.length } <= Geraeteprotokoll.ZEICHEN)
        assertEquals(null, p.nach(1000))
    }
}
