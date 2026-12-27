import XCTest
@testable import Digi

private final class Zettel: Umgebung {
    var log: [String] = []
    var post: [(an: String, n: Nachricht)] = []
    var besitzer: Besitzer?
    var geloest: Set<String> = []
    var wertung: Rechner?
    var pin: PinErgebnis?
    func verbinde(_ r: Rechner) { log.append("verbinde \(r.adresse)") }
    func trenne(_ r: Rechner) { log.append("trenne \(r.adresse)") }
    func sende(_ r: Rechner, _ n: Nachricht) { post.append((r.adresse, n)) }
    func geraet() -> Nachricht { ["akku": 80] }
    func merkeBindung(_ b: Besitzer?, _ geloest: Set<String>) { besitzer = b; self.geloest = geloest }
    func merkeName(_ name: String) { log.append("name \(name)") }
    func merkeWertung(_ r: Rechner?) { wertung = r }
    func oeffneWertung(_ r: Rechner, _ schein: String?) { log.append("seite \(r.adresse) \(schein ?? "-")") }
    func zeigeStart() {}
    func holeAuftrag() { log.append("auftrag") }
    func pinErgebnis(_ e: PinErgebnis) { pin = e }
    func an(_ r: Rechner, _ art: String) -> [Nachricht] { post.filter { $0.an == r.adresse && $0.n["art"] as? String == art }.map(\.n) }
    func nr(_ r: Rechner, _ art: String = "pin") -> Int { an(r, art).last?["nr"] as? Int ?? -1 }
}

/// Gegenstück: mobil/android/…/ZentraleTest.kt, gleiche Fälle.
final class ZentraleTests: XCTestCase {
    private let a = Rechner.lies(String(repeating: "a", count: 64), 8190, "10.0.0.1")!
    private let b = Rechner.lies(String(repeating: "b", count: 64), 8190, "10.0.0.2")!
    private var u = Zettel()

    override func setUp() { u = Zettel() }

    private func zentrale(besitzer: Besitzer? = nil, laufend: Rechner? = nil) -> Zentrale {
        Zentrale(u, geheimnis: "geheimnis-eins-123", name: "", besitzer: besitzer, geloest: [], laufend: laufend, jetzt: 0)
    }

    private func da(_ z: Zentrale, _ r: Rechner, _ name: String) { da(z, r, name, turnier: "T \(name)") }
    private func da(_ z: Zentrale, _ r: Rechner, _ name: String, turnier: String?) {
        z.gefunden(r, 0)
        z.offen(r, 0)
        z.nachricht(r, ["art": "hallo", "rechner": name], 0)
        z.nachricht(r, stand(turnier), 0)
    }

    private func stand(_ turnier: String?, wr: String? = nil, bereit: Bool = false, freigaben: String = "", name: String = "") -> Nachricht {
        ["art": "stand", "turniere": turnier.map { [["name": $0, "flaeche": ""]] } ?? [], "wr": wr.map { ["kennung": $0, "name": "Muster"] as Any } ?? NSNull(),
         "bereit": bereit, "freigaben": freigaben, "name": name]
    }

    private func treffer(_ nr: Int, _ schein: String) -> Nachricht {
        ["art": "pin", "nr": nr, "gefunden": true, "schein": schein, "turniere": ["T"]]
    }
    private func fehlt(_ nr: Int, sekunden: Int = 0) -> Nachricht { ["art": "pin", "nr": nr, "gefunden": false, "sekunden": sekunden] }
    private func puls(_ fest: Bool) -> Nachricht { ["art": "puls", "fest": fest] }

