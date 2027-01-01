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
    override func tearDown() async throws { await MainActor.run { schliesse(); raeumeAuf() } }
    /// Erst die Wertung zu, wie in der App: Sonst käme eine Antwort an, wenn es die Seite nicht mehr gibt.
    private func schliesse() { (fenster?.rootViewController as? HauptController)?.wertung?.schliesse(); fenster?.isHidden = true; fenster = nil }
    private func raeumeAuf() { e.wertung = nil; e.besitzer = nil; e.geloest = []; e.name = ""; e.vonHand = nil; e.schema = "auto" }

    private func starte(_ groesse: CGSize = CGSize(width: 390, height: 844), dunkel: Bool = false, geduld: Double = 30) -> HauptController {
        schliesse()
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
        ablage.weg("\(r.k)/4/bogen/v/k") // vom vorigen Test
        _ = ablage.schreib("\(r.k)/sitzung", ["sitzung": "s", "wr": ["id": 4, "kennung": "C", "name": "Erika Muster", "sprache": "de"] as Nachricht, "aktiv": "k"])
        _ = ablage.schreib("\(r.k)/4/auftrag", ["version": 1, "veranstaltungskennung": "v", "runden": [runde.merging(mehr) { $1 }]])
        let h = starte()
        warte(0.5)
        return h
    }
    private func taste(_ x: String) -> UIControl? { alle(fenster!).compactMap { $0 as? UIControl }.first { $0.accessibilityLabel == x || ($0 as? UIButton)?.configuration?.title == x } }

    /// Rückmeldung 2027-01-01: Merkpunkte dienen dem Auffüllen, ein Tipp auf die Zahl unten kreuzt die Vorgemerkten an.
    func testVorgemerkteUntenAnkreuzen() throws {
        let h = maske(["merkpunkte": true, "merkKreuze": true]), w = try XCTUnwrap(h.wertung), r = try XCTUnwrap(w.gezeigteRunde)
        w.waehleTanz(0)
        for nr in [11, 12, 13, 13] { w.merke(nr) }
        warte(0.3)
        bild("merkpunkte-vorher")
        XCTAssertEqual(taste("Paare mit Merkpunkten 2 ankreuzen: 1")?.isEnabled, true)
        XCTAssertEqual(taste("Paare mit Merkpunkten 3 ankreuzen: 0")?.isEnabled, false)
        try XCTUnwrap(taste("Paare mit Merkpunkten 1 ankreuzen: 2"), "\(texte())").sendActions(for: .touchUpInside)
        warte(0.3)
        bild("merkpunkte-nachher")
        XCTAssertEqual(w.bogen(r).werte[0], [1, 1, 0])
        XCTAssertEqual(taste("Paare mit Merkpunkten 1 ankreuzen: 0")?.isEnabled, false)
    }

    /// Rückmeldung 2027-01-01: Neben einem Lift bleibt der letzte Platz der Runde wählbar, auch mehrfach.
    func testLetzterPlatzNebenLift() throws {
        let h = maske(["art": "plaetze", "kreuzvorgabe": 0, "startnummern": [11, 12, 13, 14], "mehrereLetzte": true, "lift": true, "taenze": [["name": "Tango", "gruppen": [[11, 12, 13, 14]]] as Nachricht]])
        let w = try XCTUnwrap(h.wertung)
        w.waehleTanz(0)
        w.lift(14)
        w.platz(11, 1)
        w.platz(12, 4)
        warte(0.3)
        bild("lift-letzter-platz")
        let k = try XCTUnwrap(taste("Nr. 13, Platz 4"), "\(texte())")
        XCTAssertTrue(k.isEnabled, "noch einmal wählbar")
        k.sendActions(for: .touchUpInside)
        warte(0.3)
        bild("lift-geteilt")
        XCTAssertTrue(texte().contains("Platz 4 für 3 Paare"), "\(texte())")
        XCTAssertTrue(w.kannBestaetigen)
    }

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

    private func t(_ k: String) -> String { maskentexte.text("de", Satz(k)) }
    private let maskentexte = Texte(try! Data(contentsOf: Bundle.main.url(forResource: "wertung", withExtension: "json")!))
    private func tippe(_ k: String, zeile: UInt = #line) throws { try XCTUnwrap(taste(t(k)), "\(k) fehlt", line: zeile).sendActions(for: .touchUpInside); ordne() }
    private func zeigt(_ k: String) -> Bool { texte().contains(t(k)) }

    /// Rückmeldung 2027-01-01: Eingaben eines Digis ohne Netz waren auf dem Ersatzgerät nicht zu bekommen. Den Film gibt es unter „Aa“, sobald etwas ungesendet ist.
    func testFilmSeiteZeigtCodeUndWerte() throws {
        let h = maske([:])
        let w = try XCTUnwrap(h.wertung), m = try XCTUnwrap(h.maske)
        func menue() throws { try XCTUnwrap(taste("C, Anzeige"), "\(alle(m).compactMap { $0.accessibilityLabel })").sendActions(for: .touchUpInside); ordne(); warte(0.6) } // so lange nimmt ein neuer Dialog keinen Tipp an
        try menue()
        XCTAssertNil(taste(t("filmZeigen")), "nichts ungesendet")
        try tippe("schliessen")
        warte(0.5)
        w.waehleTanz(0)
        w.kreuz(11)
        w.kreuz(13)
        try menue()
        let echt = (Helligkeit.lies, Helligkeit.setze)
        defer { (Helligkeit.lies, Helligkeit.setze) = echt }
        var hell: CGFloat = 0.4
        Helligkeit.lies = { hell }
        Helligkeit.setze = { hell = $0 }
        try tippe("filmZeigen")
        XCTAssertTrue(zeigt("filmTitel") && zeigt("filmSo") && zeigt("filmAbschreiben"))
        XCTAssertTrue(texte().contains("Tango: 11, 13"), "\(texte())")
        let code = try XCTUnwrap(alle(m).first { $0 is Filmbild })
        XCTAssertGreaterThan(min(code.bounds.width, code.bounds.height), 300, "groß genug zum Ablesen")
        let bilder = w.film()
        XCTAssertEqual(texte().contains { $0.hasSuffix(" / \(bilder.count)") }, bilder.count > 1)
        XCTAssertEqual(hell, 1, "volle Helligkeit")
        NotificationCenter.default.post(name: UIApplication.willResignActiveNotification, object: nil)
        XCTAssertEqual(hell, 0.4, "in anderen Apps wie vorher")
        NotificationCenter.default.post(name: UIApplication.didBecomeActiveNotification, object: nil)
        XCTAssertEqual(hell, 1)
        bild("film-hell")
        let b = w.bogen(try XCTUnwrap(w.gezeigteRunde))
        b.gesendet = b.revision
        m.zeichne()
        ordne()
        XCTAssertFalse(zeigt("filmTitel"), "alles gesendet: schließt sich")
        XCTAssertEqual(hell, 0.4, "wie vorher")
    }

    /// Derselbe Anlass: Nach der Verdrängung steht der Film als Knopf auf der Seite.
    func testFilmKnopfNachVerdraengung() throws {
        let h = maske([:])
        h.wertung?.waehleTanz(0)
        h.wertung?.kreuz(11)
        var n = try XCTUnwrap(ablage.lies("\(r.k)/sitzung"))
        n["sitzung"] = nil
        n["filmsitzung"] = "s"
        n["verdraengt"] = true
        XCTAssertTrue(ablage.schreib("\(r.k)/sitzung", n))
        let neu = starte()
        warte(0.5)
        ordne()
        XCTAssertEqual(neu.wertung?.ansicht, .verdraengt)
        bild("film-verdraengt")
        try tippe("filmZeigen")
        XCTAssertTrue(texte().contains("Tango: 11"), "\(texte())")
        try tippe("schliessen")
        XCTAssertNotNil(taste(t("filmZeigen")), "zurück auf der Seite")
    }

    /// Derselbe Anlass: Ohne Verbindung steht er auch bei der Abgabe, die noch nicht hinaus ist.
    func testFilmKnopfBeiUngesendeterAbgabe() throws {
        let h = maske([:])
        let w = try XCTUnwrap(h.wertung)
        w.waehleTanz(0)
        w.kreuz(11)
        w.bogen(try XCTUnwrap(w.gezeigteRunde)).ausstehend = true
        h.maske?.zeichne()
        ordne()
        bis { w.verbindung == .aus }
        h.maske?.zeichne()
        ordne()
        XCTAssertTrue(zeigt("nochNichtUebertragen"), "\(texte())")
        XCTAssertNotNil(taste(t("filmZeigen")))
        bild("film-ausstehend")
    }

    /// Derselbe Anlass: Ein Gerät ohne Kamera, wie der Simulator, sagt das und wertet weiter.
    func testFilmHolenOhneKamera() throws {
        let h = maske([:])
        bild("film-start")
        try tippe("filmHolen")
        bis { texte().contains(t("filmKeineKamera")) }
        XCTAssertTrue(zeigt("filmKeineKamera"), "\(texte())")
        warte(0.6) // so lange nimmt ein neuer Dialog keinen Tipp an
        try tippe("zurWertung")
        bis { !zeigt("filmKeineKamera") }
        // Auch wenn die Kamera erst beim Öffnen versagt.
        h.maske?.erbitteKamera = { $0(true) }
        try tippe("filmHolen")
        bis { texte().contains(t("filmKeineKamera")) }
        XCTAssertTrue(zeigt("filmKeineKamera") && !zeigt("filmScannen"), "\(texte())")
    }

    /// Derselbe Anlass: Die Scanseite zählt mit, gibt die Kamera nach dem letzten Bild frei und endet mit einer Meldung.
    func testScanseite() throws {
        let h = maske([:])
        let m = try XCTUnwrap(h.maske), kamera = UIView()
        var gelesen: (String) -> Void = { _ in }
        m.erbitteKamera = { $0(true) }
        m.neueKamera = { x, _ in gelesen = x; return kamera }
        try tippe("filmHolen")
        XCTAssertTrue(zeigt("filmScannen"))
        XCTAssertGreaterThan(kamera.bounds.height, 300)
        bild("film-scannen")
        try tippe("schliessen")
        XCTAssertNil(kamera.window, "Kamera wieder frei")
        XCTAssertFalse(zeigt("filmScannen"))

        try tippe("filmHolen")
        let bilder = Film.bilder(Data((0..<300).map { UInt8($0 % 251) }))
        XCTAssertEqual(bilder.count, 3)
        gelesen(bilder[2])
        gelesen(bilder[0])
        XCTAssertTrue(texte().contains(maskentexte.text("de", Satz("filmFortschritt", 2, 3))), "\(texte())")
        XCTAssertNotNil(kamera.window)
        gelesen(bilder[1])
        XCTAssertNil(kamera.window)
        // Ohne Turnierrechner kommt „kein Netz“ beim Holen, als Dialog statt der Seite.
        bis { texte().contains(t("filmKeinNetz")) }
        XCTAssertTrue(zeigt("filmKeinNetz") && !zeigt("filmScannen"), "\(texte())")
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
