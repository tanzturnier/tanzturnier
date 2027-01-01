package de.tanzturnier.digi

import com.google.zxing.common.BitMatrix
import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.nio.ByteBuffer
import java.util.zip.InflaterInputStream
import javax.crypto.Cipher
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec

/**
 * Rückmeldung 2027-01-01: Eingaben eines Digis ohne Netz waren auf dem Ersatzgerät nicht zu bekommen.
 * Seither zeigt das alte Digi sie als QR-Film. Gegenstück: mobil/ios/Tests/FilmTests.swift.
 */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class FilmTest {
    @get:Rule val ordner = TemporaryFolder()
    private val datei = gemeinsam("digi-film.json")
    private val bilder = liste(datei["bilder"]).map { wort(it) }
    private val runden = karte(gemeinsam("digi-ablauf.json")["runden"])!!
    private fun roh(k: String) = Film.ausBase64(wort(datei[k]))!!
    private fun runde(k: String, bogen: Any? = null, mehr: Nachricht = emptyMap()) = Runde(karte(runden[k])!! + mapOf("bogen" to bogen) + mehr)

    // --- Format -------------------------------------------------------------------------------
    @Test fun verschluesseltUndZerlegtWieVereinbart() {
        val nonce = wort(datei["nonce"]).chunked(2).map { it.toInt(16).toByte() }.toByteArray()
        val film = Film.verschluessle(roh("gepackt"), wort(datei["sitzung"]), nonce)
        assertEquals(datei["film"], Film.base64(film))
        assertEquals(bilder, Film.bilder(film))
    }

    @Test fun packtMitKopfUndPruefsumme() {
        val text = Film.text(karte(datei["inhalt"])!!)
        val p = Film.packe(text)
        assertEquals("zlib-Kopf", 0x78, p[0].toInt())
        val adler = java.util.zip.Adler32().apply { update(text.toByteArray()) }.value
        assertEquals(adler, ByteBuffer.wrap(p, p.size - 4, 4).int.toLong() and 0xffffffffL)
        assertEquals(text, InflaterInputStream(p.inputStream()).readBytes().toString(Charsets.UTF_8))
        assertEquals(datei["inhalt"], jsonKarte(InflaterInputStream(roh("gepackt").inputStream()).readBytes().toString(Charsets.UTF_8)))
    }

    @Test fun inhaltHinUndZurueckOhneMerkpunkte() {
        val b = Bogen(mutableListOf(mutableListOf(1, 0, 1), mutableListOf(0, 1, 1))).apply {
            revision = 9; gesendet = 4; ausstehend = true; bestaetigt = true; verworfen = 2; fest = listOf(3, 3)
            unterschrift = listOf(listOf(10, 20, 15, 15, 12, 30), listOf(5, 5))
            merk = mapOf("0:11" to 2); kurz = "abc"; wdsf = 7
        }
        val n = karte(liste(Film.inhalt("v", 4, listOf("k" to b))["boegen"])[0])!!
        assertEquals(setOf("freigabe", "werte", "werte2", "revision", "gesendet", "ausstehend", "bestaetigt", "verworfen", "fest", "striche"), n.keys)
        assertEquals(listOf(listOf(10, 20, 5, -5, -3, 15), listOf(5, 5)), n["striche"])
        val z = Film.bogen(n)
        assertEquals((b.alsJson() - "merk") + mapOf("kurz" to "", "wdsf" to null), z.alsJson())
        b.lifts = listOf(listOf(12), emptyList()); b.gebiete = listOf("TQ"); b.punkte = listOf(listOf(1, 2, 3))
        val m = Film.bogen(karte(liste(Film.inhalt("v", 4, listOf("k" to b))["boegen"])[0])!!)
        assertEquals(listOf(b.lifts, b.gebiete, b.punkte), listOf(m.lifts, m.gebiete, m.punkte))
    }

    // --- Sammler ------------------------------------------------------------------------------
    @Test fun sammeltInJederReihenfolge() {
        val s = Filmsammler()
        for (x in listOf(bilder[2], "https://example.org", bilder[0], bilder[2], "TZF1:WBEc:0:4:AAAA", "TZF1:WBEc:5:4:AAAA", bilder[3])) assertNull(s.nimm(x))
        assertEquals("eins fehlt noch", listOf(3, 4), listOf(s.gelesen, s.gesamt))
        assertEquals(datei["film"], s.nimm(bilder[1]))
    }

    @Test fun andererFilmBeginntVonVorn() {
        val anderer = Film.bilder(Film.verschluessle(roh("gepackt"), "andere", ByteArray(Film.NONCE)))
        assertEquals(bilder.size, anderer.size)
        val s = Filmsammler()
        bilder.take(3).forEach { s.nimm(it) }
        assertNull("gemischt wird nicht", s.nimm(anderer[3]))
        assertEquals(1, s.gelesen)
        bilder.take(3).forEach { assertNull(s.nimm(it)) }
        assertEquals(datei["film"], s.nimm(bilder[3]))
        // gleiche Kennung, andere Anzahl: auch ein anderer Film
        assertNull(s.nimm("TZF1:WBEc:1:2:AAAA"))
        assertEquals(listOf(1, 2), listOf(s.gelesen, s.gesamt))
    }

    @Test fun verfaelschtesBildFaelltAuf() {
        val s = Filmsammler()
        s.nimm(bilder[0].dropLast(1) + if (bilder[0].last() == 'A') 'B' else 'A')
        assertNull(s.nimm(bilder[1])); assertNull(s.nimm(bilder[2])); assertNull(s.nimm(bilder[3]))
        assertEquals("von vorn", 0, s.gelesen)
        bilder.take(3).forEach { s.nimm(it) }
        assertEquals(datei["film"], s.nimm(bilder[3]))
    }

    // --- QR -------------------------------------------------------------------------------------
    /** Wie aus der Kamera: je Modul mehrere Pixel, mit Zeilenabstand und kürzerer letzter Zeile. */
    private fun foto(m: BitMatrix, modul: Int): com.google.zxing.LuminanceSource {
        val b = m.width * modul
        val abstand = b + 32
        val daten = ByteArray(abstand * b - 32) { i -> val x = i % abstand / modul; if (x < m.width && m[x, i / abstand / modul]) 20 else 230.toByte() }
        return helligkeit(ByteBuffer.wrap(daten), abstand, b, b)
    }
    @Test fun jedesBildLaesstSichWiederLesen() {
        for (x in bilder) {
            val m = Qr.code(x)
            assertTrue("höchstens Version 10", m.width <= 57 + 2 * Qr.RUHEZONE)
            assertTrue("Ruhezone", (0 until Qr.RUHEZONE).all { i -> (0 until m.width).none { m[it, i] || m[i, it] } } && m[Qr.RUHEZONE, Qr.RUHEZONE])
            assertEquals(x, Qr.lies(foto(m, 5)))
        }
        assertNull(Qr.lies(foto(BitMatrix(50), 5)))
    }

    // --- Regeln ----------------------------------------------------------------------------------
    @Test fun uebernahme() {
        val faelle = liste(datei["uebernahme"]).map { karte(it)!! }
        for (f in faelle) {
            val name = wort(f["name"])
            val r = runde("k", f["stand"])
            val lokal = f["lokal"]?.let { Bogen.lies(karte(it)!!) } ?: r.leererBogen().apply { gleicheAb(r) }
            lokal.merk = mapOf("0:12" to 1)
            val film = Film.bogen(karte(f["film"])!!)
            val stand = Regeln.filmstand(r, lokal, film)
            assertEquals(name, f["soll"], mapOf(Filmstand.PASST_NICHT to "passtNicht")[stand] ?: stand.name.lowercase())
            if (f["revision"] == null) continue
            Regeln.uebernimmFilm(r, lokal, film)
            assertEquals(name, listOf(f["revision"], f["gesendet"], zahl(karte(f["stand"])?.get("verworfen")) ?: 0), listOf(lokal.revision, lokal.gesendet, lokal.verworfen))
            assertEquals(name, listOf(film.werte, film.fest, film.ausstehend, mapOf("0:12" to 1)), listOf(lokal.werte, lokal.fest, lokal.ausstehend, lokal.merk))
            f["unterschrift"]?.let { assertEquals(name, it, lokal.unterschrift) }
            assertNull("der nächste Abgleich nimmt nichts zurück", lokal.gleicheAb(r))
            assertEquals(name, film.werte, lokal.werte)
        }
        assertEquals(10, faelle.size)
        assertEquals(Filmstand.PASST_NICHT, Regeln.filmstand(null, null, runde("k").leererBogen()))
    }

    /** AJS: fest ist je Starter bestätigt; bei AJS 24 bleibt bis zum Absenden alles änderbar. */
    @Test fun bestaetigterStarterBeiAbsoluterWertung() {
        fun stand(ajs: Nachricht): Filmstand {
            val r = runde("a1", mapOf("revision" to 3, "werte" to listOf(listOf(800, -1, -1)), "werte2" to emptyList<Any>(), "fest" to listOf(1, 0, 0), "abgesendet" to false, "verworfen" to 0, "eigen" to false),
                mapOf("ajs" to karte(karte(runden["a1"])!!["ajs"])!! + ajs))
            assertTrue(r.bekannt)
            return Regeln.filmstand(r, r.leererBogen().apply { gleicheAb(r) }, r.leererBogen().apply { werte[0] = mutableListOf(700, 750, -1); revision = 5; gesendet = 3 })
        }
        assertEquals(Filmstand.BESTAETIGT, stand(emptyMap()))
        assertEquals(Filmstand.NEU, stand(mapOf("verfahren" to "ajs-skating@1", "skating" to true)))
    }

    @Test fun klartextZumAbschreiben() {
        fun text(r: Runde, b: Bogen, komma: String = ",") = Regeln.klartext(r, b, komma).map { it.second }
        val k = runde("k")
        assertEquals(listOf("11, 13   L: 12", "–"), text(k, Bogen(mutableListOf(mutableListOf(1, 0, 1), mutableListOf(0, 0, 0))).apply { lifts = listOf(listOf(12), emptyList()) }))
        assertEquals(listOf("Tango", "Quickstep"), Regeln.klartext(k, k.leererBogen(), ",").map { it.first.name })
        assertEquals(listOf("1: 22   2: 21"), text(runde("p"), Bogen(mutableListOf(mutableListOf(2, 1, 0)))))
        val a = Bogen(mutableListOf(mutableListOf(875, 900, -1)))
        assertEquals(listOf("31: 8,75   32: 9,00   33: –"), text(runde("a1"), a))
        val zwei = runde("a1", null, mapOf("ajs" to karte(karte(runden["a1"])!!["ajs"])!! + mapOf("verfahren" to "ajs-skating@1", "skating" to true, "werte" to 2)))
        assertEquals(listOf("31: 8.5 / 7.0   32: 9.0 / –   33: – / –"), text(zwei, Bogen(mutableListOf(mutableListOf(850, 900, -1)), mutableListOf(mutableListOf(700, -1, -1))), "."))
    }

    // --- Ablauf mit nachgestelltem Turnierrechner ------------------------------------------------
    /** Kennt alle Sitzungen, öffnet Filme und führt einen Bogen zur Runde „k“, wie src/server/digidienst.cpp. */
    private inner class Turnierrechner {
        val sitzungen = mutableListOf<Pair<String, String>>() // Token, Gerät; gültig ist die letzte
        var bogen: Nachricht? = null
        var von = ""
        val eingang = mutableListOf<String>()
        var abgabe: Nachricht? = null
        var filmAntwort: Antwort? = null

        fun antworte(pfad: String, k: Nachricht?, s: String?): Antwort {
            if (pfad == "anmelden") {
                sitzungen += "s${sitzungen.size + 1}" to wort(k!!["geraet"])
                return Antwort(200, mapOf("sitzung" to sitzungen.last().first, "wertungsrichter" to WR))
            }
            if (s != sitzungen.last().first) return Antwort(401, mapOf("fehler" to "verdraengt"))
            eingang += pfad.substringBefore("?").substringAfterLast("/")
            val alt = zahl(bogen?.get("revision")) ?: 0
            return when (eingang.last()) {
                "auftrag" -> Antwort(200, mapOf("version" to 1, "veranstaltungskennung" to "v", "wertungsrichter" to WR, "vorgabe" to "k", "runden" to listOf(karte(runden["k"])!! + ("bogen" to bogen?.plus("eigen" to (von == s))))))
                "film" -> filmAntwort ?: oeffne(wort(k!!["film"]))
                "entwurf" -> if (zahl(k!!["revision"])!! <= alt) Antwort(200, mapOf("revision" to alt, "veraltet" to true)) else { nimm(k, s, false); Antwort(200, mapOf("revision" to k["revision"])) }
                "absenden" -> { abgabe = k; nimm(k!!, s, true); Antwort(200, mapOf("abgesendet" to true, "revision" to k["revision"], "kurz" to "x")) }
                else -> Antwort(404)
            }
        }
        private fun nimm(k: Nachricht, s: String, ab: Boolean) {
            von = s
            bogen = jsonKarte(org.json.JSONObject(mapOf("werte" to k["werte"], "fest" to k["fest"], "revision" to k["revision"], "abgesendet" to ab, "verworfen" to 0)).toString())
        }
        private fun oeffne(film: String): Antwort {
            fun h(x: String) = java.security.MessageDigest.getInstance("SHA-256").digest(x.toByteArray())
            val f = Film.ausBase64(film)!!
            val alte = sitzungen.find { h("tz-film-kennung|${it.first}").copyOf(8).contentEquals(f.copyOfRange(1, 9)) }?.first ?: return Antwort(404, mapOf("fehler" to "film_unbekannt"))
            val c = Cipher.getInstance("AES/GCM/NoPadding")
            c.init(Cipher.DECRYPT_MODE, SecretKeySpec(h("tz-film-schluessel|$alte"), "AES"), GCMParameterSpec(128, f.copyOfRange(9, 21)))
            c.updateAAD(f.copyOf(9))
            return Antwort(200, mapOf("inhalt" to jsonKarte(InflaterInputStream(c.doFinal(f.copyOfRange(21, f.size)).inputStream()).readBytes().toString(Charsets.UTF_8))))
        }
    }

    private inner class Digi(val t: Turnierrechner, val name: String, val ablage: Ablage = Dateiablage(ordner.newFolder())) : Wertungsumgebung {
        var netz = true
        var zeit = 10_000L
        val fragen = mutableListOf<Rueckfrage>()
        var haelt = false // Antworten auf Entwürfe bleiben unterwegs
        val w = Wertung(this, ablage, "r", name, "de")
        override fun jetzt() = zeit
        override fun anfrage(methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit) = when {
            !netz -> fertig(Antwort(0))
            haelt && pfad.endsWith("entwurf") -> {}
            else -> fertig(t.antworte(pfad, koerper, sitzung))
        }
        override fun zeichne() {}
        override fun frage(f: Rueckfrage) { fragen += f }
        override fun zurStartseite(text: Satz?) {}
        fun an() = apply { w.starte("schein") }
        fun spaeter() { zeit += 3_000; w.takt() }
        fun kreuze(vararg nr: Int) = nr.forEach { w.kreuz(it) }
        fun bestaetige() { zeit += 1_000; w.bestaetige() }
        val bogen get() = w.bogen(w.aktiveRunde!!)
        val meldung get() = fragen.last().zeilen.map { it.schluessel }
        fun waehle(k: String) = fragen.last().knoepfe.first { it.text.schluessel == k }.tu()
        /** Wie mit der Kamera: Bilder lesen, dann holen. */
        fun scanne(bilder: List<String>) { val s = Filmsammler(); w.holeFilm(bilder.shuffled().mapNotNull { s.nimm(it) }.single()) }
    }
    private val a = listOf(listOf(1, 0, 1), listOf(0, 0, 0))
    private val b = listOf(listOf(1, 1, 0), listOf(0, 0, 0))

    @Test fun entwurfKommtAufDasErsatzgeraetUndHinaus() {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.kreuze(11)
        assertFalse("alles gesendet", alt.w.kannFilmZeigen)
        assertEquals(emptyList<String>(), alt.w.film())
        alt.netz = false
        alt.kreuze(13)
        val film = alt.w.film()
        assertTrue(film.isNotEmpty())
        alt.spaeter()
        assertEquals("wechselt beim Zeigen nicht", film, alt.w.film())
        val neu = Digi(t, "neu").an()
        neu.scanne(film)
        assertEquals(listOf("filmFertig"), neu.meldung)
        assertEquals(a, neu.bogen.werte)
        assertEquals(a, t.bogen!!["werte"])
        assertFalse("quittiert", neu.bogen.offen)
        assertEquals("gespeichert", a, Bogen.lies(neu.ablage.lies("r/4/bogen/v/k")!!).werte)
        neu.scanne(film)
        assertEquals("noch einmal gescannt", listOf("filmGleich"), neu.meldung)
        assertFalse("bewusst abgemeldet", alt.apply { w.abmelden() }.w.kannFilmZeigen)
    }

    @Test fun abgabeGehtMitUnterschriftOhneErneutesTippenHinaus() {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13); alt.bestaetige()
        alt.kreuze(12, 13); alt.bestaetige()
        val strich = listOf(listOf(100, 100, 300, 120, 500, 90))
        alt.w.unterschreibe(strich)
        alt.w.frageAbsenden()
        assertTrue(alt.bogen.ausstehend)
        val neu = Digi(t, "neu").an()
        neu.scanne(alt.w.film())
        assertEquals(listOf("filmFertig"), neu.meldung)
        assertEquals(strich, t.abgabe!!["unterschrift"])
        assertEquals(listOf(listOf(1, 0, 1), listOf(0, 1, 1)), t.bogen!!["werte"])
        assertEquals(Ansicht.ABGESENDET, neu.w.ansicht)
        assertTrue(neu.bogen.abgesendet)
        neu.scanne(alt.w.film())
        assertEquals(listOf("filmAbgesendet"), neu.meldung)
    }

    @Test fun filmGehtNachVerdraengungUndNeustart() {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13)
        val neu = Digi(t, "neu").an()
        alt.netz = true
        alt.spaeter()
        assertEquals(Ansicht.VERDRAENGT, alt.w.ansicht)
        assertTrue(alt.w.kannFilmZeigen)
        val nachStart = Digi(t, "alt", alt.ablage).apply { netz = false; w.starte(null) }
        assertEquals(Ansicht.VERDRAENGT, nachStart.w.ansicht)
        neu.scanne(nachStart.w.film())
        assertEquals(a, t.bogen!!["werte"])
    }

    /** Eine Datei der vorigen Fassung nennt nur die Sitzung. */
    @Test fun alteDateiOhneFilmsitzung() {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13)
        alt.ablage.schreib("r/sitzung", alt.ablage.lies("r/sitzung")!! - "filmsitzung")
        val nachStart = Digi(t, "alt", alt.ablage).apply { netz = false; w.starte(null) }
        Digi(t, "neu").an().scanne(nachStart.w.film())
        assertEquals(a, t.bogen!!["werte"])
    }

    private fun beideGewertet(vorher: (Digi) -> Unit = {}): Pair<Turnierrechner, Digi> {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13)
        val neu = Digi(t, "neu").an()
        vorher(neu)
        neu.kreuze(11, 12)
        neu.scanne(alt.w.film())
        assertEquals("filmFrageTitel", neu.fragen.single().titel.schluessel)
        assertEquals("bis zur Antwort bleibt alles", b, neu.bogen.werte)
        return t to neu
    }
    @Test fun ersetzen() {
        val (t, neu) = beideGewertet()
        neu.waehle("filmErsetzen")
        assertEquals(listOf("filmFertig"), neu.meldung)
        assertEquals(a, neu.bogen.werte)
        assertEquals(a, t.bogen!!["werte"])
    }
    @Test fun behalten() {
        val (t, neu) = beideGewertet()
        neu.waehle("filmBehalten")
        assertEquals("keine Erfolgsmeldung", 1, neu.fragen.size)
        assertEquals(b, neu.bogen.werte)
        assertEquals(b, t.bogen!!["werte"])
    }
    /** Was hier eingegeben wurde, geht während der Rückfrage noch hinaus. Behalten heißt trotzdem behalten. */
    @Test fun behaltenAuchWennInzwischenGesendet() {
        val (t, neu) = beideGewertet { it.haelt = true }
        neu.haelt = false
        t.bogen = null
        neu.bogen.gesendet = neu.bogen.revision // die Quittung kam nach dem letzten Auftrag
        neu.waehle("filmBehalten")
        assertEquals(b, neu.bogen.werte)
    }

    @Test fun fehlerWerdenGesagtUndNichtsUebernommen() {
        val t = Turnierrechner()
        val alt = Digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13)
        val film = alt.w.film()
        val neu = Digi(t, "neu").an()
        fun mit(x: Antwort?, netz: Boolean = true): List<String> { t.filmAntwort = x; neu.netz = netz; neu.scanne(film); neu.netz = true; return neu.meldung }
        assertEquals(listOf("filmKeinNetz"), mit(null, false))
        assertEquals(listOf("f_film_fremd"), mit(Antwort(403, mapOf("fehler" to "film_fremd"))))
        assertEquals("älterer Turnierrechner", listOf("fehlerAllgemein"), mit(Antwort(404)))
        assertEquals(listOf("fehlerAllgemein"), mit(Antwort(404, mapOf("fehler" to "version", "version" to 1))))
        assertNotEquals("weiter werten", Ansicht.VERSION, neu.w.ansicht)
        val inhalt = Film.inhalt("v", 4, alt.w.filmboegen.map { it.first.freigabe to it.second })
        assertEquals(listOf("filmPasstNicht"), mit(Antwort(200, mapOf("inhalt" to inhalt + ("v" to "andere")))))
        assertEquals(listOf("filmPasstNicht"), mit(Antwort(200, mapOf("inhalt" to inhalt + ("wr" to 5)))))
        assertNull("nichts angekommen", t.bogen)
        assertEquals(0, neu.bogen.revision)
    }

    /** Nach einem Neustart ohne Netz weiß das Gerät nicht, was der Turnierrechner hat: erst der Auftrag, dann der Film. */
    @Test fun ersterAuftragKommtVorDemFilm() {
        val t = Turnierrechner()
        val erst = Digi(t, "neu").an()
        val neu = Digi(t, "neu", erst.ablage).apply { netz = false; w.starte(null) }
        neu.netz = true
        t.eingang.clear()
        neu.scanne(bilder)
        assertEquals(listOf("filmKeinNetz"), neu.meldung)
        assertEquals("nur der Auftrag", listOf("auftrag"), t.eingang)
    }

    @Test fun uebungenKennenKeinenFilm() {
        val d = Digi(Turnierrechner(), "x")
        val w = Wertung(d, Dateiablage(ordner.newFolder()), "r", "x", "de", true).apply { starte("schein") }
        d.netz = false
        w.kreuz(11)
        assertFalse(w.kannFilmZeigen || w.kannFilmHolen)
    }

    private companion object { val WR = mapOf("id" to 4, "kennung" to "A", "name" to "Erika Muster", "sprache" to "de") }
}
