package de.tanzturnier.digi

import android.content.Context
import android.util.Base64
import java.security.SecureRandom

/** Dauerhafte Einstellungen. Wertungen liegen nicht hier, sondern wie im Browser im Speicher der Webseite. */
class Einstellungen(kontext: Context) {
    private val p = kontext.getSharedPreferences("digi", Context.MODE_PRIVATE)

    var ursprung: String?
        get() = p.getString("ursprung", null)
        set(w) = p.edit().putString("ursprung", w).apply()

    /** Einmal ausdrücklich „Ohne Sperre“ gewählt: nicht bei jeder Verbindung wieder fragen. */
    var ohneSperre: Boolean
        get() = p.getBoolean("ohneSperre", false)
        set(w) = p.edit().putBoolean("ohneSperre", w).apply()

    val hatPin: Boolean get() = p.contains("pin")

    fun setzePin(pin: String) {
        val salz = ByteArray(16).also { SecureRandom().nextBytes(it) }
        p.edit().putString("salz", b64(salz)).putString("pin", b64(Pin.streuwert(pin, salz))).putBoolean("ohneSperre", false).apply()
    }

    fun loeschePin() = p.edit().remove("pin").remove("salz").putBoolean("ohneSperre", true).apply()

    fun stimmtPin(pin: String): Boolean {
        val salz = Base64.decode(p.getString("salz", null) ?: return false, Base64.NO_WRAP)
        return Pin.gleich(Pin.streuwert(pin, salz), Base64.decode(p.getString("pin", null) ?: return false, Base64.NO_WRAP))
    }

    private fun b64(b: ByteArray) = Base64.encodeToString(b, Base64.NO_WRAP)
}
