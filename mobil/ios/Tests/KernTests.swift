import XCTest
@testable import Digi

final class KernTests: XCTestCase {
    func testAdressen() {
        let gut: [(String, Adresse)] = [
            ("http://192.168.178.23:8090/digi#t=K7Q2M9X4P8R3", Adresse(ursprung: "http://192.168.178.23:8090", marke: "K7Q2M9X4P8R3")),
            ("http://192.168.1.20:8090/digi", Adresse(ursprung: "http://192.168.1.20:8090")),
            (" 192.168.1.20:8090 ", Adresse(ursprung: "http://192.168.1.20:8090")),
            ("192.168.1.20", Adresse(ursprung: "http://192.168.1.20")),
            ("HTTP://10.0.0.2:8091/", Adresse(ursprung: "http://10.0.0.2:8091")),
            ("turnier-pc.local:8090", Adresse(ursprung: "http://turnier-pc.local:8090")),
            ("localhost:8090", Adresse(ursprung: "http://localhost:8090")),
        ]
        for (ein, aus) in gut { XCTAssertEqual(Adresse.lies(ein), aus, ein) }
        let schlecht = [
            "", "   ", "https://www.example.org/digi", "example.org", "ftp://192.168.1.20/digi", "http://192.168.1.20:8090/verwaltung/digis",
            "http://192.168.1.300:8090", "http://1234:8090", "http://192.168.1.20@boese.example:80/digi", "http://192.168.1.20@10.0.0.1/digi",
            "192.168.1.20:99999", "WIFI:S:Halle;T:WPA;P:geheim;;", "javascript:alert(1)", "192.168.1.20:abc",
        ]
        for ein in schlecht { XCTAssertNil(Adresse.lies(ein), ein) }
    }

    func testSeiteUndZugehoerigkeit() {
        let a = Adresse(ursprung: "http://10.0.0.2:8090", marke: "ABC")
        XCTAssertEqual(a.seite(7), "http://10.0.0.2:8090/digi?app=7#t=ABC")
        XCTAssertEqual(Adresse(ursprung: a.ursprung).seite(7), "http://10.0.0.2:8090/digi?app=7")
        XCTAssertTrue(a.gehoertDazu("http://10.0.0.2:8090/digi?app=7"))
        XCTAssertFalse(a.gehoertDazu("http://10.0.0.2:80901/digi"))
        XCTAssertFalse(a.gehoertDazu("http://10.0.0.2:8090.example.org/"))
    }

    func testPin() {
        for p in ["1234", "12345678"] { XCTAssertTrue(Pin.formGueltig(p)) }
        for p in ["", "123", "123456789", "12a4", "١٢٣٤"] { XCTAssertFalse(Pin.formGueltig(p), p) }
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
