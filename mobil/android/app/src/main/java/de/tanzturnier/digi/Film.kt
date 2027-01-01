// QR-Film: Ungesendetes geht als Folge kleiner QR-Codes auf ein anderes Digi (docs/architektur/digi-kommunikation.md 6.6a).
// Nur Format und Sammler, ohne Oberfläche und Kamera. Öffnen kann ihn allein der Turnierrechner (src/server/digifilm.cpp).
// Gegenstück: mobil/ios/Digi/Film.swift, gemeinsame Testfälle: tests/digi-film.json.
package de.tanzturnier.digi

import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.security.MessageDigest
import java.util.Base64
import java.util.zip.DeflaterOutputStream
import javax.crypto.Cipher
import javax.crypto.spec.GCMParameterSpec
import javax.crypto.spec.SecretKeySpec

object Film {
    const val NONCE = 12
    const val HOECHSTENS = 999 // Bilder
    private const val TEIL = 180 // Zeichen je Bild: dafür reicht QR-Version 10
    private const val FASSUNG: Byte = 1

    private fun hash(x: ByteArray) = MessageDigest.getInstance("SHA-256").digest(x)
    fun base64(x: ByteArray): String = Base64.getUrlEncoder().withoutPadding().encodeToString(x)
    /** null = kein Base64url. */
    fun ausBase64(x: String): ByteArray? = try { Base64.getUrlDecoder().decode(x) } catch (e: IllegalArgumentException) { null }

    /** Merkpunkte bleiben auf dem Gerät. */
    fun inhalt(veranstaltung: String, wr: Int, boegen: List<Pair<String, Bogen>>): Nachricht = mapOf("v" to veranstaltung, "wr" to wr, "boegen" to boegen.map { (freigabe, b) ->
        mapOf(
            "freigabe" to freigabe, "werte" to b.werte, "werte2" to b.werte2, "revision" to b.revision, "gesendet" to b.gesendet, "ausstehend" to b.ausstehend,
            "bestaetigt" to b.bestaetigt, "verworfen" to b.verworfen, "fest" to b.fest, "striche" to b.unterschrift.map { differenzen(it) },
        ) + (if (b.gebiete.isEmpty()) emptyMap() else mapOf("gebiete" to b.gebiete, "punkte" to b.punkte)) + if (b.lifts.isEmpty()) emptyMap() else mapOf("lifts" to b.lifts)
    })
    /** Ein Bogen aus dem Inhalt, wie ihn der Turnierrechner zurückgibt. */
    fun bogen(n: Nachricht) = Bogen.lies(n + ("unterschrift" to tafel(n["striche"]).map { punkte(it) }))

    /** Ein Strich als erster Punkt und danach die Schritte von Punkt zu Punkt: packt sich viel kleiner. */
    fun differenzen(strich: List<Int>) = strich.mapIndexed { i, x -> if (i < 2) x else x - strich[i - 2] }
    fun punkte(differenzen: List<Int>): List<Int> = differenzen.toMutableList().also { for (i in 2 until it.size) it[i] += it[i - 2] }

    fun text(inhalt: Nachricht) = JSONObject(inhalt).toString()
    /** zlib mit Kopf und Adler32. */
    fun packe(text: String): ByteArray = ByteArrayOutputStream().also { aus -> DeflaterOutputStream(aus).use { it.write(text.toByteArray()) } }.toByteArray()

    fun verschluessle(gepackt: ByteArray, sitzung: String, nonce: ByteArray): ByteArray {
        val kopf = byteArrayOf(FASSUNG) + hash("tz-film-kennung|$sitzung".toByteArray()).copyOf(8)
        val c = Cipher.getInstance("AES/GCM/NoPadding")
        c.init(Cipher.ENCRYPT_MODE, SecretKeySpec(hash("tz-film-schluessel|$sitzung".toByteArray()), "AES"), GCMParameterSpec(128, nonce))
        c.updateAAD(kopf)
        return kopf + nonce + c.doFinal(gepackt) // der Tag hängt schon dahinter
    }

    fun kennung(film: ByteArray) = base64(hash(film).copyOf(3))
    fun bilder(film: ByteArray): List<String> = base64(film).chunked(TEIL).let { teile -> teile.mapIndexed { i, x -> "TZF1:${kennung(film)}:${i + 1}:${teile.size}:$x" } }
}

/** Setzt den Film aus den gelesenen Bildern zusammen, in jeder Reihenfolge. */
class Filmsammler {
    private var kennung = ""
    private val teile = HashMap<Int, String>()
    var gesamt = 0; private set
    val gelesen get() = teile.size

    /** Der fertige Film als Base64url, sobald das letzte Bild da ist. Fremde Texte zählen nicht, ein anderer Film beginnt von vorn. */
    fun nimm(text: String): String? {
        val (k, i, n, teil) = BILD.matchEntire(text)?.destructured ?: return null
        val nr = i.toInt()
        val zahl = n.toInt()
        if (nr !in 1..zahl) return null
        if (k != kennung || zahl != gesamt) { teile.clear(); kennung = k; gesamt = zahl }
        teile[nr] = teil
        if (teile.size < gesamt) return null
        val film = (1..gesamt).joinToString("") { teile.getValue(it) }
        if (Film.ausBase64(film)?.let { Film.kennung(it) } == kennung) return film
        teile.clear() // verlesen: noch einmal von vorn
        return null
    }

    private companion object { val BILD = Regex("TZF1:([A-Za-z0-9_-]{4}):([0-9]{1,3}):([0-9]{1,3}):([A-Za-z0-9_-]{1,180})") }
}
