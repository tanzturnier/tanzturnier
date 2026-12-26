package de.tanzturnier.digi

import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.TextView
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.android.controller.ActivityController
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File
import java.time.Duration

/**
 * Die ganze App gegen zwei echte Turnierrechner (digi_testserver): Verschlüsselung, Suche von Hand, PIN, Schein, Maske, Quittung.
 * Läuft nur, wo der Testserver gebaut ist: DIGI_TESTSERVER=…/build/linux/src/server/digi_testserver. Bilder nach BILDER=<Ordner>.
 */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], qualifiers = "de-w411dp-h891dp-port-420dpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class ProbelaufTest {
    private class Server(private val port: Int, vararg mehr: String) {
        private val datei = System.getenv("DIGI_TESTSERVER").orEmpty()
        private val argumente = mehr
        private lateinit var p: Process
        val pins = HashMap<String, String>()
        init { starte() }
        fun starte() {
            p = ProcessBuilder(datei, "$port", *argumente).redirectErrorStream(true).start()
            val aus = p.inputStream.bufferedReader()
            while (true) {
                val z = aus.readLine() ?: throw AssertionError("Testserver $port startet nicht")
                Regex("(\\w+) PIN (\\d+)").find(z)?.let { pins[it.groupValues[1]] = it.groupValues[2] }
                if (z.startsWith("App-Port")) { appPort = Regex("\\d+").find(z)!!.value.toInt(); break }
            }
        }
        var appPort = 0; private set
        fun befehl(b: String): String {
            p.outputStream.write("$b\n".toByteArray())
            p.outputStream.flush()
            val aus = p.inputStream.bufferedReader()
            return generateSequence { aus.readLine() }.takeWhile { it != "ok" }.joinToString("\n")
        }
        fun weg() { p.destroyForcibly().waitFor() }
    }

    private val app = ApplicationProvider.getApplicationContext<android.app.Application>()
    private val e = Einstellungen(app)
    private val server = mutableListOf<Server>()
    private lateinit var c: ActivityController<MainActivity>
    private val a get() = c.get()

    @Before fun nurMitServer() = assumeTrue("DIGI_TESTSERVER fehlt", File(System.getenv("DIGI_TESTSERVER").orEmpty()).canExecute())
    @After fun ende() { if (this::c.isInitialized) c.destroy(); server.forEach { it.weg() } }

    private fun starte() { c = Robolectric.buildActivity(MainActivity::class.java).setup(); laeuft() }
    private fun laeuft(ms: Long = 20) = shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(ms))
    private fun warte(was: String, ok: () -> Boolean) {
        for (i in 1..600) { laeuft(25); if (ok()) return; Thread.sleep(25) }
        bild("fehler")
        throw AssertionError("$was; zu sehen: ${texte()}")
    }
    private fun alle(v: View): List<View> = listOf(v) + if (v is ViewGroup) (0 until v.childCount).flatMap { alle(v.getChildAt(it)) } else emptyList()
    private fun sicht() = alle(a.window.decorView)
    private fun texte() = sicht().filterIsInstance<TextView>().map { it.text.toString() }
    private fun zeigt(t: String) = texte().any { t in it }
    private fun tippe(t: String, nr: Int = 0) {
        val k = sicht().filterIsInstance<Button>().filter { it.text.toString() == t || it.contentDescription == t }
        assertTrue("$t ist nicht tippbar: ${texte()}", nr < k.size && k[nr].isEnabled)
        k[nr].performClick()
        laeuft()
    }
    private fun bild(name: String) {
        val ziel = System.getenv("BILDER") ?: return
        laeuft()
        val v = a.window.decorView
        val b = Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888)
        v.draw(Canvas(b))
        File(ziel).mkdirs()
        File(ziel, "$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }
    private fun finde(s: Server) {
        var r: Rechner? = null
        Netz(app, android.os.Handler(Looper.getMainLooper()), object : Netz.Ereignisse {
            override fun gefunden(r: Rechner) {}
            override fun verschwunden(r: Rechner) {}
            override fun offen(r: Rechner) {}
            override fun getrennt(r: Rechner) {}
            override fun nachricht(r: Rechner, n: Nachricht) {}
        }).frage(Adresse("127.0.0.1", s.appPort)) { r = it }
        for (i in 1..200) { laeuft(); if (r != null) break; Thread.sleep(25) }
        e.vonHand = r
        if (this::c.isInitialized) a.zentrale.gefunden(r!!, android.os.SystemClock.elapsedRealtime())
    }
    private fun melde(pin: String) {
        warte("PIN-Feld") { sicht().any { it is EditText && it.isShown } }
        sicht().filterIsInstance<EditText>().first().setText(pin)
        laeuft()
        if (a.wertung == null) sicht().filterIsInstance<Button>().firstOrNull { it.isShown && it.isEnabled }?.performClick()
        warte("Maske") { a.wertung?.gezeigteRunde != null || a.wertung?.ansicht == Ansicht.AUSWAHL }
    }
    /** Von der Startseite der Runde in den ersten Tanz. */
    private fun oeffne() { warte("Startseite der Runde") { a.wertung?.ansicht == Ansicht.START }; bild("start-${a.wertung!!.gezeigteRunde!!.art}"); a.wertung!!.waehleTanz(0); laeuft() }
    private fun unterschreibe() { a.wertung!!.unterschreibe(listOf(listOf(100, 200, 220, 60, 300, 220, 420, 80), listOf(450, 150, 800, 140))); laeuft() }
    private fun gesichert() = warte("gesichert") { zeigt("Alles übertragen") || a.wertung?.verbindungstext?.schluessel == "gesichert" }

    @Test fun kreuzeUndPlaetzeMitAusfall() {
        val s = Server(8310, "name=Saal 1").also { server += it }
        val zwei = Server(8320, "ajs", "name=Saal 2").also { server += it }
        s.befehl("sperre 1")
        finde(s)
        starte()
        finde(zwei) // zwei Rechner im Netz: Die PIN entscheidet
        melde(s.pins["A"]!!)
        oeffne()
        for (nr in listOf(101, 103, 104)) tippe("$nr")
        gesichert()
        bild("kreuze")
        assertTrue(s.befehl("bogen 0 A"), "| 1 0 1 1" in s.befehl("bogen 0 A"))

        // Rechner mitten in der Runde weg, App-Neustart ohne Rechner, weiter werten
        s.weg()
        for (nr in listOf(102, 105)) tippe("$nr")
        warte("Warnung") { a.wertung!!.warnung != null }
        bild("kreuze-ohne-verbindung")
        c.destroy()
        starte()
        assertEquals(Ansicht.KREUZE, a.wertung!!.ansicht)
        assertTrue(texte().containsAll(listOf("6", "5", "gesetzt", "zu wenig")))
        tippe("108")
        bild("neustart-ohne-rechner")
        laeuft(1000)
        tippe("Tanz bestätigen")
        assertEquals(1, a.wertung!!.tanz)
        s.starte() // der Testserver merkt sich nichts: andere Freigabe, gleiche Runde
        s.befehl("sperre 1")
        warte("Rechner wieder da") { a.wertung?.verbindung != Verbindung.AUS && a.wertung?.ansicht != null }
        bild("rechner-wieder-da")
    }

    @Test fun vorrundeBisQuittungUndKorrektur() {
        val s = Server(8330).also { server += it }
        s.befehl("sperre 1")
        finde(s)
        starte()
        melde(s.pins["A"]!!)
        oeffne()
        val w = { a.wertung!! }
        fun werte(anzahl: List<Int>) {
            for ((i, n) in anzahl.withIndex()) {
                warte("Tanz $i") { w().tanz == i }
                w().gezeigteRunde!!.startnummern.take(n).forEach { w().kreuz(it) }
                laeuft(600)
                tippe("Tanz bestätigen")
                if (n != 6) { warte("Rückfrage") { zeigt("Trotzdem bestätigen") }; bild("rueckfrage"); laeuft(600); tippe("Trotzdem bestätigen") }
            }
        }
        werte(listOf(6, 5, 6))
        warte("Übersicht") { w().ansicht == Ansicht.UEBERSICHT }
        bild("uebersicht-leer")
        assertFalse(w().kannAbsenden)
        unterschreibe()
        bild("uebersicht")
        laeuft(600)
        tippe("Wertung absenden")
        warte("Quittung") { a.wertung?.gezeigteRunde?.let { w().bogen(it).abgesendet } == true }
        bild("abgesendet")
        assertTrue(s.befehl("bogen 0 A"), "abgesendet" in s.befehl("bogen 0 A"))
        assertEquals("offen", s.befehl("korrektur 0 A"))
        warte("Korrektur") { a.wertung?.ansicht == Ansicht.KREUZE || a.wertung?.ansicht == Ansicht.START }
        bild("korrektur")
        assertEquals("korrektur", w().hinweis(w().gezeigteRunde!!)?.schluessel)
        assertTrue(w().unterschriftFehlt)
    }

    @Test fun endrundeMitUnterschrift() {
        val s = Server(8340).also { server += it }
        s.befehl("sperre 0")
        finde(s)
        starte()
        melde(s.pins["B"]!!)
        val w = { a.wertung!! }
        oeffne()
        assertEquals(Ansicht.PLAETZE, w().ansicht)
        val nummern = w().gezeigteRunde!!.startnummern
        for (i in 0..2) {
            nummern.forEachIndexed { k, nr ->
                tippe("Nr. $nr, Platz ${k + 1}")
                if (i == 0 && k == 2) bild("plaetze-halb")
            }
            if (i == 0) {
                w().platz(nummern[1], 1) // nur ein alter Stand kann doppelte Plätze haben
                laeuft()
                bild("plaetze-doppelt")
                assertFalse(w().kannBestaetigen)
                w().platz(nummern[1], 2)
                laeuft()
                bild("plaetze")
            }
            laeuft(600)
            tippe("Tanz bestätigen")
        }
        unterschreibe()
        laeuft(600)
        tippe("Wertung absenden")
        warte("Quittung") { a.wertung?.gezeigteRunde?.let { w().bogen(it).abgesendet } == true }
        bild("plaetze-abgesendet")
    }

    @Test @Config(qualifiers = "de-w800dp-h1280dp-port-xhdpi") fun absoluteWertungBisZumRundenende() {
        val s = Server(8350, "ajs", "zu").also { server += it }
        s.befehl("frei 0")
        s.befehl("uhr 0 0 60")
        finde(s)
        starte()
        melde(s.pins["A"]!!)
        val w = { a.wertung!! }
        for (tanz in 0..1) {
            if (tanz == 1) { warte("Quittung") { a.wertung?.gezeigteRunde?.let { w().bogen(it).abgesendet } == true }; bild("ajs-quittung"); s.befehl("frei 0") }
            warte("Tanz $tanz") { a.wertung?.ansicht == Ansicht.AJS && w().gezeigteRunde!!.tanz == tanz }
            if (tanz == 0) { tippe("7"); tippe(",25"); bild("ajs-tablet") }
            while (a.wertung?.ansicht == Ansicht.AJS && w().gezeigteRunde!!.tanz == tanz) {
                while (w().feld != null && !w().kannBestaetigen) { w().ajs(800, false); w().ajs(850, true) }
                laeuft(600)
                w().bestaetige()
                laeuft(600)
                if (zeigt("Wertung absenden") && w().ansicht == Ansicht.AJS) break
            }
            if (sicht().filterIsInstance<Button>().any { it.text == "Wertung absenden" } && w().ansicht == Ansicht.AJS) { bild("ajs-frage"); tippe("Wertung absenden") }
            if (w().ansicht == Ansicht.UEBERSICHT) { bild("ajs-unterschrift"); unterschreibe(); laeuft(600); tippe("Wertung absenden") }
        }
        warte("Rückkehr läuft") { a.wertung?.restBisRueckkehr != null }
        bild("ajs-ende")
        warte("Startseite") { a.wertung == null }
        bild("startseite")
        assertTrue(s.befehl("bogen 0 A 1"), "abgesendet" in s.befehl("bogen 0 A 1"))
    }

    /** Formation: Punkte je Wertungsgebiet bis zur Quittung; was am Turnierrechner liegt, stimmt mit der Eingabe überein. */
    private fun formation(port: Int, name: String, schrift: Int = 1, dunkel: Boolean = false) {
        val s = Server(port, "formation").also { server += it }
        s.befehl("sperre 1")
        finde(s)
        e.schrift = schrift
        if (dunkel) e.schema = "dunkel"
        starte()
        melde(s.pins["A"]!!)
        val w = { a.wertung!! }
        oeffne()
        assertEquals(Ansicht.PUNKTE, w().ansicht)
        for (x in listOf(9, 8, 6)) tippe("$x Punkte")
        bild("punkte-$name")
        for (x in listOf(8, 7, 7, 6, 6, 5, 5, 8, 7, 4, 4, 9, 9)) tippe("$x Punkte")
        assertTrue(w().punkteFertig)
        tippe("Weiter zu den Kreuzen")
        assertEquals(Ansicht.KREUZE, w().ansicht)
        bild("punkte-kreuze-$name")
        val r = w().gezeigteRunde!!
        assertEquals(r.kreuzvorgabe, w().bogen(r).werte[0].sum())
        val ohne = r.startnummern.first { w().bogen(r).werte[0][r.spalte(it)] == 0 }
        w().kreuz(r.startnummern.first { w().bogen(r).werte[0][r.spalte(it)] == 1 })
        laeuft(700)
        bild("punkte-fehlt-$name")
        w().kreuz(ohne)
        laeuft(700)
        tippe("Tanz bestätigen")
        assertTrue(zeigt("Wertung bitte prüfen"))
        bild("punkte-rueckfrage-$name")
        laeuft(600)
        tippe("Trotzdem bestätigen")
        unterschreibe()
        laeuft(600)
        tippe("Wertung absenden")
        warte("Quittung") { a.wertung?.gezeigteRunde?.let { w().bogen(it).abgesendet } == true }
        assertTrue(s.befehl("bogen 0 A"), "abgesendet" in s.befehl("bogen 0 A"))
    }
    @Test fun formationHoch() = formation(8410, "hoch")
    @Test @Config(qualifiers = "de-w360dp-h640dp-port-xhdpi") fun formationKleinGross() = formation(8420, "klein-gross", 3)
    @Test @Config(qualifiers = "de-w800dp-h360dp-land-xhdpi") fun formationQuerDunkel() = formation(8430, "quer", dunkel = true)
    @Test @Config(qualifiers = "de-w1280dp-h800dp-land-hdpi") fun formationTabletQuer() = formation(8440, "tablet-quer")

    /** Der Solotanz mit zwei Werten je Paar in den Lagen, die knapp sind. */
    private fun solo(port: Int, name: String, schrift: Int = 1, dunkel: Boolean = false) {
        val s = Server(port, "ajs", "wdsf").also { server += it }
        s.befehl("sperre 0")
        finde(s)
        e.schrift = schrift
        if (dunkel) e.schema = "dunkel"
        starte()
        melde(s.pins["C"]!!)
        assertEquals(Ansicht.AUSWAHL, a.wertung!!.ansicht)
        bild("auswahl-$name")
        a.wertung!!.waehleRunde(a.wertung!!.runden.first { it.tanz == 1 }.freigabe)
        laeuft()
        a.wertung!!.ajs(750, true)
        bild("solo-$name")
        tippe(sicht().first { it is Taste && it.text.endsWith("Aa") }.contentDescription.toString())
        bild("einstellungen-$name")
    }
    @Test @Config(qualifiers = "de-w800dp-h360dp-land-xhdpi") fun soloQuerDunkel() = solo(8360, "quer", dunkel = true)
    @Test @Config(qualifiers = "de-w568dp-h320dp-land-xhdpi") fun soloKleinQuerGross() = solo(8370, "klein-quer-gross", 3)
    @Test @Config(qualifiers = "de-w360dp-h640dp-port-xhdpi") fun soloKleinGross() = solo(8380, "klein-gross", 3)
    @Test @Config(qualifiers = "de-w411dp-h891dp-port-420dpi") fun soloHoch() = solo(8390, "hoch")
    @Test @Config(qualifiers = "de-w1280dp-h800dp-land-hdpi") fun soloTabletQuer() = solo(8400, "tablet-quer")
}
