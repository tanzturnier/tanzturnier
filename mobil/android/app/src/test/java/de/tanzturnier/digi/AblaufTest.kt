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
    private fun dialog() = ShadowAlertDialog.getLatestDialog() as AlertDialog

    private fun starte() = Robolectric.buildActivity(MainActivity::class.java).setup().get().also { laeuft() }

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
        assertTrue(texte(a).any { it.startsWith("Digi ${z.digi}") })
        assertFalse("ohne Freigabe keine PIN", felder(a.window.decorView).any())
        val r = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        z.gefunden(r, SystemClock.elapsedRealtime())
        a.offen(r)
        a.nachricht(r, mapOf("art" to "hallo", "rechner" to "Saal 1"))
        a.nachricht(r, mapOf("art" to "stand", "turniere" to listOf(mapOf("name" to "Hgr S Standard", "flaeche" to "Fläche A"))))
        assertTrue(texte(a).contains("Hgr S Standard\nFläche A, Saal 1"))
        assertEquals(1, felder(a.window.decorView).size)
        assertTrue("ab jetzt gesperrt", e.eingerichtet)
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
        assertTrue("Sprache des Wertungsrichters", texte(a).any { it.contains("0 of 2") })
        knoepfe(a.window.decorView).first { it.text == "11" }.performClick()
        assertTrue(texte(a).any { it.contains("1 of 2") })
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
        assertTrue(texte(a).any { it.startsWith("Digi ") })
        assertNotNull(ablage.lies("${r.k}/4/bogen/v/k"))
    }

    /** Ohne gespeicherte Anmeldung gibt es nichts fortzusetzen. */
    @Test fun halbeAnmeldungFuehrtZurStartseite() {
        e.wertung = Rechner("ab".repeat(32), 8190, "127.0.0.1")
        assertNull(starte().zentrale.wertung)
    }

    private fun knoepfe(v: View): List<android.widget.Button> =
        if (v is android.widget.Button) listOf(v) else if (v is ViewGroup) (0 until v.childCount).flatMap { knoepfe(v.getChildAt(it)) } else emptyList()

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
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }
}
