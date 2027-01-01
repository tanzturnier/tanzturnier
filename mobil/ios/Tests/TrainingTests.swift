import XCTest
@testable import Digi

/// Trainingsmodus in der ganzen App, ohne Turnierrechner. Gegenstück: mobil/android/…/TrainingTest.kt.
/// Bildschirmbilder: xcodebuild test mit TEST_RUNNER_BILDER=<Ordner>.
@MainActor final class TrainingTests: XCTestCase {
    private let e = Einstellungen()
    private var r = Rechner.lies(String(repeating: "ab", count: 32), 8190, "127.0.0.1")!
    private let uebungen = Uebung.lies(Bundle.main.url(forResource: "training", withExtension: "json").flatMap { try? Data(contentsOf: $0) } ?? Data())
    private var fenster: UIWindow?

    override func setUp() async throws { await MainActor.run { raeumeAuf() } }
    override func tearDown() async throws { await MainActor.run { fenster?.isHidden = true; fenster = nil; raeumeAuf() } }
    private func raeumeAuf() { e.wertung = nil; e.besitzer = nil; e.geloest = []; e.name = ""; e.vonHand = nil; e.schema = "auto" }

    private func warte(_ s: Double) { RunLoop.main.run(until: Date(timeIntervalSinceNow: s)) }
    /// Wartet, bis es so weit ist, höchstens 10 s: Die Maske schließt erst nach der Wertung, und Rechner bei GitHub sind oft langsam.
    private func bis(_ x: () -> Bool) { let ende = ProcessInfo.processInfo.systemUptime + 10; while !x() && ProcessInfo.processInfo.systemUptime < ende { warte(0.05) } }
    private func alle(_ v: UIView) -> [UIView] { v.isHidden ? [] : [v] + v.subviews.flatMap(alle) }
    private func texte() -> [String] { alle(fenster!).compactMap { ($0 as? UILabel)?.text } }
    private func taste(_ x: String) -> UIButton? {
        alle(fenster!).compactMap { $0 as? UIButton }.first { $0.configuration?.attributedTitle.map { String($0.characters) } == x }
    }
    private func tippe(_ x: String, zeile: UInt = #line) {
        guard let k = taste(x) else { XCTFail("\(x) fehlt: \(texte())", line: zeile); return }
        k.sendActions(for: .touchUpInside)
    }
    private func name(_ x: Uebung) -> String { Bundle.main.preferredLocalizations.first?.hasPrefix("en") == true ? x.nameEn : x.name }
    private func bild(_ name: String) {
        guard let ziel = ProcessInfo.processInfo.environment["BILDER"], let f = fenster else { return }
        f.layoutIfNeeded()
        let b = UIGraphicsImageRenderer(bounds: f.bounds).pngData { _ in f.drawHierarchy(in: f.bounds, afterScreenUpdates: true) }
        try? FileManager.default.createDirectory(atPath: ziel, withIntermediateDirectories: true)
        XCTAssertNoThrow(try b.write(to: URL(fileURLWithPath: ziel).appendingPathComponent("training-\(name).png")))
    }

    private func oeffneUebersicht() -> HauptController {
        let h = HauptController()
        XCTAssertEqual(h.geduld, 3)
        h.geduld = 1
        let f = UIWindow(windowScene: UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first!)
        f.frame = CGRect(x: 0, y: 0, width: 390, height: 844)
        f.rootViewController = h
        f.makeKeyAndVisible()
        fenster = f
        f.layoutIfNeeded()
        XCTAssertNotNil(taste(text("training")), "schon während der Suche")
        warte(2.5)
        bild("start")
        tippe(text("training"))
        return h
    }
    private func uebersichtDa(zeile: UInt = #line) {
        XCTAssertFalse(uebungen.isEmpty, line: zeile)
        XCTAssertTrue(uebungen.allSatisfy { taste(name($0)) != nil } && taste(text("training_zurueck")) != nil, "\(texte())", line: zeile)
    }

