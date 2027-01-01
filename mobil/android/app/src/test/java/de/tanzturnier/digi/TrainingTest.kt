package de.tanzturnier.digi

import android.app.AlertDialog
import android.graphics.Bitmap
import android.graphics.Canvas
import android.os.Looper
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import android.widget.TextView
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.shadows.ShadowAlertDialog
import java.io.File
import java.time.Duration

/** Trainingsmodus in der ganzen App, ohne Turnierrechner. Bilder nach BILDER=<Ordner>. Gegenstück: TrainingTests.swift. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34], qualifiers = "de-w411dp-h891dp-port-420dpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class TrainingTest {
    private val uebungen = Uebung.lies(jsonKarte(File("../../gemeinsam/training.json").readText()))
    private lateinit var a: MainActivity

    private fun warte(s: Long) = shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(s))
    private fun alle(v: View): List<View> = if (v.visibility != View.VISIBLE) emptyList() else listOf(v) + if (v is ViewGroup) (0 until v.childCount).flatMap { alle(v.getChildAt(it)) } else emptyList()
    private fun texte() = alle(a.window.decorView).filterIsInstance<TextView>().map { it.text.toString() }
    private fun taste(x: String) = alle(a.window.decorView).filterIsInstance<TextView>().firstOrNull { it.isClickable && it.text.toString().substringBefore('\n') == x }
    private fun tippe(x: String) { (taste(x) ?: throw AssertionError("$x fehlt: ${texte()}")).performClick(); shadowOf(Looper.getMainLooper()).idle() }
    private fun bild(name: String) {
        val ziel = System.getenv("BILDER") ?: return
        val v = a.window.decorView
        val b = Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888)
        v.draw(Canvas(b))
        File(ziel).mkdirs()
        File(ziel, "$name.png").outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }

    private fun oeffneUebersicht() {
        val c = Robolectric.buildActivity(MainActivity::class.java)
        assertEquals("nach 3 Sekunden", 3_000L, c.get().geduld)
        c.get().geduld = 10_000 // setup() lässt die Uhr schon einige Sekunden laufen
        a = c.setup().windowFocusChanged(true).get()
        assertNotNull("schon während der Suche", taste("Trainingsmodus"))
        warte(11)
        bild("start")
        tippe("Trainingsmodus")
    }
    private fun uebersichtDa() = assertTrue("${texte()}", uebungen.all { taste(it.name) != null } && taste("‹ Startseite") != null)

    /** Wertet, was gerade zu sehen ist; true = Quittung steht da. Formationen: Kreuze und Plätze sind aus den Punkten vorbelegt. */
    private fun werte(w: Wertung): Boolean {
        val r = w.gezeigteRunde!!
        val b = w.bogen(r)
        when (w.ansicht) {
            Ansicht.START -> w.waehleTanz(w.tanz)
            Ansicht.PUNKTE -> { repeat(Regeln.punkteOffen(r, b).size) { w.punkte(it / 2 + 3) }; w.punkteWeiter() }
            Ansicht.KREUZE -> {
                val an = r.startnummern.filter { b.werte[w.tanz][r.spalte(it)] == 1 }
                if (r.gebiete.isEmpty()) for (nr in r.startnummern) if ((nr in an) != (nr in r.startnummern.take(r.kreuzvorgabe))) w.kreuz(nr)
                w.bestaetige()
            }
            Ansicht.PLAETZE -> { if (r.gebiete.isEmpty()) r.startnummern.forEachIndexed { i, nr -> if (b.werte[w.tanz][i] != i + 1) { if (b.werte[w.tanz][i] > 0) w.platz(nr, b.werte[w.tanz][i]); w.platz(nr, i + 1) } }; w.bestaetige() }
            Ansicht.AJS -> {
                val heat = Regeln.heats(r, 0)[w.heat]
                // AJS 24: im Finale jeder Wert nur einmal, im Halbfinale ein Gleichstand an der Grenze (Platz 6 und 7)
                if (r.ajs?.skating == true) heat.forEach { nr -> for (k in 0 until r.ajs.spalten) { w.waehleFeld(AjsFeld(nr, k)); w.ajs(900 - 10 * r.spalte(nr).let { if (!r.ajs.finale && it == 6) 5 else it }) } }
                while (Regeln.ajsOffen(r, b, heat).isNotEmpty()) w.ajs(725)
                w.bestaetige()
            }
            Ansicht.UEBERSICHT -> {
                for (x in Regeln.ajsUnklar(r, b)) {
                    assertEquals(listOf(116, 119), x.nummern)
                    w.waehleAnGrenze(x, 116) // Fehltipp, zurückgenommen
                    warte(1)
                    assertEquals(listOf(116), w.grenzrueck(x.k)?.gewaehlt)
                    w.nimmWahlZurueck(x.k)
                    warte(1)
                    assertTrue(x in Regeln.ajsUnklar(r, b) && w.grenzrueck(x.k) == null)
                    w.waehleAnGrenze(x, 119)
                    warte(1)
                }
                if (r.ajs?.verlangt == 6) assertEquals(listOf(850, 860), listOf(116, 119).map { b.werte[0][r.spalte(it)] })
                assertTrue(Regeln.maengel(r, b).isEmpty())
                assertFalse("ohne Unterschrift kein Ende", w.kannAbsenden)
                w.unterschreibe(listOf(listOf(100, 100, 500, 200, 900, 100)))
                w.frageAbsenden()
            }
            Ansicht.ABGESENDET -> return w.restBisRueckkehr != null
            else -> fail("${w.ansicht}: ${texte()}")
        }
        return false
    }

    @Test fun jedeUebungBisZurUnterschrift() {
        oeffneUebersicht()
        bild("uebersicht")
        val arten = HashSet<Ansicht>()
        uebungen.forEachIndexed { nr, x ->
            uebersichtDa()
            tippe(x.name)
            warte(1)
            val w = a.wertung!!
            assertFalse("kein Ausweg über Abmelden", w.kannAbmelden)
            var n = 0
            do {
                assertTrue("${x.name}: kommt nicht zum Ende, ${w.ansicht}", n++ < 20)
                assertTrue("${x.name}: ${w.warnung?.schluessel}", w.warnung == null && w.gezeigteRunde!!.let { it.bekannt && w.hinweis(it) == null })
                assertTrue("als Training zu erkennen: ${texte()}", texte().any { it.contains("Training: ${x.name}") })
                bild("${nr + 1}-$n-${w.ansicht}")
                arten += w.ansicht
                val fertig = werte(w)
                warte(1)
            } while (!fertig)
            assertTrue(texte().any { it.startsWith("Zurück zur Übersicht in") })
            if (nr % 2 == 0) tippe("Fertig") else warte(11)
            assertNull(a.wertung)
            assertNull(a.zentrale.wertung)
        }
        assertTrue("$arten", arten.containsAll(listOf(Ansicht.START, Ansicht.PUNKTE, Ansicht.KREUZE, Ansicht.PLAETZE, Ansicht.AJS, Ansicht.UEBERSICHT, Ansicht.ABGESENDET)))
        uebersichtDa()
        tippe("‹ Startseite")
        assertTrue(texte().contains("Kein Turnierrechner gefunden"))
        assertFalse("nichts gespeichert", File(a.filesDir, "wertung").walk().any { it.isFile })
    }

    private fun turnierrechner(turniere: List<Any>, port: Int = 8190): Rechner {
        val r = Rechner("ab".repeat(32), port, "127.0.0.1")
        a.zentrale.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.nachricht(r, mapOf("art" to "hallo", "rechner" to "Saal 1"))
        a.nachricht(r, mapOf("art" to "stand", "turniere" to turniere))
        return r
    }

    /** Das Turnier geht vor: Ist eines freigegeben, führt das Ende der Übung zur PIN; eine echte Wertung löst die Übung sofort ab. */
    @Test fun turnierGehtVor() {
        oeffneUebersicht()
        tippe("Kreuze")
        val uebung = a.wertung!!
        val r = turnierrechner(listOf(mapOf("name" to "Hgr S Standard", "flaeche" to "A")))
        assertSame("mitten in der Übung ändert sich nichts", uebung, a.wertung)
        a.zentrale.beginne(Treffer(r, "Saal 1", "s", "", emptyList()), SystemClock.elapsedRealtime())
        assertNotSame(uebung, a.wertung)
        assertFalse(a.wertung!!.training)
        assertEquals(r, a.zentrale.wertung)
    }
    @Test fun freigabeSchliesstDieUebersicht() {
        oeffneUebersicht()
        turnierrechner(emptyList())
        uebersichtDa()
        turnierrechner(listOf(mapOf("name" to "Hgr S Standard", "flaeche" to "A")))
        assertTrue("${texte()}", texte().contains("Hgr S Standard"))
        assertNull(taste("‹ Startseite"))
    }

    /** Auch mit Turnierrechner und freigegebenem Turnier lässt sich üben; erst eine neue Freigabe führt zur PIN. */
    @Test fun trainingBeiLaufendemTurnier() = java.net.ServerSocket(0).use { stumm -> // nimmt an und schweigt, sonst wäre die Verbindung gleich wieder weg
        fun turnierrechner(t: List<Any>) = turnierrechner(t, stumm.localPort - 1)
        val s = mapOf("name" to "Hgr S Standard", "flaeche" to "A")
        val l = mapOf("name" to "Hgr S Latein", "flaeche" to "A")
        oeffneUebersicht()
        tippe("‹ Startseite")
        turnierrechner(emptyList())
        warte(1)
        bild("start-verbunden")
        assertNotNull("${texte()}", taste("Trainingsmodus"))
        turnierrechner(listOf(s))
        warte(1)
        bild("start-pin")
        alle(a.window.decorView).filterIsInstance<EditText>().first().setText("12")
        tippe("Trainingsmodus")
        uebersichtDa()
        turnierrechner(listOf(s))
        uebersichtDa()
        tippe("Kreuze"); warte(1); tippe("✕"); warte(1); tippe("Training beenden"); warte(1)
        uebersichtDa()
        turnierrechner(listOf(s, l))
        assertTrue("${texte()}", texte().contains("Hgr S Latein"))
        assertEquals("", alle(a.window.decorView).filterIsInstance<EditText>().first().text.toString())
        // Nächste Runde desselben Turniers während einer Übung: danach zur PIN.
        tippe("Trainingsmodus")
        tippe("Kreuze")
        warte(1)
        turnierrechner(emptyList())
        turnierrechner(listOf(s))
        assertNotNull(a.wertung)
        tippe("✕"); warte(1); tippe("Training beenden"); warte(1)
        assertNull(taste("‹ Startseite"))
        assertTrue("${texte()}", texte().contains("Hgr S Standard"))
    }

    /** „✕“ im Kopf: mitten in der Übung aufhören, nach Rückfrage. */
    @Test fun uebungAbbrechen() {
        oeffneUebersicht()
        for (x in uebungen) {
            tippe(x.name)
            warte(1)
            val w = a.wertung!!
            tippe("✕")
            warte(1)
            tippe("Weiter üben")
            warte(1)
            assertSame("weiter in derselben Übung", w, a.wertung)
            tippe("✕")
            warte(1)
            bild("abbrechen")
            tippe("Training beenden")
            warte(1)
            assertNull(a.wertung)
            uebersichtDa()
        }
    }

    /** Lift und geteilter letzter Platz in der Übung, wie sie auf dem Schirm stehen. */
    @Test fun liftInDerUebung() {
        oeffneUebersicht()
        tippe("Kreuze")
        warte(1)
        a.wertung!!.waehleTanz(0)
        a.wertung!!.kreuz(12)
        tippe("L")
        warte(1)
        assertTrue("${texte()}", texte().contains("Paar mit Lift antippen"))
        bild("lift-frage")
        a.wertung!!.kreuz(12) // „L“ löst das Kreuz ab
        tippe("L")
        warte(1)
        a.wertung!!.kreuz(18)
        a.wertung!!.kreuz(24) // danach wieder normal
        warte(1)
        assertEquals(listOf(12, 18), a.wertung!!.bogen(a.wertung!!.gezeigteRunde!!).liftsIn(0))
        bild("lift-kreuze")
        assertEquals("${texte()}", 2, texte().count { it.endsWith("\nLift") })
        tippe("✕"); warte(1); tippe("Training beenden"); warte(1)
        tippe("Plätze")
        warte(1)
        val w = a.wertung!!
        w.waehleTanz(0)
        val nr = w.gezeigteRunde!!.startnummern
        tippe("L")
        warte(1)
        bild("lift-plaetze-frage")
        w.lift(nr[1])
        warte(1)
        bild("lift-plaetze")
        assertTrue("${texte()}", texte().contains("Lift, zählt als letzter Platz"))
    }

    /** Ab drei Gruppen mit eigener Seite führt eine Leiste direkt zu jeder. */
    @Test fun gruppenleiste() {
        oeffneUebersicht()
        tippe("Kreuze WDSF")
        warte(1)
        val w = a.wertung!!
        w.waehleTanz(0)
        warte(1)
        assertNull(taste("2"))
        w.waehleTanz(1)
        warte(1)
        tippe("4")
        warte(1)
        bild("gruppenleiste")
        assertEquals(3, w.heat)
        assertTrue(taste("4")!!.isSelected && !taste("1")!!.isSelected)
        assertTrue("${texte()}", texte().contains("110") && !texte().contains("101"))
        tippe("1")
        assertEquals(0, w.heat)
    }

    @Test fun turnierleitungBeendetUebung() {
        oeffneUebersicht()
        tippe("Plätze")
        repeat(5) { for (art in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) SystemClock.uptimeMillis().let { t -> a.dispatchTouchEvent(MotionEvent.obtain(t, t, art, 10f, 10f, 0)) } }
        warte(1)
        val d = ShadowAlertDialog.getLatestDialog() as AlertDialog
        alle(d.window!!.decorView).filterIsInstance<EditText>().first().setText(FREIGABE_PIN)
        d.getButton(AlertDialog.BUTTON_POSITIVE).performClick()
        val liste = (ShadowAlertDialog.getLatestDialog() as AlertDialog).listView
        shadowOf(liste).performItemClick((0 until liste.adapter.count).first { liste.adapter.getItem(it) == a.getString(R.string.m_training_ende) })
        warte(1)
        assertNull(a.wertung)
        uebersichtDa()
    }
}
