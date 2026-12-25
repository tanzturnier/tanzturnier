// Alles ohne Android: Adresse, Kennung, PIN, Geste. Gegenstück: mobil/ios/Digi/Kern.swift, gleiche Regeln, gleiche Testfälle.
package de.tanzturnier.digi

import java.net.URI
import java.security.MessageDigest

/**
 * Ein gefundener Turnierrechner (docs/digitale-wertung.md, „Digi-App: Suche und Verbindung“).
 * [k] = SHA-256-Fingerabdruck seines Zertifikats, [p] = HTTPS-Port; die WebSocket-Verbindung liegt auf [p] + 1.
 */
data class Rechner(val k: String, val p: Int, val adresse: String) {
    /** Derselbe Rechner unter mehreren Adressen (Kabel und WLAN) bleibt einer. */
    val schluessel: String get() = "$k:$p"
    val ursprung: String get() = "https://$adresse:$p"
    /** [lauf] macht die Adresse einmalig: sonst wäre ein neuer Schein nur ein Sprung in der offenen Seite. */
    fun seite(lauf: Long, schein: String?): String = "$ursprung/digi?app=$lauf" + (schein?.let { "#s=$it" } ?: "")
    fun gehoertDazu(url: String): Boolean = url == ursprung || url.startsWith("$ursprung/")
    /** Eine Zeile für die Einstellungen. */
    fun alsText(): String = "$k $p $adresse"

    companion object {
        private val K = Regex("[0-9a-f]{64}")
        fun lies(k: String, p: Int, adresse: String): Rechner? =
            if (K.matches(k) && p in 1..65534 && Adresse.istIpv4(adresse)) Rechner(k, p, adresse) else null
        fun ausText(text: String): Rechner? {
            val t = text.split(" ")
            return if (t.size == 3) lies(t[0], t[1].toIntOrNull() ?: 0, t[2]) else null
        }
    }
}

/** Notlösung im Menü der Turnierleitung, falls das Netz die Suche nicht durchlässt: nur IPv4-Adressen des Hallennetzes. */
data class Adresse(val host: String, val port: Int) {
    companion object {
        const val PORT = 8190

        fun lies(eingabe: String): Adresse? {
            val roh = eingabe.trim()
            if (roh.isEmpty()) return null
            val uri = try { URI(if ("://" in roh) roh else "https://$roh") } catch (e: Exception) { return null }
            if (uri.scheme?.lowercase() != "https" || uri.rawUserInfo != null) return null
            val host = uri.host ?: return null
            if (!istIpv4(host) || uri.port == 0 || uri.port > 65534) return null
            if (uri.path !in listOf("", "/", "/digi", "/digi/")) return null
            return Adresse(host, if (uri.port > 0) uri.port else PORT)
        }

        fun istIpv4(host: String): Boolean {
            val teile = host.split(".")
            return teile.size == 4 && teile.all { t -> t.length in 1..3 && t.all { it in '0'..'9' } && t.toInt() <= 255 }
        }
    }
}

fun sha256(daten: ByteArray): String = MessageDigest.getInstance("SHA-256").digest(daten).joinToString("") { "%02x".format(it) }

/**
 * Die geheime Gerätekennung für einen Rechner (`k`: Fingerabdruck seines Zertifikats). Jeder bekommt eine
 * andere: Was ein falscher Turnierrechner im Netz erfährt, gilt beim richtigen nicht.
 */
fun kennungFuer(geheimnis: String, k: String): String = sha256("tzdigi-rechner|$k|$geheimnis".toByteArray())

private const val ZEICHEN = "ABCDEFGHJKLMNPQRTUVWXY346789" // ohne 0/O, 1/I, 2/Z, 5/S

/** Vier gut lesbare Zeichen aus der geheimen Gerätekennung, etwa „K7M4“. */
fun digiId(geheimnis: String): String {
    val h = MessageDigest.getInstance("SHA-256").digest("tzdigi-kurz|$geheimnis".toByteArray())
    return (0 until 4).map { ZEICHEN[(h[it].toInt() and 0xff) % ZEICHEN.length] }.joinToString("")
}

/** Empfangsstärke in Zehnerschritten, damit nicht jedes Zittern eine Meldung auslöst: -100 dBm = 0, -50 dBm = 100. */
fun signalProzent(dbm: Int): Int = if (dbm <= -127 || dbm >= 0) -1 else (((dbm + 100) * 2).coerceIn(0, 100) + 5) / 10 * 10

/** Fest für alle Geräte (Entscheidung vom 2026-12-25). Ändern: hier und in Kern.swift, dann beide Apps neu verteilen. */
const val FREIGABE_PIN = "123698"

/** Nach fünf falschen PINs 30 Sekunden Pause, danach bei jedem weiteren Fehler wieder. */
class Versuchsbremse {
    private var fehler = 0
    private var freiAb = 0L
    fun wartezeit(jetztMs: Long): Int = if (jetztMs >= freiAb) 0 else ((freiAb - jetztMs + 999) / 1000).toInt()
    fun falsch(jetztMs: Long) { if (++fehler >= GRENZE) freiAb = jetztMs + PAUSE_MS }
    fun richtig() { fehler = 0; freiAb = 0 }

    companion object {
        const val GRENZE = 5
        const val PAUSE_MS = 30_000L
    }
}

/** Fünfmal kurz in die Ecke oben links, ein Tipp daneben fängt von vorn an. */
class Eckgeste {
    private var zaehler = 0
    private var erster = 0L
    fun tipp(inEcke: Boolean, jetztMs: Long): Boolean {
        if (!inEcke) { zaehler = 0; return false }
        if (zaehler == 0 || jetztMs - erster > DAUER_MS) { zaehler = 0; erster = jetztMs }
        if (++zaehler < TIPPS) return false
        zaehler = 0
        return true
    }

    companion object {
        const val TIPPS = 5
        const val DAUER_MS = 3_000L
        const val ECKE_DP = 88
    }
}