    func testZeigtNurFreigegebenesAllerRechner() {
        let z = zentrale()
        da(z, a, "Saal 1")
        da(z, b, "Saal 2", turnier: nil)
        XCTAssertEqual(z.startbild(0).turniere, [Turnier(name: "T Saal 1", flaeche: "", rechner: "Saal 1")])
        XCTAssertEqual(z.startbild(0).rechner, ["Saal 1", "Saal 2"])
        z.nachricht(b, stand("X"), 0)
        XCTAssertEqual(z.startbild(0).turniere.count, 2)
        XCTAssertEqual(u.an(a, "hallo").count, 1)
        XCTAssertEqual(u.an(a, "hallo").first?["zustand"] as? String, "start")
        XCTAssertEqual(u.an(a, "hallo").first?["geraet"] as? String, "2b313fcbd2e56902333288556371e8a00064ff952019446e84439f35d7d25b09", "je Rechner eine andere Kennung")
        XCTAssertEqual(u.an(b, "hallo").first?["geraet"] as? String, "9d55be0b4f3f242a66de9528a376768cf78f89377cb7586e1501ee35507c74bf")
        XCTAssertFalse(u.post.contains { "\($0.n)".contains("geheimnis-eins-123") }, "das Geheimnis bleibt im Gerät")
        XCTAssertFalse(u.an(a, "stand").contains { $0["geraet"] != nil }, "nur im Hallo")
    }

    func testGetrenntErstNachFuenfSekunden() {
        let z = zentrale()
        da(z, a, "Saal 1")
        z.takt(5)
        XCTAssertTrue(z.verbunden)
        XCTAssertEqual(u.an(a, "puls").count, 1)
        z.takt(5.001)
        XCTAssertFalse(z.verbunden)
        XCTAssertTrue(z.startbild(5.001).turniere.isEmpty)
        u.log = []
        z.takt(7)
        XCTAssertEqual(u.log, [])
        z.takt(7.002)
        XCTAssertEqual(u.log, ["verbinde 10.0.0.1"])
    }

    func testZweiteAdresseDesselbenRechners() {
        let z = zentrale()
        z.gefunden(a, 0)
        z.gefunden(Rechner.lies(a.k, a.p, "10.9.9.9")!, 0)
        XCTAssertEqual(u.log, ["verbinde 10.0.0.1"], "nur eine Verbindung je Rechner")
        z.getrennt(a, 0.1)
        z.takt(2.2)
        XCTAssertEqual(u.log.last, "verbinde 10.9.9.9")
    }

    func testVerschwundenBleibtBisZurTrennung() {
        let z = zentrale()
        da(z, a, "Saal 1")
        z.verschwunden(a)
        XCTAssertTrue(z.verbunden)
        z.getrennt(a, 0.01)
        u.log = []
        z.takt(60)
        XCTAssertEqual(u.log, [], "vergessen")
    }

    func testPinFindetDenZustaendigen() {
        let z = zentrale()
        da(z, a, "Saal 1"); da(z, b, "Saal 2")
        z.pin("4711", 0)
        XCTAssertEqual(u.an(b, "pin").first?["pin"] as? String, "4711")
        z.nachricht(a, fehlt(u.nr(a)), 0)
        XCTAssertNil(z.wertung)
        z.nachricht(b, treffer(u.nr(b), "S2"), 0)
        XCTAssertEqual(z.wertung, b)
        XCTAssertEqual(u.wertung, b)
        XCTAssertTrue(u.log.contains("seite 10.0.0.2 S2"))
        XCTAssertEqual(u.an(a, "tschuess").first?["bei"] as? String, "Saal 2")
        XCTAssertTrue(u.log.contains("trenne 10.0.0.1"))
        XCTAssertEqual(u.an(b, "stand").last?["zustand"] as? String, "wertung")
        // Während der Wertung nur dieser eine Rechner.
        u.log = []
        z.gefunden(a, 9)
        XCTAssertEqual(u.log, [])
        z.zurueck(9)
        XCTAssertEqual(u.log, ["verbinde 10.0.0.1"])
        XCTAssertEqual(u.an(b, "stand").last?["zustand"] as? String, "start")
        XCTAssertNil(u.wertung)
    }

