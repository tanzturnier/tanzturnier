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
        XCTAssertEqual(r.ursprung, "https://10.0.0.2:8190")
        XCTAssertEqual(Rechner.ausText(r.alsText), r)
        XCTAssertNil(Rechner.ausText("kaputt"))
        XCTAssertNil(Rechner.lies(k.uppercased(), 8190, "10.0.0.2"))
        XCTAssertNil(Rechner.lies(k, 0, "10.0.0.2"))
        XCTAssertNil(Rechner.lies(k, 8190, "boese.example"))
    }

    func testKennung() {
        XCTAssertEqual(digiId("geheimnis-eins-123"), "TEAG")
        XCTAssertEqual(digiId("geheimnis-zwei-456"), "KVPU")
        XCTAssertEqual(geraetename("geheimnis-eins-123", String(repeating: "ab", count: 32)), "TEAG-ac60e4fea499f74e") // wie digiKennung am Turnierrechner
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

    func testHttp() throws {
        let r = try XCTUnwrap(Rechner.lies(String(repeating: "ab", count: 32), 8190, "10.0.0.2"))
        XCTAssertEqual(String(decoding: Http.anfrage("GET", "auftrag?akku=80&laedt=0", r, nil, "s1"), as: UTF8.self),
                       "GET /api/digi/v1/auftrag?akku=80&laedt=0 HTTP/1.1\r\nHost: 10.0.0.2:8190\r\nAccept: application/json\r\nAuthorization: Bearer s1\r\n\r\n")
        XCTAssertTrue(String(decoding: Http.anfrage("POST", "anmelden", r, ["name": "Jürgen"], nil), as: UTF8.self).hasSuffix("Content-Length: 18\r\n\r\n{\"name\":\"Jürgen\"}"))

        func lies(_ t: String, _ zuEnde: Bool = false) -> Http.Ergebnis? { Http.lies(Data(t.utf8), zuEnde: zuEnde) }
        let voll = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\ncontent-length: 7\r\n\r\n{\"a\":1}"
        for n in 0..<voll.count { XCTAssertNil(lies(String(voll.prefix(n))), "\(n)") } // in Stücken angekommen
        XCTAssertEqual(zahl(lies(voll)?.antwort.json["a"]), 1)
        XCTAssertEqual(lies(voll)?.bleibtOffen, true)
        XCTAssertEqual(lies(String(voll.dropLast()), true)?.antwort.status, 0) // abgerissen: keine Antwort, nicht etwa eine leere
        XCTAssertEqual(lies(voll.replacingOccurrences(of: "Content-Type", with: "Connection: close\r\nContent-Type"))?.bleibtOffen, false)
        XCTAssertEqual(lies("HTTP/1.1 401 Unauthorized\r\nContent-Length: 23\r\n\r\n{\"fehler\":\"verdraengt\"}")?.antwort.fehler, "verdraengt")
        XCTAssertEqual(lies("HTTP/1.1 302 Found\r\nLocation: http://x/\r\nContent-Length: 0\r\n\r\n")?.antwort.status, 302) // Umleitungen folgt niemand
        XCTAssertNil(lies("HTTP/1.1 200 OK\r\n\r\n{}"))
        XCTAssertEqual(lies("HTTP/1.1 200 OK\r\n\r\n{}", true)?.antwort.status, 200)
        XCTAssertEqual(lies("SSH-2.0-x\r\n\r\n")?.antwort.status, 0)
    }
}
