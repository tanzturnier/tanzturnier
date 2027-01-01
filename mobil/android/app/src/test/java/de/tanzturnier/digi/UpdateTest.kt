package de.tanzturnier.digi

import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.io.File

/** Rückmeldung aus der Praxis: Das Update kommt still vom Turnierrechner. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class UpdateTest {
    @get:Rule val ordner = TemporaryFolder()
    private val a = Rechner("ab".repeat(32), 8190, "10.0.0.1")
    private val b = Rechner("cd".repeat(32), 8190, "10.0.0.2")
    private val paket = ByteArray(300_000) { (it % 251).toByte() }
    private val log = mutableListOf<String>()
    private var summe = sha256(paket)
    private var echt = true
    private var funkloch = false
    private var version = "27.0102.900"

    private fun holer() = Updateholer(ordner.root, "27.0101.900", { echt }) { r, pfad, fertig ->
        log += "${r.adresse} $pfad"
        val teile = pfad.split("/")
        when {
            funkloch -> fertig(0, ByteArray(0))
            r == b -> fertig(404, ByteArray(0))
            teile.size == 1 -> fertig(200, """{"version":"$version","groesse":${paket.size},"sha256":"$summe"}""".toByteArray())
            else -> (teile[2].toInt() * Updateholer.STUECK.toInt()).let { fertig(200, paket.copyOfRange(it, minOf(paket.size, it + Updateholer.STUECK.toInt()))) }
        }
    }

    @Test fun fassungen() {
        assertTrue(neuereFassung("27.0101.900", "26.1231.2359"))
        assertTrue(neuereFassung("27.0101.1000", "27.0101.900"))
        assertFalse(neuereFassung("27.0101.900", "27.0101.900"))
        for (x in listOf("", "27.1", "../x.1.1", "27.0101.900/..", "99999.1.1")) assertFalse(x, neuereFassung(x, "26.1.1"))
    }

    @Test fun anbieten() {
        val tag = 24 * 3_600_000L
        assertTrue(updateAnbieten(0, 2 * tag, UPDATE_SUCHE_MS))
        assertFalse("verbunden", updateAnbieten(0, 2 * tag, null))
        assertFalse("sucht noch", updateAnbieten(0, 2 * tag, UPDATE_SUCHE_MS - 1))
        assertFalse("kürzlich verbunden", updateAnbieten(2 * tag - UPDATE_RUHE_MS + 1, 2 * tag, UPDATE_SUCHE_MS))
        assertFalse("Uhr leicht zurückgestellt", updateAnbieten(2 * tag + 60_000, 2 * tag, UPDATE_SUCHE_MS))
    }

    @Test fun laedtInStueckenUndMerktSichDasPaket() {
        val h = holer()
        h.takt(emptyList(), 0)
        assertTrue(log.isEmpty())
        h.takt(listOf(a), 0)
        h.takt(listOf(a), 1)
        h.takt(emptyList(), 2) // Wertung: nichts laden, danach an derselben Stelle weiter
        funkloch = true
        h.takt(listOf(a), 3)
        funkloch = false
        h.takt(listOf(a), 4)
        assertNull(h.bereit)
        h.takt(listOf(a), 5)
        assertEquals(listOf("app", "app/$version/0", "app/$version/1", "app/$version/1", "app/$version/2").map { "10.0.0.1 $it" }, log)
        assertEquals(version, h.bereit!!.first)
        assertArrayEquals(paket, h.bereit!!.second.readBytes())
        log.clear()
        h.takt(listOf(a), UPDATE_NOCHMAL_MS) // dieselbe Fassung nicht noch einmal
        h.takt(listOf(a), UPDATE_NOCHMAL_MS + 1)
        assertEquals(1, log.size)
        assertEquals("nach dem Neustart noch da", version, holer().bereit?.first)
    }

    @Test fun fragtDenNaechstenRechner() {
        val h = holer()
        for (i in 0L..5L) h.takt(listOf(b, a), i)
        assertEquals("10.0.0.2 app", log.first())
        assertNotNull(h.bereit)
    }

    @Test fun falschesWirdVerworfen() {
        fun lauf() = holer().also { h -> for (i in 0L..5L) h.takt(listOf(a), i) }
        summe = "00".repeat(32)
        assertNull("Prüfsumme", lauf().bereit)
        summe = sha256(paket)
        echt = false
        assertNull("Unterschrift", lauf().bereit)
        echt = true
        version = "27.0101.900"
        log.clear()
        assertNull("nicht neuer", lauf().bereit)
        assertEquals(1, log.size)
        assertEquals(0, ordner.root.list()!!.size)
    }

    @Test fun nachDemUpdateRaeumtEsAuf() {
        File(ordner.root, "27.0101.900.apk").writeText("installiert")
        File(ordner.root, "teil").writeText("halb")
        assertNull(holer().bereit)
        assertEquals(0, ordner.root.list()!!.size)
    }
}