    func testPinMehrfachFalschGesperrtStumm() {
        let z = zentrale()
        z.pin("1", 0)
        XCTAssertEqual(u.pin, .niemand)
        da(z, a, "Saal 1"); da(z, b, "Saal 2")
        z.pin("1", 0)
        z.nachricht(a, treffer(u.nr(a), "S1"), 0)
        z.nachricht(b, treffer(u.nr(b), "S2"), 0)
        guard case .mehrere(let t)? = u.pin else { return XCTFail("Auswahl fehlt") }
        XCTAssertEqual(t.map(\.schein), ["S1", "S2"])
        XCTAssertNil(z.wertung, "erst auswählen")

        z.pin("2", 0)
        z.nachricht(a, treffer(1, "alt"), 0) // Antwort auf eine frühere Frage zählt nicht
        z.nachricht(a, fehlt(u.nr(a)), 0)
        z.nachricht(b, fehlt(u.nr(b)), 0)
        XCTAssertEqual(u.pin, .falsch)

        z.pin("3", 0)
        z.nachricht(a, fehlt(u.nr(a), sekunden: 12), 0)
        z.nachricht(b, fehlt(u.nr(b)), 0)
        XCTAssertEqual(u.pin, .warten(12))

        z.pin("4", 0)
        z.nachricht(a, treffer(u.nr(a), "S4"), 0)
        XCTAssertNil(z.wertung, "wartet noch auf Saal 2")
        z.takt(3)
        XCTAssertEqual(z.wertung, a)
    }

    func testErsterBehaeltDasDigi() {
        let z = zentrale()
        da(z, a, "Saal 1"); da(z, b, "Saal 2")
        z.nachricht(a, puls(true), 0)
        z.nachricht(b, puls(true), 0)
        XCTAssertEqual(z.startbild(0).fest, "Saal 1")
        XCTAssertEqual(z.startbild(0).turniere.map(\.name), ["T Saal 1"])
        XCTAssertEqual(u.an(b, "stand").last?["fest"] as? [String: String], ["kennung": a.k, "rechner": "Saal 1"], "der zweite erfährt, wem es gehört")
        z.pin("1", 0)
        XCTAssertTrue(u.an(b, "pin").isEmpty, "fragt nur den Besitzer")
        z.nachricht(a, puls(false), 0)
        XCTAssertNil(z.startbild(0).fest)
        XCTAssertNil(u.besitzer)
    }

    func testBindungNachEinerMinuteFreiUndWiederDa() {
        var x = Bindung(Besitzer(rechner: a, name: "Saal 1"), [], 0)
        XCTAssertTrue(x.gilt(60))
        XCTAssertFalse(x.gilt(60.001))
        XCTAssertFalse(x.puls(a, "Saal 1", true, 90))
        XCTAssertTrue(x.gilt(90), "wieder da")
        _ = x.puls(b, "Saal 2", true, 120)
        XCTAssertEqual(x.besitzer?.rechner, a)
        _ = x.puls(b, "Saal 2", true, 150.001)
        XCTAssertEqual(x.besitzer?.rechner, b, "frei, der nächste bekommt es")
        _ = x.puls(a, "Saal 1", true, 150.002)
        XCTAssertEqual(x.besitzer?.rechner, b)
    }

    func testBindungNachPortwechsel() {
        let neu = Rechner.lies(a.k, 8192, a.adresse)!
        var x = Bindung(Besitzer(rechner: a, name: "Saal 1"), [], 0)
        _ = x.puls(neu, "Saal 1", true, 1)
        XCTAssertEqual(x.besitzer?.rechner, a, "zweites Programm auf demselben Rechner")
        _ = x.puls(neu, "Saal 1", true, 5.001)
        XCTAssertEqual(x.besitzer?.rechner, neu)
    }

    func testAmDigiGeloest() {
        let z = zentrale(besitzer: Besitzer(rechner: a, name: "Saal 1"))
        z.loeseBindung(0) // Rechner gerade nicht da
        XCTAssertEqual(u.geloest, [a.schluessel])
        da(z, a, "Saal 1")
        z.nachricht(a, puls(true), 0)
        XCTAssertNil(z.startbild(0).fest)
        XCTAssertEqual(u.an(a, "loesen").count, 1)
        z.nachricht(a, puls(false), 0)
        XCTAssertTrue(u.geloest.isEmpty)
        z.nachricht(a, puls(true), 0)
        XCTAssertEqual(z.startbild(0).fest, "Saal 1", "neu gebunden")
    }

