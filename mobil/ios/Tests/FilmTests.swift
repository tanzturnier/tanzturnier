import CoreImage
import CryptoKit
import XCTest
@testable import Digi

private func gemeinsam(_ datei: String) -> Nachricht {
    var u = URL(fileURLWithPath: #filePath)
    for _ in 0..<4 { u.deleteLastPathComponent() }
    return json(try! Data(contentsOf: u.appendingPathComponent("tests/\(datei)")))
}
private func json(_ d: Data) -> Nachricht { try! JSONSerialization.jsonObject(with: d) as! Nachricht }
private func text(_ x: Any?) -> String { String(data: try! JSONSerialization.data(withJSONObject: [x ?? NSNull()], options: .sortedKeys), encoding: .utf8)! }
private func sha(_ x: String) -> Data { Data(SHA256.hash(data: Data(x.utf8))) }
private func entpacke(_ p: Data) -> Data { try! (Data(p.dropFirst(2).dropLast(4)) as NSData).decompressed(using: .zlib) as Data }
private func adler(_ x: Data) -> UInt32 {
    var a = 1, b = 0
    for y in x { a = (a + Int(y)) % 65521; b = (b + a) % 65521 }
    return UInt32(b * 65536 + a)
}
private let erika: Nachricht = ["id": 4, "kennung": "A", "name": "Erika Muster", "sprache": "de"]
private let rundendaten = karte(gemeinsam("digi-ablauf.json")["runden"])!

/// Rückmeldung 2027-01-01: Eingaben eines Digis ohne Netz waren auf dem Ersatzgerät nicht zu bekommen.
/// Seither zeigt das alte Digi sie als QR-Film. Gegenstück: mobil/android/…/FilmTest.kt.
final class FilmTests: XCTestCase {
    private let ordner = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent(UUID().uuidString)
    override func tearDown() { try? FileManager.default.removeItem(at: ordner) }
    private func neueAblage() -> Dateiablage { Dateiablage(ordner.appendingPathComponent(UUID().uuidString)) }
    private let datei = gemeinsam("digi-film.json")
    private var bilder: [String] { liste(datei["bilder"]).map { wort($0) } }
    private func roh(_ k: String) -> Data { Film.ausBase64(wort(datei[k]))! }
    private func runde(_ k: String, _ bogen: Any? = nil, _ mehr: Nachricht = [:]) -> Runde {
        Runde(karte(rundendaten[k])!.merging(["bogen": bogen ?? NSNull()]) { $1 }.merging(mehr) { $1 })
    }
    private func bogen(_ werte: [[Int]], _ werte2: [[Int]] = []) -> Bogen { Bogen(["werte": werte, "werte2": werte2]) }

    // MARK: Format
    func testVerschluesseltUndZerlegtWieVereinbart() throws {
        let hex = Array(wort(datei["nonce"]))
        let nonce = Data(stride(from: 0, to: hex.count, by: 2).map { UInt8(String(hex[$0...$0 + 1]), radix: 16)! })
        let film = try XCTUnwrap(Film.verschluessle(roh("gepackt"), wort(datei["sitzung"]), nonce))
        XCTAssertEqual(Film.base64(film), wort(datei["film"]))
        XCTAssertEqual(Film.bilder(film), bilder)
        XCTAssertNotEqual(Film.nonce(), Film.nonce(), "jedes Mal neu gewürfelt")
        XCTAssertEqual(Film.nonce().count, 12)
    }

    func testPacktMitKopfUndPruefsumme() throws {
        let inhalt = try XCTUnwrap(jsonDaten(karte(datei["inhalt"])!))
        let p = try XCTUnwrap(Film.packe(inhalt))
        XCTAssertEqual(Array(p.prefix(2)), [0x78, 0x9c], "zlib-Kopf")
        XCTAssertEqual(p.suffix(4).reduce(0) { $0 << 8 | UInt32($1) }, adler(inhalt))
        XCTAssertEqual(entpacke(p), inhalt)
        XCTAssertEqual(text(json(entpacke(roh("gepackt")))), text(datei["inhalt"]))
        XCTAssertEqual(roh("gepackt").suffix(4).reduce(0) { $0 << 8 | UInt32($1) }, adler(entpacke(roh("gepackt"))), "die eigene Rechnung stimmt mit zlib überein")
    }

    func testInhaltHinUndZurueckOhneMerkpunkte() throws {
        let b = bogen([[1, 0, 1], [0, 1, 1]])
        b.revision = 9; b.gesendet = 4; b.ausstehend = true; b.bestaetigt = true; b.verworfen = 2; b.fest = [3, 3]
        b.unterschrift = [[10, 20, 15, 15, 12, 30], [5, 5]]
        b.merk = ["0:11": 2]; b.kurz = "abc"; b.wdsf = 7
        func hinUndZurueck() throws -> (Nachricht, Bogen) {
            let n = try XCTUnwrap(karte(liste(json(jsonDaten(Film.inhalt("v", 4, [("k", b)]))!)["boegen"]).first))
            return (n, Film.bogen(n))
        }
        let (n, z) = try hinUndZurueck()
        XCTAssertEqual(Set(n.keys), ["freigabe", "werte", "werte2", "revision", "gesendet", "ausstehend", "bestaetigt", "verworfen", "fest", "striche"])
        XCTAssertEqual(text(n["striche"]), text([[10, 20, 5, -5, -3, 15], [5, 5]]))
        XCTAssertEqual(z.merk, [:])
        b.merk = [:]; b.kurz = ""; b.wdsf = nil
        XCTAssertEqual(text(z.alsJson), text(b.alsJson))
        b.lifts = [[12], []]; b.gebiete = ["TQ"]; b.punkte = [[1, 2, 3]]
        XCTAssertEqual(text(try hinUndZurueck().1.alsJson), text(b.alsJson))
    }

    // MARK: Sammler
    func testSammeltInJederReihenfolge() {
        let s = Filmsammler()
        for x in [bilder[2], "https://example.org", bilder[0], bilder[2], "TZF1:WBEc:0:4:AAAA", "TZF1:WBEc:5:4:AAAA", bilder[1] + "\n", bilder[3]] { XCTAssertNil(s.nimm(x)) }
        XCTAssertEqual([s.gelesen, s.gesamt], [3, 4], "eins fehlt noch")
        XCTAssertEqual(s.nimm(bilder[1]), wort(datei["film"]))
    }

    func testAndererFilmBeginntVonVorn() throws {
        let anderer = Film.bilder(try XCTUnwrap(Film.verschluessle(roh("gepackt"), "andere", Data(count: 12))))
        XCTAssertEqual(anderer.count, bilder.count)
        let s = Filmsammler()
        bilder.prefix(3).forEach { _ = s.nimm($0) }
        XCTAssertNil(s.nimm(anderer[3]), "gemischt wird nicht")
        XCTAssertEqual(s.gelesen, 1)
        bilder.prefix(3).forEach { XCTAssertNil(s.nimm($0)) }
        XCTAssertEqual(s.nimm(bilder[3]), wort(datei["film"]))
        XCTAssertNil(s.nimm("TZF1:WBEc:1:2:AAAA"), "gleiche Kennung, andere Anzahl: auch ein anderer Film")
        XCTAssertEqual([s.gelesen, s.gesamt], [1, 2])
    }

    func testVerfaelschtesBildFaelltAuf() {
        let s = Filmsammler()
        _ = s.nimm(bilder[0].dropLast() + (bilder[0].last == "A" ? "B" : "A"))
        for i in 1...3 { XCTAssertNil(s.nimm(bilder[i])) }
        XCTAssertEqual(s.gelesen, 0, "von vorn")
        bilder.prefix(3).forEach { _ = s.nimm($0) }
        XCTAssertEqual(s.nimm(bilder[3]), wort(datei["film"]))
    }

    // MARK: QR
    /// So gezeichnet, wie es auf dem Bildschirm steht, und mit dem Leser von Apple wieder gelesen.
    @MainActor func testJedesBildLaesstSichWiederLesen() throws {
        let leser = try XCTUnwrap(CIDetector(ofType: CIDetectorTypeQRCode, context: nil, options: [CIDetectorAccuracy: CIDetectorAccuracyHigh]))
        for x in bilder {
            let code = try XCTUnwrap(Qr.code(x))
            XCTAssertEqual(code.width, code.height)
            XCTAssertLessThanOrEqual(code.width, 57 + 2 * Qr.ruhezone, "höchstens Version 10")
            let v = Filmbild([x]) { _ in }
            v.overrideUserInterfaceStyle = .dark
            v.frame = CGRect(x: 0, y: 0, width: 350, height: 350)
            let bild = UIGraphicsImageRenderer(bounds: v.bounds).image { v.layer.render(in: $0.cgContext) }
            XCTAssertEqual(leser.features(in: CIImage(image: bild)!).compactMap { ($0 as? CIQRCodeFeature)?.messageString }, [x])
            var p = [UInt8](repeating: 0, count: code.width * code.width)
            CGContext(data: &p, width: code.width, height: code.width, bitsPerComponent: 8, bytesPerRow: code.width, space: CGColorSpaceCreateDeviceGray(), bitmapInfo: 0)!
                .draw(code, in: CGRect(x: 0, y: 0, width: code.width, height: code.width))
            let n = code.width, rand = Qr.ruhezone
            XCTAssertTrue((0..<rand).allSatisfy { i in (0..<n).allSatisfy { p[i * n + $0] > 200 && p[$0 * n + i] > 200 && p[(n - 1 - i) * n + $0] > 200 && p[$0 * n + n - 1 - i] > 200 } }, "Ruhezone")
            XCTAssertLessThan(p[rand * n + rand], 50, "gleich danach der Code")
        }
    }

    // MARK: Regeln
    func testUebernahme() throws {
        let faelle = liste(datei["uebernahme"]).compactMap { karte($0) }
        XCTAssertEqual(faelle.count, 10)
        for f in faelle {
            let name = wort(f["name"]), r = runde("k", f["stand"])
            let lokal = karte(f["lokal"]).map { Bogen($0) } ?? r.leererBogen()
            if karte(f["lokal"]) == nil { _ = lokal.gleicheAb(r) }
            lokal.merk = ["0:12": 1]
            let film = Film.bogen(try XCTUnwrap(karte(f["film"])))
            XCTAssertEqual(Regeln.filmstand(r, lokal, film).rawValue, wort(f["soll"]), name)
            guard let revision = zahl(f["revision"]) else { continue }
            Regeln.uebernimmFilm(r, lokal, film)
            XCTAssertEqual([lokal.revision, lokal.gesendet, lokal.verworfen], [revision, zahl(f["gesendet"]), zahl(karte(f["stand"])?["verworfen"]) ?? 0], name)
            XCTAssertEqual(text([lokal.werte, lokal.fest, lokal.ausstehend]), text([film.werte, film.fest, film.ausstehend]), name)
            XCTAssertEqual(lokal.merk, ["0:12": 1], name)
            if let u = f["unterschrift"] as? [Any] { XCTAssertEqual(text(lokal.unterschrift), text(u), name) }
            let vorher = text(lokal.alsJson)
            XCTAssertNil(lokal.gleicheAb(r), name)
            XCTAssertEqual(text(lokal.alsJson), vorher, "der nächste Abgleich nimmt nichts zurück: \(name)")
        }
        XCTAssertEqual(Regeln.filmstand(nil, nil, runde("k").leererBogen()), .passtNicht)
    }

    /// AJS: fest ist je Starter bestätigt; bei AJS 24 bleibt bis zum Absenden alles änderbar.
    func testBestaetigterStarterBeiAbsoluterWertung() {
        let ajs = karte(karte(rundendaten["a1"])!["ajs"])!
        func stand(_ mehr: Nachricht) -> Filmstand {
            let r = runde("a1", ["revision": 3, "werte": [[800, -1, -1]], "werte2": [[Int]](), "fest": [1, 0, 0], "abgesendet": false, "verworfen": 0, "eigen": false] as Nachricht, ["ajs": ajs.merging(mehr) { $1 }])
            XCTAssertTrue(r.bekannt)
            let lokal = r.leererBogen(), film = r.leererBogen()
            _ = lokal.gleicheAb(r)
            film.werte[0] = [700, 750, -1]; film.revision = 5; film.gesendet = 3
            return Regeln.filmstand(r, lokal, film)
        }
        XCTAssertEqual(stand([:]), .bestaetigt)
        XCTAssertEqual(stand(["verfahren": "ajs-skating@1", "skating": true]), .neu)
    }

    /// Ein bestätigter Tanz mit anderem „L“: Der Turnierrechner nähme ihn nicht an.
    func testBestaetigterTanzMitAnderemLift() {
        let r = runde("k", ["revision": 3, "werte": [[1, 0, 1], [0, 0, 0]], "fest": [3, 0], "lifts": [[12], [Int]()], "abgesendet": false, "verworfen": 0, "eigen": false] as Nachricht)
        let lokal = r.leererBogen()
        _ = lokal.gleicheAb(r)
        let film = bogen([[1, 0, 1], [0, 1, 0]])
        film.revision = 5; film.gesendet = 3; film.fest = [3, 0]
        XCTAssertEqual(Regeln.filmstand(r, lokal, film), .bestaetigt)
        film.lifts = [[12], []]
        XCTAssertEqual(Regeln.filmstand(r, lokal, film), .neu)
    }

    func testKlartextZumAbschreiben() {
        func zeilen(_ r: Runde, _ b: Bogen, _ komma: String = ",") -> [String] { Regeln.klartext(r, b, komma).map { $0.text } }
        let k = runde("k"), b = bogen([[1, 0, 1], [0, 0, 0]])
        b.lifts = [[12], []]
        XCTAssertEqual(zeilen(k, b), ["11, 13   L: 12", "–"])
        XCTAssertEqual(Regeln.klartext(k, k.leererBogen(), ",").map { $0.tanz.name }, ["Tango", "Quickstep"])
        XCTAssertEqual(zeilen(runde("p"), bogen([[2, 1, 0]])), ["1: 22   2: 21"])
        XCTAssertEqual(zeilen(runde("a1"), bogen([[875, 900, -1]])), ["31: 8,75   32: 9,00   33: –"])
        let ajs = karte(karte(rundendaten["a1"])!["ajs"])!
        let zwei = runde("a1", nil, ["ajs": ajs.merging(["verfahren": "ajs-skating@1", "skating": true, "werte": 2]) { $1 }])
        XCTAssertEqual(zeilen(zwei, bogen([[850, 900, -1]], [[700, -1, -1]]), "."), ["31: 8.5 / 7.0   32: 9.0 / –   33: – / –"])
    }

    // MARK: Ablauf mit nachgestelltem Turnierrechner
    private func digi(_ t: Turnierrechner, _ name: String, _ ablage: Dateiablage? = nil) -> Digi { Digi(t, name, ablage ?? neueAblage()) }
    private let a = [[1, 0, 1], [0, 0, 0]], b = [[1, 1, 0], [0, 0, 0]]
    /// Ein Digi, das ohne Netz weitergewertet hat.
    private func altes(_ t: Turnierrechner) -> Digi {
        let alt = digi(t, "alt").an()
        alt.netz = false
        alt.kreuze(11, 13)
        return alt
    }

    func testEntwurfKommtAufDasErsatzgeraetUndHinaus() {
        let t = Turnierrechner()
        let alt = digi(t, "alt").an()
        alt.kreuze(11)
        XCTAssertFalse(alt.w.kannFilmZeigen, "alles gesendet")
        XCTAssertEqual(alt.w.film(), [])
        alt.netz = false
        alt.kreuze(13)
        let film = alt.w.film()
        XCTAssertFalse(film.isEmpty)
        alt.spaeter()
        XCTAssertEqual(alt.w.film(), film, "wechselt beim Zeigen nicht")
        let neu = digi(t, "neu").an()
        neu.scanne(film)
        XCTAssertEqual(neu.meldung, ["filmFertig"])
        XCTAssertEqual(neu.bogen.werte, a)
        XCTAssertEqual(t.werte, a)
        XCTAssertFalse(neu.bogen.offen, "quittiert")
        XCTAssertEqual(neu.ablage.lies("r/4/bogen/v/k").map { Bogen($0).werte }, a, "gespeichert")
        neu.scanne(film)
        XCTAssertEqual(neu.meldung, ["filmGleich"], "noch einmal gescannt")
        alt.w.abmelden()
        XCTAssertFalse(alt.w.kannFilmZeigen, "bewusst abgemeldet")
    }

    func testAbgabeGehtMitUnterschriftOhneErneutesTippenHinaus() {
        let t = Turnierrechner(), alt = altes(t)
        alt.bestaetige()
        alt.kreuze(12, 13)
        alt.bestaetige()
        let strich = [[100, 100, 300, 120, 500, 90]]
        alt.w.unterschreibe(strich)
        alt.w.frageAbsenden()
        XCTAssertTrue(alt.bogen.ausstehend)
        let neu = digi(t, "neu").an()
        neu.scanne(alt.w.film())
        XCTAssertEqual(neu.meldung, ["filmFertig"])
        XCTAssertEqual(text(t.abgabe?["unterschrift"]), text(strich))
        XCTAssertEqual(t.werte, [[1, 0, 1], [0, 1, 1]])
        XCTAssertEqual(neu.w.ansicht, .abgesendet)
        XCTAssertTrue(neu.bogen.abgesendet)
        neu.scanne(alt.w.film())
        XCTAssertEqual(neu.meldung, ["filmAbgesendet"])
    }

    func testFilmGehtNachVerdraengungUndNeustart() {
        let t = Turnierrechner(), alt = altes(t)
        let neu = digi(t, "neu").an()
        alt.netz = true
        alt.spaeter()
        XCTAssertEqual(alt.w.ansicht, .verdraengt)
        XCTAssertTrue(alt.w.kannFilmZeigen)
        XCTAssertFalse(alt.w.kannFilmHolen)
        let nachStart = digi(t, "alt", alt.ablage)
        nachStart.netz = false
        nachStart.w.starte(nil)
        XCTAssertEqual(nachStart.w.ansicht, .verdraengt)
        neu.scanne(nachStart.w.film())
        XCTAssertEqual(t.werte, a)
    }

    /// Eine Datei der vorigen Fassung nennt nur die Sitzung.
    func testAlteDateiOhneFilmsitzung() throws {
        let t = Turnierrechner(), alt = altes(t)
        var n = try XCTUnwrap(alt.ablage.lies("r/sitzung"))
        XCTAssertNotNil(n.removeValue(forKey: "filmsitzung"))
        XCTAssertTrue(alt.ablage.schreib("r/sitzung", n))
        let nachStart = digi(t, "alt", alt.ablage)
        nachStart.netz = false
        nachStart.w.starte(nil)
        digi(t, "neu").an().scanne(nachStart.w.film())
        XCTAssertEqual(t.werte, a)
    }

    private func beideGewertet(_ vorher: (Digi) -> Void = { _ in }) -> (Turnierrechner, Digi) {
        let t = Turnierrechner(), alt = altes(t)
        let neu = digi(t, "neu").an()
        vorher(neu)
        neu.kreuze(11, 12)
        neu.scanne(alt.w.film())
        XCTAssertEqual(neu.fragen.map { $0.titel.schluessel }, ["filmFrageTitel"])
        XCTAssertEqual(neu.bogen.werte, b, "bis zur Antwort bleibt alles")
        return (t, neu)
    }
    func testErsetzen() {
        let (t, neu) = beideGewertet()
        neu.waehle("filmErsetzen")
        XCTAssertEqual(neu.meldung, ["filmFertig"])
        XCTAssertEqual(neu.bogen.werte, a)
        XCTAssertEqual(t.werte, a)
    }
    func testBehalten() {
        let (t, neu) = beideGewertet()
        neu.waehle("filmBehalten")
        XCTAssertEqual(neu.fragen.count, 1, "keine Erfolgsmeldung")
        XCTAssertEqual(neu.bogen.werte, b)
        XCTAssertEqual(t.werte, b)
    }
    /// Was hier eingegeben wurde, geht während der Rückfrage noch hinaus. Behalten heißt trotzdem behalten.
    func testBehaltenAuchWennInzwischenGesendet() {
        let (t, neu) = beideGewertet { $0.haelt = true }
        neu.haelt = false
        t.bogen = nil
        neu.bogen.gesendet = neu.bogen.revision // die Quittung kam nach dem letzten Auftrag
        neu.waehle("filmBehalten")
        XCTAssertEqual(neu.bogen.werte, b)
    }

    func testFehlerWerdenGesagtUndNichtsUebernommen() {
        let t = Turnierrechner(), alt = altes(t), film = alt.w.film()
        let neu = digi(t, "neu").an()
        func mit(_ x: Antwort?, netz: Bool = true) -> [String] {
            t.filmAntwort = x
            neu.netz = netz
            neu.scanne(film)
            neu.netz = true
            return neu.meldung
        }
        XCTAssertEqual(mit(nil, netz: false), ["filmKeinNetz"])
        XCTAssertEqual(mit(Antwort(status: 403, json: ["fehler": "film_fremd"])), ["f_film_fremd"])
        XCTAssertEqual(mit(Antwort(status: 404)), ["fehlerAllgemein"], "älterer Turnierrechner")
        XCTAssertEqual(mit(Antwort(status: 404, json: ["fehler": "version", "version": 1])), ["fehlerAllgemein"])
        XCTAssertNotEqual(neu.w.ansicht, .version, "weiter werten")
        let inhalt = Film.inhalt("v", 4, alt.w.filmboegen.map { ($0.runde.freigabe, $0.bogen) })
        XCTAssertEqual(mit(Antwort(status: 200, json: ["inhalt": inhalt.merging(["v": "andere"]) { $1 }])), ["filmPasstNicht"])
        XCTAssertEqual(mit(Antwort(status: 200, json: ["inhalt": inhalt.merging(["wr": 5]) { $1 }])), ["filmPasstNicht"])
        XCTAssertNil(t.bogen, "nichts angekommen")
        XCTAssertEqual(neu.bogen.revision, 0)
    }

    /// Der Film ist geöffnet, dann reißt die Verbindung vor dem frischen Auftrag ab: nichts übernehmen, aber Bescheid sagen.
    func testOhneFrischenAuftragWirdNichtsUebernommen() {
        let t = Turnierrechner(), alt = altes(t)
        let neu = digi(t, "neu").an()
        neu.trennt = "film"
        neu.scanne(alt.w.film())
        XCTAssertEqual(neu.meldung, ["filmKeinNetz"])
        neu.netz = true
        neu.trennt = nil
        neu.spaeter()
        XCTAssertEqual(neu.fragen.count, 1, "kommt nicht später von selbst")
        XCTAssertEqual(neu.bogen.revision, 0)
    }

    /// Nach einem Neustart ohne Netz weiß das Gerät nicht, was der Turnierrechner hat: erst der Auftrag, dann der Film.
    func testErsterAuftragKommtVorDemFilm() {
        let t = Turnierrechner()
        let erst = digi(t, "neu").an()
        let neu = digi(t, "neu", erst.ablage)
        neu.netz = false
        neu.w.starte(nil)
        neu.netz = true
        t.eingang = []
        neu.scanne(bilder)
        XCTAssertEqual(neu.meldung, ["filmKeinNetz"])
        XCTAssertEqual(t.eingang, ["auftrag"], "nur der Auftrag")
    }

    /// Gleich nach dem Absenden ist Warten normal: Den Knopf gibt es erst ohne Verbindung.
    @MainActor func testKnopfErstOhneVerbindung() throws {
        let d = digi(Turnierrechner(), "x").an(), texte = Texte(try Data(contentsOf: XCTUnwrap(Bundle.main.url(forResource: "wertung", withExtension: "json"))))
        d.haelt = true
        d.kreuze(11, 13)
        d.bestaetige()
        d.kreuze(12, 13)
        d.bestaetige()
        d.w.unterschreibe([[100, 100, 300, 120, 500, 90]])
        d.w.frageAbsenden()
        XCTAssertTrue(d.bogen.ausstehend)
        let m = Maske(d.w, texte, Einstellungen(), Buehne()) { $0(false) }
        m.frame = CGRect(x: 0, y: 0, width: 390, height: 844)
        func knopf() -> Bool {
            func sichtbar(_ v: UIView) -> Bool { !v.isHidden && ((v as? UIButton)?.configuration?.title == texte.text("de", Satz("filmZeigen")) || v.subviews.contains(where: sichtbar)) }
            m.zeichne()
            m.layoutIfNeeded()
            return sichtbar(m)
        }
        XCTAssertFalse(knopf())
        d.haelt = false
        d.netz = false
        for _ in 0..<12 { d.spaeter() }
        XCTAssertEqual(d.w.verbindung, .aus)
        XCTAssertTrue(knopf())
    }

    func testUebungenKennenKeinenFilm() {
        let d = digi(Turnierrechner(), "x")
        let w = Wertung(d, neueAblage(), rechner: "r", geraet: "x", geraetesprache: "de", training: true)
        w.starte("schein")
        d.netz = false
        w.kreuz(11)
        XCTAssertFalse(w.kannFilmZeigen || w.kannFilmHolen)
    }
}

/// Kennt alle Sitzungen, öffnet Filme und führt einen Bogen zur Runde „k“, wie src/server/digidienst.cpp.
private final class Turnierrechner {
    var sitzungen: [String] = [] // gültig ist die letzte
    var bogen: Nachricht?
    var von = ""
    var eingang: [String] = []
    var abgabe: Nachricht?
    var filmAntwort: Antwort?
    var werte: [[Int]]? { bogen.map { tafel($0["werte"]) } }

    func antworte(_ pfad: String, _ k: Nachricht, _ s: String?) -> Antwort {
        if pfad == "anmelden" {
            sitzungen.append("s\(sitzungen.count + 1)")
            return Antwort(status: 200, json: ["sitzung": sitzungen.last!, "wertungsrichter": erika])
        }
        if s != sitzungen.last { return Antwort(status: 401, json: ["fehler": "verdraengt"]) }
        let was = pfad.components(separatedBy: "?")[0].components(separatedBy: "/").last!
        eingang.append(was)
        let alt = zahl(bogen?["revision"]) ?? 0, neu = zahl(k["revision"]) ?? 0
        switch was {
        case "auftrag":
            let b: Any = bogen?.merging(["eigen": von == s]) { $1 } ?? NSNull()
            return Antwort(status: 200, json: ["version": 1, "veranstaltungskennung": "v", "wertungsrichter": erika, "vorgabe": "k", "runden": [karte(rundendaten["k"])!.merging(["bogen": b]) { $1 }]])
        case "film": return filmAntwort ?? oeffne(Film.ausBase64(wort(k["film"]))!)
        case "entwurf":
            if neu <= alt { return Antwort(status: 200, json: ["revision": alt, "veraltet": true]) }
            nimm(k, s!, false)
            return Antwort(status: 200, json: ["revision": neu])
        case "absenden":
            abgabe = k
            nimm(k, s!, true)
            return Antwort(status: 200, json: ["abgesendet": true, "revision": neu, "kurz": "x"])
        default: return Antwort(status: 404)
        }
    }
    private func nimm(_ k: Nachricht, _ s: String, _ ab: Bool) {
        von = s
        bogen = ["werte": k["werte"]!, "fest": k["fest"] ?? [Int](), "revision": k["revision"]!, "abgesendet": ab, "verworfen": 0]
    }
    private func oeffne(_ film: Data) -> Antwort {
        let f = Data(film)
        guard let alte = sitzungen.first(where: { sha("tz-film-kennung|\($0)").prefix(8) == f[1..<9] }) else { return Antwort(status: 404, json: ["fehler": "film_unbekannt"]) }
        let box = try! AES.GCM.SealedBox(combined: f[9...])
        let p = try! AES.GCM.open(box, using: SymmetricKey(data: sha("tz-film-schluessel|\(alte)")), authenticating: f[..<9])
        return Antwort(status: 200, json: ["inhalt": json(entpacke(p))])
    }
}

private final class Digi: Wertungsumgebung {
    let t: Turnierrechner
    let ablage: Dateiablage
    var netz = true
    var trennt: String? // nach dieser Anfrage ist das Netz weg
    var haelt = false   // Antworten auf Entwürfe und Abgaben bleiben unterwegs
    var jetzt = 10.0
    var fragen: [Rueckfrage] = []
    private(set) var w: Wertung!

    init(_ t: Turnierrechner, _ name: String, _ ablage: Dateiablage) {
        self.t = t
        self.ablage = ablage
        w = Wertung(self, ablage, rechner: "r", geraet: name, geraetesprache: "de")
    }
    func anfrage(_ methode: String, _ pfad: String, _ koerper: Nachricht?, _ sitzung: String?, _ fertig: @escaping (Antwort) -> Void) {
        if !netz { fertig(Antwort(status: 0)); return }
        if haelt && (pfad.hasSuffix("entwurf") || pfad.hasSuffix("absenden")) { return }
        // Wie über das Netz: nur, was sich als JSON schreiben lässt.
        let a = t.antworte(pfad, koerper.map { json(jsonDaten($0)!) } ?? [:], sitzung)
        if pfad == trennt { netz = false }
        fertig(a)
    }
    func zeichne() {}
    func frage(_ f: Rueckfrage) { fragen.append(f) }
    func zurStartseite(_ text: Satz?) {}

    func an() -> Digi { w.starte("schein"); return self }
    func spaeter() { jetzt += 3; w.takt() }
    func kreuze(_ nr: Int...) { nr.forEach { w.kreuz($0) } }
    func bestaetige() { jetzt += 1; w.bestaetige() }
    var bogen: Bogen { w.bogen(w.gezeigteRunde!) }
    var meldung: [String] { fragen.last?.zeilen.map { $0.schluessel } ?? [] }
    func waehle(_ k: String) { fragen.last!.knoepfe.first { $0.text.schluessel == k }!.tu() }
    /// Wie mit der Kamera: Bilder lesen, dann holen.
    func scanne(_ bilder: [String]) {
        let s = Filmsammler(), filme = bilder.shuffled().compactMap { s.nimm($0) }
        XCTAssertEqual(filme.count, 1)
        filme.first.map { w.holeFilm($0) }
    }
}
