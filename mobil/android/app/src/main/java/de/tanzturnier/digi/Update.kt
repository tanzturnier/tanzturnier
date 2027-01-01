// Updates der App (docs/digi-app.md „Updates“, ADR-40). Nur Android: Unter iOS verteilt TestFlight.
// Geladen wird still beim Turnierrechner, angeboten erst nach der Veranstaltung: Kein Wertungsrichter soll davon etwas sehen.
package de.tanzturnier.digi

import android.app.Activity
import android.app.PendingIntent
import android.app.admin.DevicePolicyManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageInfo
import android.content.pm.PackageInstaller
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.content.ContextCompat
import androidx.core.content.IntentCompat
import androidx.core.content.pm.PackageInfoCompat
import java.io.File
import java.io.IOException
import kotlin.math.abs

const val UPDATE_RUHE_MS = 36 * 3_600_000L   // so lange war kein Turnierrechner mehr da: auch die Nacht zwischen zwei Turniertagen zählt nicht
const val UPDATE_SUCHE_MS = 60_000L          // und auch diese Suche blieb ohne Erfolg
const val UPDATE_NOCHMAL_MS = 600_000L

/**
 * Darf die Startseite das Update anbieten? [letzterKontakt] und [uhr] sind Uhrzeiten, 0 = nie verbunden; [suchtSeit] in
 * Millisekunden, null = verbunden. Geht die Uhr rückwärts, zählt der Abstand.
 */
fun updateAnbieten(letzterKontakt: Long, uhr: Long, suchtSeit: Long?): Boolean =
    suchtSeit != null && suchtSeit >= UPDATE_SUCHE_MS && abs(uhr - letzterKontakt) >= UPDATE_RUHE_MS

private val FASSUNG = Regex("[0-9]{1,4}(\\.[0-9]{1,4}){2}")

/** Zahlenweise wie neuereVersion() im Programm. Unlesbares ist nie neuer. */
fun neuereFassung(a: String, b: String): Boolean {
    if (!FASSUNG.matches(a) || !FASSUNG.matches(b)) return false
    val x = a.split(".").map { it.toInt() }
    val y = b.split(".").map { it.toInt() }
    return (0..2).firstOrNull { x[it] != y[it] }?.let { x[it] > y[it] } == true
}

/**
 * Holt das Paket in Stücken, je [takt] höchstens eines: Die Halle braucht das WLAN für die Wertungen.
 * [lade] fragt einen Turnierrechner und antwortet auf demselben Faden mit Status und Inhalt.
 */
class Updateholer(
    private val ordner: File, private val eigene: String, private val pruefe: (File) -> Boolean,
    private val lade: (Rechner, String, (Int, ByteArray) -> Unit) -> Unit,
) {
    private data class Angebot(val von: Rechner, val version: String, val groesse: Int, val sha256: String)
    private var angebot: Angebot? = null
    private var unterwegs = false
    private val naechste = HashMap<String, Long>() // je Turnierrechner: vorher nicht wieder fragen
    private val teil = File(ordner, "teil")

    /** Geprüft und bereit zum Installieren. */
    var bereit: Pair<String, File>? = null; private set

    init {
        ordner.mkdirs()
        // Nach dem Update liegt hier noch das eigene Paket.
        for (d in ordner.listFiles().orEmpty()) {
            val v = d.name.removeSuffix(ENDE)
            if (d.name.endsWith(ENDE) && neuereFassung(v, bereit?.first ?: eigene) && pruefe(d)) { bereit?.second?.delete(); bereit = v to d } else d.delete()
        }
    }

    /** [rechner]: verbundene Turnierrechner, leer = gerade nicht laden. */
    fun takt(rechner: List<Rechner>, jetzt: Long) {
        if (unterwegs) return
        val a = angebot
        if (a == null) {
            val r = rechner.firstOrNull { jetzt >= (naechste[it.schluessel] ?: 0) } ?: return
            naechste[r.schluessel] = jetzt + UPDATE_NOCHMAL_MS
            frage(r, "app") { status, inhalt -> if (status == 200) beginne(r, inhalt) }
        } else if (a.von in rechner) {
            val da = teil.length()
            frage(a.von, "app/${a.version}/${da / STUECK}") { status, inhalt -> nimm(a, da, status, inhalt) }
        } else if (rechner.isNotEmpty()) angebot = null // der ist weg, ein anderer hat es vielleicht
    }

    private fun frage(r: Rechner, pfad: String, fertig: (Int, ByteArray) -> Unit) {
        unterwegs = true
        lade(r, pfad) { status, inhalt -> unterwegs = false; fertig(status, inhalt) }
    }

    private fun beginne(r: Rechner, inhalt: ByteArray) {
        val n = jsonKarte(inhalt.toString(Charsets.UTF_8)) ?: return
        val version = n["version"] as? String ?: return
        val groesse = (n["groesse"] as? Number)?.toInt() ?: return
        val sha = n["sha256"] as? String ?: return
        if (!neuereFassung(version, bereit?.first ?: eigene) || groesse !in 1..HOECHSTENS) return
        try { teil.writeBytes(ByteArray(0)) } catch (e: IOException) { return }
        angebot = Angebot(r, version, groesse, sha)
    }

    private fun nimm(a: Angebot, da: Long, status: Int, inhalt: ByteArray) {
        if (status == 0) return // Funkloch: beim nächsten Takt noch einmal
        val soll = minOf(STUECK, a.groesse - da)
        if (status != 200 || inhalt.size.toLong() != soll) { verwirf(); return }
        try { teil.appendBytes(inhalt) } catch (e: IOException) { verwirf(); return }
        if (da + soll < a.groesse) return
        val ziel = File(ordner, a.version + ENDE)
        if (sha256(teil.readBytes()) == a.sha256 && pruefe(teil) && teil.renameTo(ziel)) {
            bereit?.second?.delete()
            bereit = a.version to ziel
            angebot = null
        } else verwirf()
    }

    private fun verwirf() { angebot = null; teil.delete() }

    companion object {
        const val STUECK = 128 * 1024L // wie kAppStueck in webserver.h
        const val HOECHSTENS = 100_000_000
        private const val ENDE = ".apk"
    }
}