    func testFesterWertungsrichterOhnePin() {
        let z = zentrale()
        da(z, a, "Saal 1")
        z.nachricht(a, puls(true), 0)
        z.nachricht(a, stand("T", wr: "A"), 0)
        XCTAssertEqual(z.startbild(0).wr, "A – Muster")
        XCTAssertTrue(u.an(a, "werten").isEmpty)
        z.nachricht(a, stand("T", wr: "A", bereit: true), 0)
        z.nachricht(a, fehlt(u.nr(a, "werten")), 0)
        XCTAssertNil(u.pin, "kein Fehlertext für etwas, das niemand eingegeben hat")
        z.takt(1)
        XCTAssertEqual(u.an(a, "werten").count, 1, "nicht im Sekundentakt")
        z.nachricht(a, puls(true), 5)
        z.takt(5)
        z.nachricht(a, treffer(u.nr(a, "werten"), "W"), 5)
        XCTAssertTrue(u.log.contains("seite 10.0.0.1 W"))
    }

    func testLaufendeWertungNachNeustart() {
        let z = zentrale(laufend: a)
        z.takt(0)
        z.gefunden(b, 0)
        XCTAssertEqual(u.log, ["verbinde 10.0.0.1"])
        z.offen(a, 0)
        XCTAssertEqual(u.an(a, "hallo").first?["zustand"] as? String, "wertung", "nie „start“, solange die Seite offen ist")
        z.nachricht(a, stand("T", freigaben: "1+"), 0)
        z.nachricht(a, stand("T", freigaben: "1+ 2+"), 0)
        XCTAssertEqual(u.log.filter { $0 == "auftrag" }.count, 2)
    }

    func testNameVomRechner() {
        let z = zentrale()
        da(z, a, "Saal 1"); da(z, b, "Saal 2")
        z.nachricht(a, stand(nil, name: "Tablet 3"), 0)
        XCTAssertEqual(z.name, "Tablet 3")
        XCTAssertEqual(u.an(b, "stand").last?["name"] as? String, "Tablet 3")
    }

    func testProtokollGehtAnJedenRechnerEinmal() {
        let p = Geraeteprotokoll(100, ["alt"])
        let z = Zentrale(u, geheimnis: "geheimnis-eins-123", name: "", besitzer: nil, geloest: [], laufend: nil, jetzt: 0, protokoll: p)
        da(z, a, "Saal 1")
        z.takt(1)
        XCTAssertEqual(u.an(a, "protokoll").first?["ab"] as? Int, 100)
        XCTAssertEqual(u.an(a, "protokoll").first?["zeilen"] as? [String], ["alt", "Verbunden mit 10.0.0.1"])
        z.nachricht(a, ["art": "puls", "fest": false], 2)
        z.takt(2)
        XCTAssertEqual(u.an(a, "protokoll").count, 1, "erst auf die Quittung warten")
        z.nachricht(a, ["art": "protokoll", "bis": 101], 2)
        z.takt(3)
        XCTAssertEqual(u.an(a, "protokoll").count, 1, "nichts Neues")
        XCTAssertEqual(p.ungesendet(), [])
        z.pin("4711", 3)
        z.nachricht(a, fehlt(u.nr(a)), 3)
        z.takt(4)
        XCTAssertEqual(u.an(a, "protokoll").last?["zeilen"] as? [String], ["Anmeldung gescheitert: Falsch"])
    }

    func testFalscheQuittungSchadetNicht() {
        for bis in [Int.max, Int.min] {
            let p = Geraeteprotokoll(100, ["alt"])
            let z = Zentrale(u, geheimnis: "geheimnis-eins-123", name: "", besitzer: nil, geloest: [], laufend: nil, jetzt: 0, protokoll: p)
            da(z, a, "Saal 1")
            z.nachricht(a, ["art": "protokoll", "bis": bis], 1)
            p.vermerke("neu")
            z.takt(1.5)
            XCTAssertEqual(p.ungesendet().last, "neu")
        }
    }

    func testProtokollBleibtKlein() {
        let p = Geraeteprotokoll(1)
        for i in 0..<1000 { p.vermerke("Zeile \(i) " + String(repeating: "x", count: 400)) }
        XCTAssertEqual(p.ungesendet().count, Geraeteprotokoll.zeilen)
        let teil = p.nach(0)
        XCTAssertEqual(teil?.ab, 701)
        XCTAssertTrue(teil.map { !$0.zeilen.isEmpty && $0.zeilen.joined().count <= Geraeteprotokoll.zeichen } ?? false)
        XCTAssertNil(p.nach(1000))
    }
}
