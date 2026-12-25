import XCTest
@testable import Digi

final class KernTests: XCTestCase {
    func testAdressen() {
        let gut: [(String, Adresse)] = [
            ("192.168.1.20", Adresse(host: "192.168.1.20", port: 8190)),
            (" 192.168.1.20:8192 ", Adresse(host: "192.168.1.20", port: 8192)),
            ("https://192.168.1.20:8190/digi", Adresse(host: "192.168.1.20", port: 8190)),
            ("HTTPS://10.0.0.2:8191/", Adresse(host: "10.0.0.2", port: 8191)),
        ]
        for (ein, aus) in gut { XCTAssertEqual(Adresse.lies(ein), aus, ein) }
        let schlecht = [
            "", "   ", "https://www.example.org/digi", "example.org", "http://192.168.1.20:8090/digi", "https://192.168.1.20:8190/verwaltung/digis",
            "192.168.1.300", "https://1234:8190", "https://192.168.1.20@boese.example:80/digi", "https://192.168.1.20@10.0.0.1/digi",
            "192.168.1.20:99999", "192.168.1.20:0", "WIFI:S:Halle;T:WPA;P:geheim;;", "javascript:alert(1)", "192.168.1.20:abc", "turnier-pc.local",
        ]
        for ein in schlecht { XCTAssertNil(Adresse.lies(ein), ein) }
    }

    func testRechner() throws {
        let k = String(repeating: "ab", count: 32)
        let r = try XCTUnwrap(Rechner.lies(k, 8190, "10.0.0.2"))
        XCTAssertEqual(r.seite(7, "ABC"), "https://10.0.0.2:8190/digi?app=7#s=ABC")
        XCTAssertEqual(r.seite(7, nil), "https://10.0.0.2:8190/digi?app=7")
        XCTAssertTrue(r.gehoertDazu("https://10.0.0.2:8190/digi?app=7"))
        XCTAssertFalse(r.gehoertDazu("https://10.0.0.2:81901/digi"))
        XCTAssertFalse(r.gehoertDazu("https://10.0.0.2:8190.example.org/"))
        XCTAssertFalse(r.gehoertDazu("http://10.0.0.2:8190/digi"))
        XCTAssertEqual(Rechner.ausText(r.alsText), r)
        XCTAssertNil(Rechner.ausText("kaputt"))
        XCTAssertNil(Rechner.lies(k.uppercased(), 8190, "10.0.0.2"))
        XCTAssertNil(Rechner.lies(k, 0, "10.0.0.2"))
        XCTAssertNil(Rechner.lies(k, 8190, "boese.example"))
    }

    func testKennung() {
        XCTAssertEqual(digiId("geheimnis-eins-123"), "TEAG")
        XCTAssertEqual(digiId("geheimnis-zwei-456"), "KVPU")
        XCTAssertEqual(Einstellungen.geheimnis(), Einstellungen.geheimnis())
    }

    func testBremse() {
        var b = Versuchsbremse()
        for _ in 0..<4 { b.falsch(0) }
        XCTAssertEqual(b.wartezeit(0), 0)
        b.falsch(1)
        XCTAssertEqual(b.wartezeit(1), 30)
        XCTAssertEqual(b.wartezeit(30.5), 1)
        XCTAssertEqual(b.wartezeit(31), 0)
        b.falsch(40)
        XCTAssertEqual(b.wartezeit(40), 30)
        b.richtig()
        XCTAssertEqual(b.wartezeit(40), 0)
    }

    func testGeste() {
        var g = Eckgeste()
        for i in 0..<4 { XCTAssertFalse(g.tipp(inEcke: true, Double(i) * 0.2)) }
        XCTAssertTrue(g.tipp(inEcke: true, 0.8))
        for i in 0..<4 { _ = g.tipp(inEcke: true, 10 + Double(i) * 0.1) }
        XCTAssertFalse(g.tipp(inEcke: false, 10.5))
        XCTAssertFalse(g.tipp(inEcke: true, 10.6))
        var h = Eckgeste()
        for i in 0..<10 { XCTAssertFalse(h.tipp(inEcke: true, Double(i))) }
    }
}