    /// Wertet, was gerade zu sehen ist; true = Quittung steht da. Formationen: Kreuze und Plätze sind aus den Punkten vorbelegt.
    private func werte(_ w: Wertung) -> Bool {
        guard let r = w.gezeigteRunde else { XCTFail("keine Runde"); return true }
        let b = w.bogen(r)
        switch w.ansicht {
        case .start: w.waehleTanz(w.tanz)
        case .punkte:
            for i in 0..<Regeln.punkteOffen(r, b).count { w.punkte(i / 2 + 3) }
            w.punkteWeiter()
        case .kreuze:
            if r.gebiete.isEmpty {
                for (i, nr) in r.startnummern.enumerated() where (b.werte[w.tanz][r.spalte(nr)] == 1) != (i < r.kreuzvorgabe) { w.kreuz(nr) }
            }
            w.bestaetige()
        case .plaetze:
            if r.gebiete.isEmpty {
                for (i, nr) in r.startnummern.enumerated() where b.werte[w.tanz][i] != i + 1 { w.platz(nr, i + 1) }
            }
            w.bestaetige()
        case .ajs:
            let heat = Regeln.heats(r, 0)[w.heat]
            // AJS 24: im Finale jeder Wert nur einmal, im Halbfinale ein Gleichstand an der Grenze (Platz 6 und 7)
            if let a = r.ajs, a.skating {
                for nr in heat {
                    let s = r.spalte(nr)
                    for k in 0..<a.spalten { w.waehleFeld(AjsFeld(nr: nr, k: k)); w.ajs(900 - 10 * (!a.finale && s == 6 ? 5 : s)) }
                }
            }
            for _ in 0..<(heat.count * 2) where !Regeln.ajsOffen(r, b, heat).isEmpty { w.ajs(725) }
            w.bestaetige()
        case .uebersicht:
            for x in Regeln.ajsUnklar(r, b) {
                XCTAssertEqual(x.nummern, [116, 119])
                w.waehleAnGrenze(x, 116) // Fehltipp, zurückgenommen
                warte(1)
                XCTAssertEqual(w.grenzrueck(x.k)?.gewaehlt, [116])
                w.nimmWahlZurueck(x.k)
                warte(1)
                XCTAssertTrue(Regeln.ajsUnklar(r, b).contains(x) && w.grenzrueck(x.k) == nil)
                w.waehleAnGrenze(x, 119)
                warte(1)
            }
            if r.ajs?.verlangt == 6 { XCTAssertEqual([116, 119].map { b.werte[0][r.spalte($0)] }, [850, 860]) }
            XCTAssertTrue(Regeln.maengel(r, b).isEmpty)
            XCTAssertFalse(w.kannAbsenden, "ohne Unterschrift kein Ende")
            w.unterschreibe([[100, 100, 500, 200, 900, 100]])
            w.frageAbsenden()
        case .abgesendet: return w.restBisRueckkehr != nil
        default: XCTFail("\(w.ansicht): \(texte())")
        }
        return false
    }

    func testJedeUebungBisZurUnterschrift() {
        let h = oeffneUebersicht()
        bild("uebersicht")
        for (nr, x) in uebungen.enumerated() {
            uebersichtDa()
            tippe(name(x))
            bis { h.wertung?.gezeigteRunde != nil }
            guard let w = h.wertung else { XCTFail("\(x.name): keine Wertung"); return }
            XCTAssertTrue(w.training)
            XCTAssertFalse(w.kannAbmelden, "kein Ausweg über Abmelden")
            var n = 0, fertig = false
            while !fertig {
                n += 1
                if n > 20 { XCTFail("\(x.name): kommt nicht zum Ende, \(w.ansicht)"); return }
                XCTAssertNil(w.warnung, x.name)
                bild("\(nr + 1)-\(n)-\(w.ansicht)")
                fertig = werte(w)
                warte(0.8) // länger als die Sperre gegen Doppeltipp
            }
            w.kehreZurueck()
            bis { h.wertung == nil } // die Maske schließt erst nach der Wertung
            XCTAssertNil(h.wertung)
            XCTAssertNil(h.zentrale.wertung)
        }
        uebersichtDa()
        tippe(text("training_zurueck"))
        XCTAssertTrue(texte().contains(text("kein_rechner")))
    }

    /// „✕“ im Kopf: mitten in der Übung aufhören, nach Rückfrage.
    func testUebungAbbrechen() {
        let h = oeffneUebersicht()
        for x in uebungen {
            tippe(name(x))
            bis { h.wertung?.gezeigteRunde != nil }
            let w = h.wertung
            XCTAssertNotNil(w)
            tippe("✕")
            warte(1) // länger als die Sperre gegen Doppeltipp
            tippe(maske("weiterUeben"))
            warte(0.2)
            XCTAssertTrue(h.wertung === w, "weiter in derselben Übung")
            tippe("✕")
            warte(1)
            tippe(maske("trainingBeenden"))
            bis { h.wertung == nil }
            XCTAssertNil(h.wertung)
            uebersichtDa()
        }
    }
    private func maske(_ x: String) -> String {
        Texte((try? Data(contentsOf: Bundle.main.url(forResource: "wertung", withExtension: "json")!)) ?? Data()).text(Bundle.main.preferredLocalizations.first?.hasPrefix("en") == true ? "en" : "de", Satz(x))
    }