/**
 * Prüft und installiert ein Paket. Vertraut wird der Unterschrift des Pakets, nicht dem Turnierrechner: Sie muss die der
 * laufenden App sein. Android prüft beim Installieren dasselbe noch einmal.
 */
class Einspieler(private val a: Activity, private val fehler: () -> Unit) {
    private val pm = a.packageManager
    private val meldung = a.packageName + ".UPDATE"

    private val empfaenger = object : BroadcastReceiver() {
        override fun onReceive(k: Context, i: Intent) {
            when (i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)) {
                PackageInstaller.STATUS_PENDING_USER_ACTION ->
                    IntentCompat.getParcelableExtra(i, Intent.EXTRA_INTENT, Intent::class.java)?.let { a.startActivity(it) } ?: fehler()
                PackageInstaller.STATUS_SUCCESS -> {}
                else -> fehler() // auch nach „Abbrechen“
            }
        }
    }

    init { ContextCompat.registerReceiver(a, empfaenger, IntentFilter(meldung), ContextCompat.RECEIVER_NOT_EXPORTED) }
    fun schliesse() = a.unregisterReceiver(empfaenger)

    @Suppress("DEPRECATION") // die neuere Angabe fehlt bei Paketdateien auf älteren Android-Fassungen
    private fun unterschriften(i: PackageInfo) = i.signatures.orEmpty().map { it.toCharsString() }.toSet()

    @Suppress("DEPRECATION")
    fun pruefe(paket: File): Boolean {
        val neu = pm.getPackageArchiveInfo(paket.path, PackageManager.GET_SIGNATURES) ?: return false
        val hier = pm.getPackageInfo(a.packageName, PackageManager.GET_SIGNATURES)
        return neu.packageName == a.packageName && PackageInfoCompat.getLongVersionCode(neu) > PackageInfoCompat.getLongVersionCode(hier) &&
            unterschriften(neu).let { it.isNotEmpty() && it == unterschriften(hier) }
    }

    /** Ein Vereinsgerät installiert ohne Rückfrage; sonst fragt Android, beim ersten Mal auch nach der Erlaubnis dafür. */
    fun installiere(paket: File) {
        Thread {
            try {
                val i = pm.packageInstaller
                val p = PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
                p.setAppPackageName(a.packageName)
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) p.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED)
                i.openSession(i.createSession(p)).use { s ->
                    s.openWrite("digi", 0, paket.length()).use { aus -> paket.inputStream().use { it.copyTo(aus) }; s.fsync(aus) }
                    val art = PendingIntent.FLAG_UPDATE_CURRENT or if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) PendingIntent.FLAG_MUTABLE else 0
                    s.commit(PendingIntent.getBroadcast(a, 0, Intent(meldung).setPackage(a.packageName), art).intentSender)
                }
            } catch (e: Exception) { a.runOnUiThread(fehler) } // voller Speicher oder vom Gerät verboten
        }.start()
    }
}

/** Beim Update beendet Android die App, und das Vereinsgerät stünde offen auf dem Startbildschirm. Nur ein Geräteinhaber darf sich selbst wieder öffnen. */
class NachUpdate : BroadcastReceiver() {
    override fun onReceive(k: Context, i: Intent) {
        if (i.action != Intent.ACTION_MY_PACKAGE_REPLACED) return
        if ((k.getSystemService(Context.DEVICE_POLICY_SERVICE) as DevicePolicyManager).isDeviceOwnerApp(k.packageName))
            k.startActivity(Intent(k, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }
}
