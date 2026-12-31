import XCTest
@testable import Digi

/// Die Oberfläche ohne Turnierrechner. Gegenstück: mobil/android/…/AblaufTest.kt.
/// Bildschirmbilder: xcodebuild test mit TEST_RUNNER_BILDER=<Ordner>.
@MainActor final class AblaufTests: XCTestCase {
    private let e = Einstellungen()
    private let r = Rechner.lies(String(repeating: "ab", count: 32), 8190, "127.0.0.1")!
    private let ablage = Dateiablage(FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("wertung"))
    private var fenster: UIWindow?

    override func setUp() async throws { await MainActor.run { raeumeAuf() } }
    override func tearDown() async throws { await MainActor.run { fenster?.isHidden = true; fenster = nil; raeumeAuf() } }
    private func raeumeAuf() { e.wertung = nil; e.besitzer = nil; e.geloest = []; e.name = ""; e.vonHand = nil; e.schema = "auto" }

    private func starte(_ groesse: CGSize = CGSize(width: 390, height: 844), dunkel: Bool = false, geduld: Double = 30) -> HauptController {
        let h = HauptController()
        h.geduld = geduld
        let szene = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first!
        let f = UIWindow(windowScene: szene)
        f.frame = CGRect(origin: .zero, size: groesse)
        f.overrideUserInterfaceStyle = dunkel ? .dark : .light
        f.rootViewController = h
        f.makeKeyAndVisible()
        fenster = f
        ordne()
        return h
    }
    private func ordne() { fenster?.setNeedsLayout(); fenster?.layoutIfNeeded() }
    private func warte(_ s: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: s)) }
    /// Wartet, bis es so weit ist, höchstens 10 s: Die Maske schließt erst nach der Wertung, und Rechner bei GitHub sind oft langsam.
    private func bis(_ x: () -> Bool) { let ende = jetzt + 10; while !x() && jetzt < ende { warte(0.05) } }
    private func alle(_ v: UIView) -> [UIView] { v.isHidden ? [] : [v] + v.subviews.flatMap(alle) }
    private func texte() -> [String] { alle(fenster!).compactMap { ($0 as? UILabel)?.text } }
    private func sagt(_ s: String..., zeile: UInt = #line) { for x in s { XCTAssertTrue(texte().contains(text(x)), "\(x) fehlt: \(texte())", line: zeile) } }
    private func bild(_ name: String) {
        guard let ziel = ProcessInfo.processInfo.environment["BILDER"], let f = fenster else { return }
        ordne()
        let b = UIGraphicsImageRenderer(bounds: f.bounds).pngData { _ in f.drawHierarchy(in: f.bounds, afterScreenUpdates: true) }
        try? FileManager.default.createDirectory(atPath: ziel, withIntermediateDirectories: true)
        XCTAssertNoThrow(try b.write(to: URL(fileURLWithPath: ziel).appendingPathComponent("\(name).png")))
    }
    private var jetzt: Double { ProcessInfo.processInfo.systemUptime }
    private func verbinde(_ h: HauptController, _ turniere: [Nachricht], _ mehr: Nachricht = [:]) {
        h.zentrale.gefunden(r, jetzt)
        h.zentrale.offen(r, jetzt)
        h.zentrale.nachricht(r, ["art": "hallo", "rechner": "Saal 1"], jetzt)
        h.zentrale.nachricht(r, ["art": "stand", "turniere": turniere].merging(mehr) { $1 }, jetzt)
        ordne()
    }

    /// Sucht noch, vergeblich, gefunden, Verbindung weg: Die Startseite sagt jedes Mal, woran es liegt.
    func testStartseiteSagtObEinTurnierrechnerDaIst() {
        let h = starte(geduld: 1.5)
        sagt("sucht", "noch_keiner")
        XCTAssertTrue(texte().contains(h.zentrale.digi))
        let fassung = Bundle.main.object(forInfoDictionaryKey: "DigiFassung") as? String ?? ""
        XCTAssertFalse(fassung.isEmpty)
        XCTAssertTrue(texte().contains(fassung))
        warte(3)
        sagt("kein_rechner", "suche_weiter", "nicht_gefunden")
        verbinde(h, [])
        sagt("wartet", "wartet_hinweis")
        XCTAssertTrue(texte().contains("Saal 1"))
        h.zentrale.getrennt(r, jetzt)
        ordne()
        sagt("sucht", "noch_keiner")
    }

    func testPinSeite() {
        let h = starte()
        XCTAssertFalse(alle(fenster!).contains { $0 is UITextField }, "ohne Freigabe keine PIN")
        verbinde(h, [])
        verbinde(h, [["name": "Hgr S Standard", "flaeche": "Fläche A"]])
        let felder = alle(fenster!).filter { $0 is UITextField }
        XCTAssertEqual(felder.count, 1)
        XCTAssertEqual(felder.first?.isFirstResponder, true, "sofort tippen")
        felder.first?.resignFirstResponder()
        h.zeigeStart()
        XCTAssertEqual(felder.first?.isFirstResponder, false, "bleibt zu, wenn man sie schließt")
        XCTAssertTrue(texte().contains("Fläche A, Saal 1"))
        sagt("pin_hinweis", "pin_wr")
        func hoehe(_ x: String) -> CGFloat { ordne(); return alle(fenster!).first { ($0 as? UILabel)?.text == text(x) }?.bounds.height ?? 0 }
        XCTAssertGreaterThan(hoehe("pin_hinweis"), 10, "steht da, braucht aber keinen Platz")
        let tafel = alle(fenster!).first { $0 is Glas }
        XCTAssertEqual(tafel?.bounds.width ?? 0, 358, accuracy: 1, "volle Breite")
        h.pinErgebnis(.falsch)
        sagt("pin_unbekannt")
        XCTAssertGreaterThan(hoehe("pin_unbekannt"), 10)
    }

    /// Maske mit einer gespeicherten Runde, ohne Turnierrechner.
    private func maske(_ mehr: Nachricht) -> HauptController {
        let runde: Nachricht = ["turnier": "Hgr S Standard", "passt": true, "rundeFertig": false, "freigabe": "k", "turnierId": 7, "runde": 0, "rundenName": "Vorrunde", "art": "kreuze",
                                "kreuzvorgabe": 2, "startnummern": [11, 12, 13], "unterschrift": false, "taenze": [["name": "Tango", "gruppen": [[11, 12, 13]]] as Nachricht]]
        e.wertung = r
        _ = ablage.schreib("\(r.k)/sitzung", ["sitzung": "s", "wr": ["id": 4, "kennung": "C", "name": "Erika Muster", "sprache": "de"] as Nachricht, "aktiv": "k"])
        _ = ablage.schreib("\(r.k)/4/auftrag", ["version": 1, "veranstaltungskennung": "v", "runden": [runde.merging(mehr) { $1 }]])
        let h = starte()
        warte(0.5)
        return h
    }
    private func taste(_ x: String) -> UIControl? { alle(fenster!).compactMap { $0 as? UIControl }.first { $0.accessibilityLabel == x || ($0 as? UIButton)?.configuration?.title == x } }

    /// Rückmeldung aus der Erprobung: Ein Finalplatz musste mehrmals getippt werden. Unter dem Finger baut sich die Maske nicht um, danach schon.
    func testUmbauWartetAufDenFinger() throws {
        let h = maske([:])
        let w = try XCTUnwrap(h.wertung), m = try XCTUnwrap(h.maske)
        w.waehleTanz(0)
        ordne()
        let vorher = alle(m).compactMap { $0 as? UIControl }
        m.finger.liegt = true
        w.sprache = "en" // steht für alles, was den Aufbau ändert, etwa den Hinweis auf fehlende Verbindung
        m.zeichne()
        XCTAssertTrue(vorher.allSatisfy { $0.window != nil }, "unter dem Finger bleiben die Tasten")
        m.finger.liegt = false
        m.finger.los()
        XCTAssertFalse(vorher.allSatisfy { $0.window != nil }, "danach neu aufgebaut")
    }

    /// Rückmeldung aus der Erprobung: Nach erneuter Anmeldung bei einer abgeschlossenen Runde kam niemand mehr hinaus.
    func testNachErneuterAnmeldungZurueckZurStartseite() throws {
        let h = maske(["rundeFertig": true])
        let w = try XCTUnwrap(h.wertung)
        w.bogen(try XCTUnwrap(w.gezeigteRunde)).abgesendet = true
        h.maske?.zeichne()
        ordne()
        try XCTUnwrap(taste("Zurück zur Startseite")).sendActions(for: .touchUpInside)
        bis { h.wertung == nil }
        XCTAssertNil(h.wertung)
    }

    func testBilder() throws {
        try XCTSkipIf(ProcessInfo.processInfo.environment["BILDER"] == nil, "nur mit BILDER")
        let turniere: [Nachricht] = [["name": "Hauptgruppe S Standard", "flaeche": "Fläche 1"], ["name": "Senioren II B Latein", "flaeche": "Fläche 2"]]
        for (n, groesse, dunkel) in [("hell", CGSize(width: 390, height: 844), false), ("dunkel", CGSize(width: 390, height: 844), true),
                                     ("klein", CGSize(width: 320, height: 568), false), ("quer", CGSize(width: 844, height: 390), false), ("tablet", CGSize(width: 1180, height: 820), false)] {
            raeumeAuf()
            var h = starte(groesse, dunkel: dunkel, geduld: 0.5)
            bild("\(n)-1sucht")
            warte(1.5)
            bild("\(n)-2keiner")
            verbinde(h, [])
            bild("\(n)-3da")
            verbinde(h, turniere)
            bild("\(n)-4pin")
            h.pinErgebnis(.falsch)
            bild("\(n)-5falsch")
            h.zentrale.nachricht(r, ["art": "puls", "fest": true], jetzt)
            verbinde(h, [turniere[0]], ["name": "Tablet 3", "wr": ["kennung": "C", "name": "Erika Muster"]])
            bild("\(n)-6fest")

            raeumeAuf()
            let taenze: [Nachricht] = ["Tango", "Quickstep"].map { ["name": $0, "nameEn": $0, "gruppen": [Array(11...18)], "ausgefallen": [17], "stand": 3] }
            let runde: Nachricht = ["turnier": "Hgr S Standard", "turnierEn": "Adult S Standard", "passt": true, "rundeFertig": false, "freigabe": "k", "turnierId": 7, "runde": 0,
                                    "rundenName": "Vorrunde", "rundenNameEn": "First round", "art": "kreuze", "kreuzvorgabe": 6, "startnummern": Array(11...18), "unterschrift": false, "taenze": taenze]
            e.wertung = r
            _ = ablage.schreib("\(r.k)/sitzung", ["sitzung": "s", "wr": ["id": 4, "kennung": "C", "name": "Erika Muster", "sprache": "de"] as Nachricht, "aktiv": "k"])
            _ = ablage.schreib("\(r.k)/4/auftrag", ["version": 1, "veranstaltungskennung": "v", "runden": [runde]])
            h = starte(groesse, dunkel: dunkel)
            warte(0.5)
            guard let w = h.wertung else { XCTFail("keine Wertung"); continue }
            bild("\(n)-7start")
            w.waehleTanz(0)
            for nr in 11...14 { w.kreuz(nr) }
            warte(0.4)
            bild("\(n)-8kreuze")
            let b = w.bogen(w.gezeigteRunde!)
            b.ausstehend = true
            h.maske?.zeichne()
            warte(0.4)
            bild("\(n)-9ausstehend")
            b.ausstehend = false
            b.abgesendet = true
            h.maske?.zeichne()
            warte(0.4)
            bild("\(n)-9quittung")
        }
    }
}
