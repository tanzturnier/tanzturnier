// Alles ohne Android: Adresse, PIN, Geste. Gegenstück: mobil/ios/Digi/Kern.swift, gleiche Regeln, gleiche Testfälle.
package de.tanzturnier.digi

import java.net.URI

/** Turnierrechner im Hallennetz. [marke] ist das Einmal-Token der PIN-Karte und wird nie gespeichert. */
data class Adresse(val ursprung: String, val marke: String? = null) {
    /** [lauf] macht die Adresse einmalig: sonst wäre ein neues #t=… nur ein Sprung in der offenen Seite. */
    fun seite(lauf: Long): String = "$ursprung/digi?app=$lauf" + (marke?.let { "#t=$it" } ?: "")
    val anzeige: String get() = ursprung.substringAfter("://")
    fun gehoertDazu(url: String): Boolean = url == ursprung || url.startsWith("$ursprung/")

    companion object {
        private val MARKE = Regex("(?:^|&)t=([A-Za-z0-9]+)")
        private val NAME = Regex("[a-z0-9]([a-z0-9-]*[a-z0-9])?(\\.local)?")

        /** QR-Inhalt oder von Hand getippt; null, wenn es kein Turnierrechner sein kann. */
        fun lies(eingabe: String): Adresse? {
            val roh = eingabe.trim()
            if (roh.isEmpty()) return null
            val uri = try { URI(if ("://" in roh) roh else "http://$roh") } catch (e: Exception) { return null }
            val schema = uri.scheme?.lowercase()
            if (schema != "http" && schema != "https") return null
            if (uri.rawUserInfo != null) return null
            val host = uri.host?.lowercase() ?: return null
            // Nur Hallennetz: IPv4-Adresse, einfacher Rechnername oder .local, keine Internetnamen.
            if (!istIpv4(host) && !(NAME.matches(host) && host.any { it.isLetter() })) return null
            if (uri.port == 0 || uri.port > 65535) return null
            if (uri.path !in listOf("", "/", "/digi", "/digi/")) return null
            val port = if (uri.port > 0) ":${uri.port}" else ""
            return Adresse("$schema://$host$port", MARKE.find(uri.rawFragment ?: "")?.groupValues?.get(1))
        }

        private fun istIpv4(host: String): Boolean {
            val teile = host.split(".")
            return teile.size == 4 && teile.all { t -> t.length in 1..3 && t.all { it in '0'..'9' } && t.toInt() <= 255 }
        }
    }
}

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
