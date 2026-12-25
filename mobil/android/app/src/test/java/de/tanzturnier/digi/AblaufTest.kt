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
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowAlertDialog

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

    @Test fun ohnePinKeineSperre() {
        e.ursprung = "http://192.168.1.20:8090"
        starte()
        assertEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    @Test fun startSperrtUndNurPinLoest() {
        e.ursprung = "http://192.168.1.20:8090"
        e.setzePin("4711")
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
        gibPin("4711")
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
        e.ursprung = "http://192.168.1.20:8090"
        e.setzePin("4711")
        starte()
        assertTrue(dpm.isLockTaskPermitted(app.packageName))
        assertNotEquals(ActivityManager.LOCK_TASK_MODE_NONE, am.lockTaskModeState)
    }

    @Test fun pinWirdNichtImKlartextGespeichert() {
        e.setzePin("471199")
        assertTrue(e.stimmtPin("471199"))
        assertFalse(e.stimmtPin("471198"))
        assertFalse(app.getSharedPreferences("digi", 0).all.values.any { it.toString().contains("471199") })
    }
}
