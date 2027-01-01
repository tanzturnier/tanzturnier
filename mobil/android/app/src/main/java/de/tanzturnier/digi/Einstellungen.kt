package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.provider.Settings
import java.util.UUID

/** Dauerhafte Einstellungen. Wertungen liegen in der Dateiablage. */
class Einstellungen(private val kontext: Context) {
    private val p = kontext.getSharedPreferences("digi", Context.MODE_PRIVATE)
    private fun text(n: String): String? = p.getString(n, null)
    private fun setze(n: String, w: String?) = p.edit().putString(n, w).apply()

    /** Vorgabe an; die Turnierleitung schaltet sie im Menü für dieses Gerät ab. */
    var sperren: Boolean
        get() = p.getBoolean("sperren", true)
        set(w) = p.edit().putBoolean("sperren", w).apply()

    /** Hatte schon einmal Verbindung; vorher sperrt sich kein Gerät. „ursprung“ stammt aus Fassungen mit QR-Code. */
    var eingerichtet: Boolean
        get() = p.getBoolean("eingerichtet", false) || p.contains("ursprung")
        set(w) = p.edit().putBoolean("eingerichtet", w).apply()

    /** Uhrzeit, zu der zuletzt ein Turnierrechner verbunden war (Update.kt); 0 = nie. */
    var letzterKontakt: Long
        get() = p.getLong("letzterKontakt", 0)
        set(w) = p.edit().putLong("letzterKontakt", w).apply()

    /** Geheime Gerätekennung; übersteht die Neuinstallation, solange die App gleich signiert ist. */
    val geheimnis: String by lazy {
        @SuppressLint("HardwareIds") val android = Settings.Secure.getString(kontext.contentResolver, Settings.Secure.ANDROID_ID)
        if (!android.isNullOrEmpty()) sha256("tzdigi-geraet|$android".toByteArray())
        else text("geheimnis") ?: UUID.randomUUID().toString().also { setze("geheimnis", it) }
    }

    var name: String
        get() = text("name").orEmpty()
        set(w) = setze("name", w)

    /** Notlösung: von Hand eingetragener Rechner samt Fingerabdruck. */
    var vonHand: Rechner?
        get() = text("vonHand")?.let { Rechner.ausText(it) }
        set(w) = setze("vonHand", w?.alsText())

    /** Laufende Wertung: Nach einem Absturz geht es dort weiter. */
    var wertung: Rechner?
        get() = text("wertung")?.let { Rechner.ausText(it) }
        set(w) = setze("wertung", w?.alsText())

    /** Anzeige der Wertungsmaske („Aa“): Schriftstufe 1 bis 3, Farben auto, hell oder dunkel. */
    var schrift: Int
        get() = p.getInt("schrift", 1).coerceIn(1, 3)
        set(w) = p.edit().putInt("schrift", w).apply()
    var schema: String
        get() = text("schema") ?: "auto"
        set(w) = setze("schema", w)

    var besitzer: Besitzer?
        get() = text("besitzer")?.let { Rechner.ausText(it) }?.let { Besitzer(it, text("besitzerName").orEmpty()) }
        set(w) { setze("besitzer", w?.rechner?.alsText()); setze("besitzerName", w?.name) }

    var geloest: Set<String>
        get() = p.getStringSet("geloest", emptySet()).orEmpty().toSet()
        set(w) = p.edit().putStringSet("geloest", w.toSet()).apply()
}
