package de.tanzturnier.digi

import org.junit.Assert.*
import org.junit.Test

class KernTest {
    @Test fun adressen() {
        val gut = mapOf(
            "http://192.168.178.23:8090/digi#t=K7Q2M9X4P8R3" to Adresse("http://192.168.178.23:8090", "K7Q2M9X4P8R3"),
            "http://192.168.1.20:8090/digi" to Adresse("http://192.168.1.20:8090"),
            " 192.168.1.20:8090 " to Adresse("http://192.168.1.20:8090"),
            "192.168.1.20" to Adresse("http://192.168.1.20"),
            "HTTP://10.0.0.2:8091/" to Adresse("http://10.0.0.2:8091"),
            "turnier-pc.local:8090" to Adresse("http://turnier-pc.local:8090"),
            "localhost:8090" to Adresse("http://localhost:8090"),
        )
        for ((ein, aus) in gut) assertEquals(ein, aus, Adresse.lies(ein))
        val schlecht = listOf(
            "", "   ", "https://www.example.org/digi", "example.org", "ftp://192.168.1.20/digi", "http://192.168.1.20:8090/verwaltung/digis",
            "http://192.168.1.300:8090", "http://1234:8090", "http://192.168.1.20@boese.example:80/digi", "http://192.168.1.20@10.0.0.1/digi",
            "192.168.1.20:99999", "WIFI:S:Halle;T:WPA;P:geheim;;", "javascript:alert(1)", "192.168.1.20:abc",
        )
        for (ein in schlecht) assertNull(ein, Adresse.lies(ein))
    }

    @Test fun seiteUndZugehoerigkeit() {
        val a = Adresse("http://10.0.0.2:8090", "ABC")
        assertEquals("http://10.0.0.2:8090/digi?app=7#t=ABC", a.seite(7))
        assertEquals("http://10.0.0.2:8090/digi?app=7", Adresse(a.ursprung).seite(7))
        assertTrue(a.gehoertDazu("http://10.0.0.2:8090/digi?app=7"))
        assertFalse(a.gehoertDazu("http://10.0.0.2:80901/digi"))
        assertFalse(a.gehoertDazu("http://10.0.0.2:8090.example.org/"))
    }

    @Test fun pin() {
        for (p in listOf("1234", "12345678")) assertTrue(Pin.formGueltig(p))
        for (p in listOf("", "123", "123456789", "12a4", "١٢٣٤")) assertFalse(p, Pin.formGueltig(p))
        val salz = ByteArray(16) { 1 }
        assertTrue(Pin.gleich(Pin.streuwert("4711", salz), Pin.streuwert("4711", salz)))
        assertFalse(Pin.gleich(Pin.streuwert("4711", salz), Pin.streuwert("4712", salz)))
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
