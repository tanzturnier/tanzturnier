package de.tanzturnier.digi

import android.content.Context

/** Dauerhafte Einstellungen. Wertungen liegen nicht hier, sondern wie im Browser im Speicher der Webseite. */
class Einstellungen(kontext: Context) {
    private val p = kontext.getSharedPreferences("digi", Context.MODE_PRIVATE)

    var ursprung: String?
        get() = p.getString("ursprung", null)
        set(w) = p.edit().putString("ursprung", w).apply()

    /** Vorgabe an; die Turnierleitung schaltet sie im Menü für dieses Gerät ab. */
    var sperren: Boolean
        get() = p.getBoolean("sperren", true)
        set(w) = p.edit().putBoolean("sperren", w).apply()
}