    /// Das Turnier geht vor: Eine echte Wertung löst die Übung sofort ab, eine Freigabe schließt die Übersicht.
    func testTurnierGehtVor() {
        let h = oeffneUebersicht()
        tippe(name(uebungen[0]))
        let uebung = h.wertung
        XCTAssertNotNil(uebung)
        verbinde(h, [["name": "Hgr S Standard", "flaeche": "A"]])
        XCTAssertTrue(h.wertung === uebung, "mitten in der Übung ändert sich nichts")
        h.oeffneWertung(r, nil)
        XCTAssertFalse(h.wertung === uebung)
        XCTAssertEqual(h.wertung?.training, false)
    }
    func testFreigabeSchliesstDieUebersicht() {
        let h = oeffneUebersicht()
        verbinde(h, [])
        uebersichtDa()
        verbinde(h, [["name": "Hgr S Standard", "flaeche": "A"]])
        XCTAssertTrue(texte().contains("Hgr S Standard"), "\(texte())")
        XCTAssertNil(taste(text("training_zurueck")))
    }
    /// Auch mit Turnierrechner und freigegebenem Turnier lässt sich üben; erst eine neue Freigabe führt zur PIN.
    func testTrainingBeiLaufendemTurnier() {
        let s: Nachricht = ["name": "Hgr S Standard", "flaeche": "A"], l: Nachricht = ["name": "Hgr S Latein", "flaeche": "A"]
        // Ein Anschluss, der annimmt und schweigt, sonst wäre die Verbindung gleich wieder weg.
        let stumm = socket(AF_INET, SOCK_STREAM, 0)
        defer { close(stumm) }
        var a = sockaddr_in()
        a.sin_family = sa_family_t(AF_INET)
        a.sin_addr.s_addr = inet_addr("127.0.0.1")
        var n = socklen_t(MemoryLayout<sockaddr_in>.size)
        withUnsafeMutablePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { p in
            XCTAssertEqual(bind(stumm, p, n), 0)
            XCTAssertEqual(listen(stumm, 8), 0)
            XCTAssertEqual(getsockname(stumm, p, &n), 0)
        } }
        r = Rechner.lies(String(repeating: "ab", count: 32), Int(UInt16(bigEndian: a.sin_port)) - 1, "127.0.0.1")!

        let h = oeffneUebersicht()
        tippe(text("training_zurueck"))
        verbinde(h, [])
        bild("start-verbunden")
        XCTAssertNotNil(taste(text("training")), "\(texte())")
        verbinde(h, [s])
        warte(0.5)
        bild("start-pin")
        tippe(text("training"))
        uebersichtDa()
        verbinde(h, [s])
        uebersichtDa()
        beendeUebung(h) {}
        uebersichtDa()
        verbinde(h, [s, l])
        XCTAssertTrue(texte().contains("Hgr S Latein"), "\(texte())")
        // Nächste Runde desselben Turniers während einer Übung: danach zur PIN.
        tippe(text("training"))
        beendeUebung(h) {
            verbinde(h, [])
            verbinde(h, [s])
            XCTAssertNotNil(h.wertung)
        }
        XCTAssertNil(taste(text("training_zurueck")))
        XCTAssertTrue(texte().contains("Hgr S Standard"), "\(texte())")
    }
    private func beendeUebung(_ h: HauptController, _ dabei: () -> Void) {
        tippe(name(uebungen[0]))
        warte(0.5)
        dabei()
        tippe("✕")
        warte(1) // länger als die Sperre gegen Doppeltipp
        tippe(maske("trainingBeenden"))
        warte(0.5)
        XCTAssertNil(h.wertung)
    }
    private func verbinde(_ h: HauptController, _ turniere: [Nachricht]) {
        let jetzt = ProcessInfo.processInfo.systemUptime
        h.zentrale.gefunden(r, jetzt)
        h.zentrale.offen(r, jetzt)
        h.zentrale.nachricht(r, ["art": "hallo", "rechner": "Saal 1"], jetzt)
        h.zentrale.nachricht(r, ["art": "stand", "turniere": turniere], jetzt)
    }
}
