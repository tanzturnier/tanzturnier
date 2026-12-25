package de.tanzturnier.digi

import org.junit.Assert.*
import org.junit.Test

class KernTest {
    @Test fun adressen() {
        val gut = mapOf(
            "192.168.1.20" to Adresse("192.168.1.20", 8190),
            " 192.168.1.20:8192 " to Adresse("192.168.1.20", 8192),
            "https://192.168.1.20:8190/digi" to Adresse("192.168.1.20", 8190),
            "HTTPS://10.0.0.2:8191/" to Adresse("10.0.0.2", 8191),
        )
        for ((ein, aus) in gut) assertEquals(ein, aus, Adresse.lies(ein))
        val schlecht = listOf(
            "", "   ", "https://www.example.org/digi", "example.org", "http://192.168.1.20:8090/digi", "https://192.168.1.20:8190/verwaltung/digis",
            "192.168.1.300", "https://1234:8190", "https://192.168.1.20@boese.example:80/digi", "https://192.168.1.20@10.0.0.1/digi",
            "192.168.1.20:99999", "192.168.1.20:0", "WIFI:S:Halle;T:WPA;P:geheim;;", "javascript:alert(1)", "192.168.1.20:abc", "turnier-pc.local",
        )
        for (ein in schlecht) assertNull(ein, Adresse.lies(ein))
    }

    @Test fun rechner() {
        val k = "ab".repeat(32)
        val r = Rechner.lies(k, 8190, "10.0.0.2")!!
        assertEquals("https://10.0.0.2:8190/digi?app=7#s=ABC", r.seite(7, "ABC"))
        assertEquals("https://10.0.0.2:8190/digi?app=7", r.seite(7, null))
        assertTrue(r.gehoertDazu("https://10.0.0.2:8190/digi?app=7"))
        assertFalse(r.gehoertDazu("https://10.0.0.2:81901/digi"))
        assertFalse(r.gehoertDazu("https://10.0.0.2:8190.example.org/"))
        assertFalse(r.gehoertDazu("http://10.0.0.2:8190/digi"))
        assertEquals(r, Rechner.ausText(r.alsText()))
        assertNull(Rechner.ausText("kaputt"))
        assertNull(Rechner.lies(k.uppercase(), 8190, "10.0.0.2"))
        assertNull(Rechner.lies(k, 0, "10.0.0.2"))
        assertNull(Rechner.lies(k, 8190, "boese.example"))
    }

    @Test fun kennung() {
        assertEquals("TEAG", digiId("geheimnis-eins-123"))
        assertEquals("KVPU", digiId("geheimnis-zwei-456"))
    }

    @Test fun signal() {
        assertEquals(listOf(-1, 0, 0, 50, 90, 100, -1), listOf(-127, -110, -100, -75, -56, -40, 0).map { signalProzent(it) })
    }

    @Test fun bremse() {
        val b = Versuchsbremse()
        repeat(4) { b.falsch(0) }
        assertEquals(0, b.wartezeit(0))
        b.falsch(1_000)
        assertEquals(30, b.wartezeit(1_000))
        assertEquals(1, b.wartezeit(30_999))
        assertEquals(0, b.wartezeit(31_000))
        b.falsch(40_000)
        assertEquals(30, b.wartezeit(40_000))
        b.richtig()
        assertEquals(0, b.wartezeit(40_000))
    }

    @Test fun geste() {
        val g = Eckgeste()
        for (i in 0 until 4) assertFalse(g.tipp(true, i * 200L))
        assertTrue(g.tipp(true, 800))
        // Daneben getippt: von vorn
        for (i in 0 until 4) g.tipp(true, 10_000 + i * 100L)
        assertFalse(g.tipp(false, 10_500))
        assertFalse(g.tipp(true, 10_600))
        // Zu langsam: zählt nicht zusammen
        val h = Eckgeste()
        for (i in 0 until 10) assertFalse(h.tipp(true, i * 1_000L))
    }
}
