package de.tanzturnier.digi

import android.app.ActivityManager
import android.app.AlertDialog
import android.app.admin.DevicePolicyManager
import android.content.ComponentName
import android.content.Context
import android.os.Looper
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.InputMethodManager
import android.widget.EditText
import android.widget.TextView
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowAlertDialog
import java.io.File

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class AblaufTest {
    private val app: Context = ApplicationProvider.getApplicationContext()
    private val e = Einstellungen(app)
    private val am = app.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
    private val dpm = app.getSystemService(Context.DEVICE_POLICY_SERVICE) as DevicePolicyManager
    private fun laeuft() = shadowOf(Looper.getMainLooper()).idle()
    private fun tastaturOffen() = shadowOf(app.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).isSoftInputVisible
    private fun dialog() = ShadowAlertDialog.getLatestDialog() as AlertDialog

    private fun starte(geduld: Long? = null) = Robolectric.buildActivity(MainActivity::class.java).also { c -> geduld?.let { c.get().geduld = it } }.setup().windowFocusChanged(true).get().also { laeuft() }

    private fun tippe(a: MainActivity, mal: Int, x: Float = 10f) {
        repeat(mal) {
            for (art in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
                val t = SystemClock.uptimeMillis()
                a.dispatchTouchEvent(MotionEvent.obtain(t, t, art, x, 10f, 0))
            }
        }
        laeuft()
    }

    private fun felder(v: View): List<EditText> =
        if (v is EditText) listOf(v) else if (v is ViewGroup) (0 until v.childCount).flatMap { felder(v.getChildAt(it)) } else emptyList()

    private fun gibPin(pin: String) {
        felder(dialog().window!!.decorView).first().setText(pin)
        dialog().getButton(AlertDialog.BUTTON_POSITIVE).performClick()
        laeuft()
    }

    @Test fun erststartIstFrei() {
        starte()
        assertEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    /** Ein fremdes WLAN, keine Verbindung: Das Menü muss trotzdem aufgehen, sonst ist das Gerät nicht mehr freizubekommen. */
    @Test fun menueGehtOhneVerbindungAuf() {
        val a = starte()
        tippe(a, 5)
        gibPin("123698")
        assertNotNull(dialog().listView)
    }

    @Test fun startseiteZeigtKennungUndFreigabe() {
        val a = starte()
        val z = a.zentrale
        assertTrue(texte(a).containsAll(listOf(z.digi, BuildConfig.VERSION_NAME)))
        assertFalse("ohne Freigabe keine PIN", felder(a.window.decorView).any())
        val stumm = java.net.ServerSocket(0) // nimmt an und schweigt, sonst wäre die Verbindung gleich wieder weg
        val r = Rechner("ab".repeat(32), stumm.localPort - 1, "127.0.0.1")
        z.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.nachricht(r, mapOf("art" to "hallo", "rechner" to "Saal 1"))
        a.nachricht(r, mapOf("art" to "stand", "turniere" to listOf(mapOf("name" to "Hgr S Standard", "flaeche" to "Fläche A"))))
        assertTrue(texte(a).containsAll(listOf("Hgr S Standard", "Fläche A, Saal 1")))
        assertEquals(1, felder(a.window.decorView).size)
        assertTrue("sofort tippen", felder(a.window.decorView).single().hasFocus())
        laeuft()
        assertTrue("Tastatur offen", tastaturOffen())
        (app.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(a.window.decorView.windowToken, 0)
        a.zeigeStart()
        laeuft()
        assertEquals(1, felder(a.window.decorView).size)
        assertFalse("bleibt zu, wenn man sie schließt", tastaturOffen())
        assertTrue("ab jetzt gesperrt", e.eingerichtet)
        stumm.close()
    }

    /** Sucht noch, 3 Sekunden vergeblich, gefunden, Verbindung weg: Die Startseite sagt jedes Mal, woran es liegt. */
    @Test fun startseiteSagtObEinTurnierrechnerDaIst() {
        val a = starte(10_000)
        fun sagt(vararg x: Int) = assertTrue("${texte(a)}", texte(a).containsAll(x.map { app.getString(it) }))
        sagt(R.string.sucht, R.string.noch_keiner)
        shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofSeconds(11))
        sagt(R.string.kein_rechner, R.string.suche_weiter, R.string.nicht_gefunden)
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        a.zentrale.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.nachricht(r, mapOf("art" to "hallo", "rechner" to "Saal 1"))
        a.nachricht(r, mapOf("art" to "stand", "turniere" to emptyList<Any>()))
        sagt(R.string.wartet, R.string.wartet_hinweis)
        assertTrue(texte(a).contains("Saal 1"))
        a.getrennt(r)
        laeuft()
        sagt(R.string.sucht, R.string.noch_keiner)
    }

    /** Nach Absturz oder Neustart steht die Maske wieder da und nimmt Eingaben an, auch ohne Turnierrechner. */
    @Test fun laufendeWertungGehtWeiter() {
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        e.wertung = r
        val ablage = Dateiablage(File(app.filesDir, "wertung"))
        ablage.schreib("${r.k}/sitzung", mapOf("sitzung" to "s", "wr" to mapOf("id" to 4, "kennung" to "A", "name" to "Erika Muster", "sprache" to "en"), "aktiv" to "k"))
        ablage.schreib("${r.k}/4/auftrag", mapOf("version" to 1, "veranstaltungskennung" to "v", "runden" to listOf(karte(gemeinsam("digi-ablauf.json")["runden"])!!["k"])))
        val a = starte()
        assertEquals(r, a.zentrale.wertung)
        assertTrue("Sprache des Wertungsrichters", texte(a).contains("Marks: 2"))
        knoepfe(a.window.decorView).first { it.text == "Tango ›" }.performClick()
        assertEquals(listOf("0 of 2 marks", "2 to go"), zaehlleiste(a))
        knoepfe(a.window.decorView).first { it.text == "11" }.performClick()
        assertEquals(listOf("1 of 2 marks", "1 to go"), zaehlleiste(a))
        assertEquals(1, zahl(ablage.lies("${r.k}/4/bogen/v/k")!!["revision"]))
        // Die Turnierleitung verlässt die Wertung: Startseite, der Bogen bleibt.
        tippe(a, 5)
        gibPin("123698")
        dialog().listView.let { l -> shadowOf(l).performItemClick((0 until l.adapter.count).first { l.adapter.getItem(it) == app.getString(R.string.m_verlassen) }) }
        laeuft()
        dialog().getButton(AlertDialog.BUTTON_POSITIVE).performClick()
        laeuft()
        assertNull(a.zentrale.wertung)
        assertNull(a.wertung)
        assertTrue(texte(a).contains(a.zentrale.digi))
        assertNotNull(ablage.lies("${r.k}/4/bogen/v/k"))
    }

    /** Formation: Punkte je Wertungsgebiet antippen, dann die daraus vorbelegten Kreuze samt Summe. */
    @Test fun formationErstPunkteDannKreuze() {
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        e.wertung = r
        val ablage = Dateiablage(File(app.filesDir, "wertung"))
        ablage.schreib("${r.k}/sitzung", mapOf("sitzung" to "s", "wr" to mapOf("id" to 4, "kennung" to "A", "name" to "Erika Muster", "sprache" to "de"), "aktiv" to "fk"))
        ablage.schreib("${r.k}/4/auftrag", mapOf("version" to 1, "veranstaltungskennung" to "v", "runden" to listOf(karte(gemeinsam("digi-ablauf.json")["runden"])!!["fk"])))
        val a = starte()
        fun taste(x: String) = knoepfe(a.window.decorView).first { it.contentDescription?.toString() == x || it.text.toString() == x }
        taste("Vortrag ›").performClick()
        assertTrue(texte(a).containsAll(listOf("TQ", "Technical Quality", "0 = Lift", "MM", "8 Punkte fehlen")))
        assertFalse(taste("Weiter zu den Kreuzen").isEnabled)
        assertTrue("Lift in TQ", taste("0 Punkte").isEnabled)
        taste("9 Punkte").performClick()
        assertFalse("in MM gibt es keine 0", taste("0 Punkte").isEnabled)
        for (x in listOf(8, 8, 8, 5, 6, 7, 7)) taste("$x Punkte").performClick() // 13: 17, 11: 16, 14: 11, 12: 14
        assertTrue(texte(a).containsAll(listOf("✓", "17", "16", "11", "14")))
        taste("Weiter zu den Kreuzen").performClick()
        assertTrue(taste("Nr. 11, Summe 16").isSelected)
        assertFalse(taste("Nr. 12, Summe 14").isSelected)
        assertEquals("13", taste("Nr. 13, Summe 17").text.toString())
        assertTrue(texte(a).contains("17"))
        assertEquals(listOf("2 von 2 Kreuzen", "✓"), zaehlleiste(a))
        // Gleiche Summe an der Grenze: Der Hinweis steht da, bis die Kreuze vollständig sind.
        taste("Punkte ändern").performClick()
        taste("Nr. 12, MM: 7").performClick()
        taste("9 Punkte").performClick()
        shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofSeconds(1)) // sonst Doppeltipp
        taste("Weiter zu den Kreuzen").performClick()
        fun hinweis() = sichtbar(a).any { it == "Gleiche Summe, bitte selbst entscheiden: Nr. 11, 12" }
        assertFalse("die Kreuze passen noch", hinweis())
        taste("Nr. 11, Summe 16").performClick()
        assertTrue(hinweis())
    }

    /** Maske mit einer gespeicherten Runde aus tests/digi-ablauf.json, ohne Turnierrechner. */
    private fun maskeMit(runde: String, mehr: Nachricht): MainActivity {
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        e.wertung = r
        val ablage = Dateiablage(File(app.filesDir, "wertung"))
        ablage.schreib("${r.k}/sitzung", mapOf("sitzung" to "s", "wr" to mapOf("id" to 4, "kennung" to "A", "name" to "Erika Muster", "sprache" to "de"), "aktiv" to runde))
        ablage.schreib("${r.k}/4/auftrag", mapOf("version" to 1, "veranstaltungskennung" to "v", "runden" to listOf(karte(karte(gemeinsam("digi-ablauf.json")["runden"])!![runde])!! + mehr)))
        return starte()
    }

    private fun taste(a: MainActivity, x: String) = knoepfe(a.window.decorView).first { it.contentDescription?.toString() == x || it.text.toString() == x }

    /** Die Kreise unter der Nummer merken vor, die Nummer selbst setzt das Kreuz. Vorgemerkt zählt nur, wer noch kein Kreuz hat. */
    @Test fun kreiseMerkenVor() {
        val a = maskeMit("k", mapOf("merkpunkte" to true))
        taste(a, "Tango ›").performClick()
        assertTrue(texte(a).any { it.startsWith("Kreise antippen") })
        assertFalse("nur auf Ansage des Turnierrechners", texte(a).contains("Paar fehlt"))
        taste(a, "Nr. 11, Merkpunkte: 0").performClick()
        taste(a, "Nr. 11, Merkpunkte: 1").performClick()
        assertFalse("kein Kreuz", taste(a, "11").isSelected)
        assertEquals(listOf("0 von 2 Kreuzen", "2 zu wenig", "0", "1", "0"), zaehlleiste(a))
        taste(a, "11").performClick()
        assertTrue(taste(a, "11").isSelected)
        assertEquals(listOf("1 von 2 Kreuzen", "1 zu wenig", "0", "0", "0"), zaehlleiste(a))
        taste(a, "Nr. 11, Merkpunkte: 2").performClick()
        taste(a, "Nr. 11, Merkpunkte: 3").performClick()
        taste(a, "Nr. 11, Merkpunkte: 0")
        assertTrue("das Kreuz bleibt", taste(a, "11").isSelected)
        taste(a, "12").performClick()
        taste(a, "13").performClick()
        assertEquals(listOf("3 von 2 Kreuzen", "1 zu viel"), zaehlleiste(a).take(2))
    }

    /** Rückmeldung 2027-01-01: Merkpunkte dienen dem Auffüllen, ein Tipp auf die Zahl unten kreuzt die Vorgemerkten an. */
    @Test fun vorgemerkteUntenAnkreuzen() {
        val a = maskeMit("k", mapOf("merkpunkte" to true, "merkKreuze" to true))
        taste(a, "Tango ›").performClick()
        assertTrue(texte(a).any { it.contains("Unten antippen: Paare ankreuzen") })
        assertFalse("niemand vorgemerkt", taste(a, "Paare mit Merkpunkten 1 ankreuzen: 0").isEnabled)
        for (nr in listOf(11, 12)) taste(a, "Nr. $nr, Merkpunkte: 0").performClick()
        taste(a, "Nr. 13, Merkpunkte: 0").performClick()
        taste(a, "Nr. 13, Merkpunkte: 1").performClick()
        assertEquals(listOf("0 von 2 Kreuzen", "2 zu wenig", "2", "1", "0"), zaehlleiste(a))
        taste(a, "Paare mit Merkpunkten 1 ankreuzen: 2").performClick()
        assertEquals(listOf("2 von 2 Kreuzen", "✓", "0", "1", "0"), zaehlleiste(a))
        assertEquals(listOf(true, true, false), listOf("11", "12", "13").map { taste(a, it).isSelected })
    }

    /** Rückmeldung 2027-01-01: Neben einem Lift bleibt der letzte Platz der Runde wählbar, auch mehrfach. */
    @Test fun letzterPlatzNebenLift() {
        val tanz = mapOf("name" to "Tango", "nameEn" to "Tango", "gruppen" to listOf(listOf(21, 22, 23, 24)), "ausgefallen" to emptyList<Int>(), "stand" to 2)
        val a = maskeMit("p", mapOf("startnummern" to listOf(21, 22, 23, 24), "taenze" to listOf(tanz), "mehrereLetzte" to true, "lift" to true))
        taste(a, "Tango ›").performClick()
        taste(a, "L").performClick()
        taste(a, "Nr. 24, Lift").performClick()
        taste(a, "Nr. 21, Platz 1").performClick()
        taste(a, "Nr. 22, Platz 4").performClick()
        assertTrue("noch einmal wählbar", taste(a, "Nr. 23, Platz 4").isEnabled)
        taste(a, "Nr. 23, Platz 3").performClick()
        assertTrue(texte(a).contains("Platz 2 fehlt"))
        taste(a, "Nr. 23, Platz 3").performClick()
        taste(a, "Nr. 23, Platz 4").performClick()
        assertTrue(texte(a).contains("Platz 4 für 3 Paare"))
    }

    /** Startseite, beide Gruppen auf einer Seite, zurück und wieder hinein; das Ziel steht auf dem Knopf. */
    @Test fun startseiteUndGruppen() {
        val a = maskeMit("k", emptyMap())
        assertTrue(texte(a).containsAll(listOf("Hgr S Standard", "Vorrunde", "3 Paare in 2 Gruppen", "2 Kreuze", "Tango", "Quickstep", "offen")))
        taste(a, "Tango ›").performClick()
        assertTrue(texte(a).containsAll(listOf("Gruppe 1 von 2", "Gruppe 2 von 2", "11", "12", "13", "Tanz bestätigen\nQuickstep ›")))
        taste(a, "‹ Start").performClick()
        assertTrue(texte(a).contains("3 Paare in 2 Gruppen"))
    }
    /** WDSF 7.9: je Heat eine Seite. */
    @Test fun heatsAufEigenenSeiten() {
        val a = maskeMit("k", mapOf("kreuzzahlFest" to true))
        taste(a, "Tango ›").performClick()
        assertFalse(texte(a).contains("12"))
        taste(a, "Gruppe 2 ›").performClick()
        assertTrue(texte(a).contains("12"))
        assertFalse(texte(a).contains("11"))
        taste(a, "‹ Gruppe 1").performClick()
        assertTrue(texte(a).contains("11"))
    }

    /** Vergebene Plätze verschwinden bei den anderen, neben dem eigenen bleibt die Zeile leer. */
    @Test fun plaetzeWerdenGesperrt() {
        val a = maskeMit("p", mapOf("merkpunkte" to true))
        taste(a, "Tango ›").performClick()
        fun platz(nr: Int, p: Int) = taste(a, "Nr. $nr, Platz $p")
        assertTrue("ausgefallen", knoepfe(a.window.decorView).none { it.contentDescription?.startsWith("Nr. 23") == true })
        platz(21, 1).performClick()
        assertTrue(platz(21, 1).isSelected)
        assertEquals(listOf("", ""), listOf(platz(21, 2), platz(22, 1)).map { it.text.toString() })
        assertFalse(platz(21, 2).isEnabled || platz(22, 1).isEnabled)
        assertTrue(platz(22, 2).isEnabled)
        taste(a, "Nr. 21, Merkpunkte: 0").performClick()
        taste(a, "Nr. 21, Merkpunkte: 1")
        assertTrue(texte(a).contains("1 von 2 Plätzen"))
        platz(21, 1).performClick()
        assertTrue("wieder frei", platz(22, 1).isEnabled && platz(21, 2).isEnabled)
    }
    /** Rückmeldung aus der Erprobung: Ein Finalplatz musste mehrmals getippt werden. Baut sich die Maske unter dem Finger neu auf, zählt der Tipp trotzdem. */
    @Test fun umbauUnterDemFingerVerschlucktKeinenTipp() {
        val a = maskeMit("p", emptyMap())
        taste(a, "Tango ›").performClick()
        laeuft()
        val vorher = taste(a, "Nr. 21, Platz 1")
        val ort = IntArray(2).also { vorher.getLocationInWindow(it) }
        assertTrue("die Taste liegt im Fenster", vorher.width > 0 && vorher.height > 0)
        fun finger(art: Int) {
            val t = SystemClock.uptimeMillis()
            a.dispatchTouchEvent(MotionEvent.obtain(t, t, art, ort[0] + vorher.width / 2f, ort[1] + vorher.height / 2f, 0))
        }
        finger(MotionEvent.ACTION_DOWN)
        a.wertung!!.sprache = "en" // steht für alles, was den Aufbau ändert, etwa den Hinweis auf fehlende Verbindung
        a.maske!!.zeichne()
        shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(200)) // Android wartet im Rollbereich, ob gerollt wird
        assertSame("unter dem Finger bleibt die Taste", vorher, taste(a, "Nr. 21, Platz 1"))
        finger(MotionEvent.ACTION_UP)
        laeuft()
        assertTrue("der Platz ist gesetzt", knoepfe(a.window.decorView).first { it.contentDescription?.startsWith("No. 21") == true && it.contentDescription.endsWith(" 1") }.isSelected)
    }
    /** Rückmeldung aus der Erprobung: Nach erneuter Anmeldung bei einer abgeschlossenen Runde kam niemand mehr hinaus. */
    @Test fun nachErneuterAnmeldungZurueckZurStartseite() {
        val a = maskeMit("k", mapOf("rundeFertig" to true))
        val w = a.wertung!!
        w.bogen(w.gezeigteRunde!!).abgesendet = true
        a.maske!!.zeichne()
        taste(a, "Zurück zur Startseite").performClick()
        laeuft()
        assertNull(a.wertung)
        assertTrue(texte(a).contains(a.zentrale.digi))
    }
    private fun warte() = shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofSeconds(1))
    private fun ohneKamera(a: MainActivity) = texte(a).any { it.startsWith("Ohne Kamera geht es nicht") }

    /** Rückmeldung 2027-01-01: Eingaben eines Digis ohne Netz waren auf dem Ersatzgerät nicht zu bekommen. Den Film gibt es unter „Aa“, sobald etwas ungesendet ist. */
    @Test fun filmSeiteZeigtCodeUndWerte() {
        val a = maskeMit("k", emptyMap())
        fun menue() { taste(a, "A, Anzeige").performClick(); warte() }
        menue()
        assertTrue(knoepfe(a.window.decorView).none { it.text.toString() == "Auf ein anderes Digi übertragen" })
        taste(a, "Schließen").performClick()
        taste(a, "Tango ›").performClick()
        for (x in listOf("11", "13")) taste(a, x).performClick()
        menue()
        taste(a, "Auf ein anderes Digi übertragen").performClick()
        assertTrue(texte(a).containsAll(listOf("Wertung übertragen", "Tango: 11, 13", "Quickstep: –")))
        assertEquals("volle Helligkeit", 1f, a.window.attributes.screenBrightness)
        val w = a.wertung!!
        w.bogen(w.gezeigteRunde!!).let { it.gesendet = it.revision }
        a.maske!!.zeichne()
        laeuft()
        assertFalse("alles gesendet: schließt sich", texte(a).contains("Wertung übertragen"))
        assertEquals(-1f, a.window.attributes.screenBrightness)
    }

    /** Derselbe Anlass: Nach der Verdrängung steht der Film als Knopf auf der Seite. */
    @Test fun filmKnopfNachVerdraengung() {
        val a = maskeMit("k", emptyMap())
        taste(a, "Tango ›").performClick()
        taste(a, "11").performClick()
        val ablage = Dateiablage(File(app.filesDir, "wertung"))
        val ort = "${"ab".repeat(32)}/sitzung"
        ablage.schreib(ort, ablage.lies(ort)!! + mapOf("sitzung" to null, "filmsitzung" to "s", "verdraengt" to true))
        val b = starte()
        taste(b, "Auf ein anderes Digi übertragen").performClick()
        assertTrue(texte(b).contains("Tango: 11"))
    }

    /** Derselbe Anlass: Gefragt wird nach der Kamera erst beim Tippen, und die Sperre steht der Nachfrage nicht im Weg. */
    @Test fun kameraErstBeimTippen() {
        shadowOf(app.packageManager).setSystemFeature(android.content.pm.PackageManager.FEATURE_CAMERA_ANY, true)
        e.eingerichtet = true
        val a = maskeMit("k", emptyMap())
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
        assertNull(shadowOf(a).lastRequestedPermission)
        taste(a, "Wertung vom anderen Digi holen").performClick()
        val anfrage = shadowOf(a).lastRequestedPermission
        assertEquals(listOf(android.Manifest.permission.CAMERA), anfrage.requestedPermissions.toList())
        assertEquals("sonst erschiene sie nicht", ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
        a.onRequestPermissionsResult(anfrage.requestCode, anfrage.requestedPermissions, intArrayOf(android.content.pm.PackageManager.PERMISSION_DENIED))
        laeuft()
        assertTrue(ohneKamera(a))
        assertNotEquals("wieder gesperrt", ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }
    @Test fun scanseiteOeffnetMitErlaubnis() {
        shadowOf(app.packageManager).setSystemFeature(android.content.pm.PackageManager.FEATURE_CAMERA_ANY, true)
        shadowOf(app as android.app.Application).grantPermissions(android.Manifest.permission.CAMERA)
        val a = maskeMit("k", emptyMap())
        taste(a, "Wertung vom anderen Digi holen").performClick()
        assertTrue(texte(a).contains("Kamera auf den QR-Film des anderen Digis halten."))
        knoepfe(a.window.decorView).last { it.text.toString() == "Schließen" }.performClick()
        laeuft()
        assertFalse(texte(a).contains("Kamera auf den QR-Film des anderen Digis halten."))
    }
    @Test fun geraetOhneKamera() {
        shadowOf(app.packageManager).setSystemFeature(android.content.pm.PackageManager.FEATURE_CAMERA_ANY, false)
        val a = maskeMit("k", emptyMap())
        taste(a, "Wertung vom anderen Digi holen").performClick()
        assertTrue(ohneKamera(a))
    }

    /** WDSF 7.20: Den letzten Platz können sich mehrere teilen. */
    @Test fun letzterPlatzBleibtFrei() {
        val a = maskeMit("p", mapOf("mehrereLetzte" to true))
        taste(a, "Tango ›").performClick()
        taste(a, "Nr. 21, Platz 2").performClick()
        assertTrue(taste(a, "Nr. 22, Platz 2").isEnabled)
    }

    @Test fun fehlendesPaarWirdMitEigenenZiffernGemeldet() {
        val a = maskeMit("k", mapOf("paarMelden" to true))
        fun warteSperre() = shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofSeconds(1))
        fun tippe(x: String) = knoepfe(a.window.decorView).last { it.contentDescription?.toString() == x || it.text.toString() == x }.performClick()
        tippe("Tango ›")
        tippe("Paar fehlt")
        assertTrue(texte(a).any { it.startsWith("Tanzt ein Paar, das hier fehlt?") })
        tippe("7")
        assertFalse("Doppeltipp", texte(a).filter { it == "7" }.size > 1)
        warteSperre()
        for (x in listOf("0", "1", "4", "4", "Löschen", "2")) tippe(x)
        assertTrue(texte(a).contains("142"))
        tippe("Abbrechen")
        assertFalse(texte(a).contains("142"))
    }

    private fun mitUpdate(): java.util.concurrent.atomic.AtomicReference<File> {
        File(app.filesDir, "update").mkdirs()
        File(app.filesDir, "update/9999.101.1.apk").writeText("neu")
        return java.util.concurrent.atomic.AtomicReference()
    }
    private fun starteMit(eingespielt: java.util.concurrent.atomic.AtomicReference<File>) = Robolectric.buildActivity(MainActivity::class.java)
        .also { it.get().pruefePaket = { true }; it.get().spieleEin = eingespielt::set }.setup().windowFocusChanged(true).get().also { laeuft() }
    private val updatetaste = app.getString(R.string.update_taste, "9999.101.1")
    private fun warte(sekunden: Long) = shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofSeconds(sekunden))

    /** Rückmeldung aus der Praxis: Ein Wertungsrichter darf keinen Hinweis auf ein Update bekommen, auch nicht im Funkloch oder in einer Pause. */
    @Test fun updateErscheintNieWaehrendDerVeranstaltung() {
        e.letzterKontakt = System.currentTimeMillis() - 16 * 3_600_000L // zweiter Turniertag, der Turnierrechner ist noch aus
        val a = starteMit(mitUpdate())
        assertNotNull(a.updates.bereit)
        warte(120)
        assertFalse(texte(a).contains(updatetaste))
        // Lange her, aber jetzt verbunden; danach reißt die Verbindung ab.
        e.letzterKontakt = 0
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        a.zentrale.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.nachricht(r, mapOf("art" to "hallo", "rechner" to "Saal 1"))
        warte(2)
        assertFalse(texte(a).contains(updatetaste))
        a.getrennt(r)
        warte(300)
        assertFalse(texte(a).contains(updatetaste))
    }

    /** Auch eine Verbindung, die sofort wieder abreißt, heißt: Die Veranstaltung läuft. */
    @Test fun updateErscheintNichtNachKurzerVerbindung() {
        val a = starteMit(mitUpdate())
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        a.zentrale.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.getrennt(r)
        warte(300)
        assertFalse(texte(a).contains(updatetaste))
    }

    @Test fun updateErscheintNachDerVeranstaltung() {
        e.eingerichtet = true
        e.letzterKontakt = System.currentTimeMillis() - 37 * 3_600_000L
        val eingespielt = mitUpdate()
        val a = starteMit(eingespielt)
        warte(30)
        assertFalse("erst suchen", texte(a).contains(updatetaste))
        warte(40)
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
        knoepfe(a.window.decorView).first { it.text == updatetaste }.performClick()
        assertEquals("9999.101.1.apk", eingespielt.get().name)
        assertEquals("sonst fehlt die Nachfrage von Android", ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    @Test fun updateWartetAufUngesendeteWertung() {
        e.letzterKontakt = 0
        val bogen = Dateiablage(File(app.filesDir, "wertung"))
        bogen.schreib("k/4/bogen/v/f", mapOf("werte" to listOf(listOf(1)), "revision" to 1, "gesendet" to 0))
        assertTrue(bogen.hatUngesendetes())
        val a = starteMit(mitUpdate())
        warte(120)
        assertFalse(texte(a).contains(updatetaste))
    }

    /** Die Turnierleitung kommt über ihre PIN jederzeit an das Update. */
    @Test fun updateImMenueDerTurnierleitung() {
        e.letzterKontakt = System.currentTimeMillis()
        val eingespielt = mitUpdate()
        val a = starteMit(eingespielt)
        tippe(a, 5)
        gibPin("123698")
        dialog().listView.let { l -> shadowOf(l).performItemClick((0 until l.adapter.count).first { l.adapter.getItem(it) == app.getString(R.string.m_update) }) }
        laeuft()
        assertNotNull(eingespielt.get())
    }

    /** Ohne Ersatz für die Prüfung: Was keine richtig unterschriebene App ist, wird nie angeboten. */
    @Test fun fremdesPaketFliegtRaus() {
        mitUpdate()
        assertNull(starte().updates.bereit)
        assertEquals(0, File(app.filesDir, "update").list()!!.size)
    }

    /** Ohne gespeicherte Anmeldung gibt es nichts fortzusetzen. */
    @Test fun halbeAnmeldungFuehrtZurStartseite() {
        e.wertung = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        assertNull(starte().zentrale.wertung)
    }

    private fun knoepfe(v: View): List<android.widget.Button> =
        if (v is android.widget.Button) listOf(v) else if (v is ViewGroup) (0 until v.childCount).flatMap { knoepfe(v.getChildAt(it)) } else emptyList()

    /** Alles, was in der Zählleiste steht: ihr Bereich ist der, den Bedienungshilfen bei jeder Änderung vorlesen. */
    private fun zaehlleiste(a: MainActivity): List<String> {
        fun alle(v: View): List<View> = if (v.visibility != View.VISIBLE) emptyList() else listOf(v) + if (v is ViewGroup) (0 until v.childCount).flatMap { alle(v.getChildAt(it)) } else emptyList()
        val leiste = alle(a.window.decorView).first { it is ViewGroup && it.accessibilityLiveRegion == View.ACCESSIBILITY_LIVE_REGION_POLITE }
        return alle(leiste).filterIsInstance<TextView>().map { it.text.toString() }
    }
    private fun sichtbar(a: MainActivity): List<String> {
        fun alle(v: View): List<View> = if (v.visibility != View.VISIBLE) emptyList() else if (v is ViewGroup) (0 until v.childCount).flatMap { alle(v.getChildAt(it)) } else listOf(v)
        return alle(a.window.decorView).filterIsInstance<TextView>().map { it.text.toString() }
    }
    private fun texte(a: MainActivity): List<String> {
        fun alle(v: View): List<View> = if (v is ViewGroup) (0 until v.childCount).flatMap { alle(v.getChildAt(it)) } else listOf(v)
        return alle(a.window.decorView).filterIsInstance<TextView>().map { it.text.toString() }
    }

    @Test fun abgeschalteteSperreBleibtAus() {
        e.eingerichtet = true
        e.sperren = false
        starte()
        assertEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    @Test fun startSperrtUndNurPinLoest() {
        e.eingerichtet = true
        val a = starte()
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)

        a.onBackPressedDispatcher.onBackPressed()
        assertFalse(a.isFinishing)

        tippe(a, 4)
        assertNull(ShadowAlertDialog.getLatestDialog())
        tippe(a, 1)
        gibPin("0000")
        assertTrue(dialog().isShowing)
        assertEquals("PIN-Dialog bleibt stehen", 1, felder(dialog().window!!.decorView).size)
        gibPin("123698")
        val liste = dialog().listView
        assertNotNull("Menü ist offen", liste)
        assertNotEquals("PIN allein löst noch nicht", ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)

        shadowOf(liste).performItemClick(liste.adapter.count - 1) // App beenden
        laeuft()
        assertTrue(a.isFinishing)
        assertEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    @Test fun vereinsgeraetWirdEingerichtet() {
        val admin = ComponentName(app, Geraeteverwaltung::class.java)
        shadowOf(dpm).setDeviceOwner(admin)
        e.eingerichtet = true
        starte()
        assertTrue(dpm.isLockTaskPermitted(app.packageName))
        assertEquals("für den QR-Film", DevicePolicyManager.PERMISSION_GRANT_STATE_GRANTED, dpm.getPermissionGrantState(admin, app.packageName, android.Manifest.permission.CAMERA))
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    /** Nach dem Update stand ein Vereinsgerät offen auf dem Startbildschirm (Emulator, 2027-01-01). */
    @Test fun vereinsgeraetStartetNachDemUpdateWieder() {
        val ersetzt = android.content.Intent(android.content.Intent.ACTION_MY_PACKAGE_REPLACED).setPackage(app.packageName)
        app.sendBroadcast(ersetzt)
        laeuft()
        assertNull("privates Gerät: Android erlaubt es nicht", shadowOf(app as android.app.Application).nextStartedActivity)
        shadowOf(dpm).setDeviceOwner(ComponentName(app, Geraeteverwaltung::class.java))
        app.sendBroadcast(ersetzt)
        laeuft()
        assertEquals(MainActivity::class.java.name, shadowOf(app as android.app.Application).nextStartedActivity?.component?.className)
    }
}
