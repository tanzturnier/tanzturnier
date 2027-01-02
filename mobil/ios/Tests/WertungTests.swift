import XCTest
@testable import Digi

/// Dateien aus dem Projekt, die beide Apps und die Webseite teilen.
private func gemeinsam(_ pfad: String) -> Data {
    var u = URL(fileURLWithPath: #filePath)
    for _ in 0..<4 { u.deleteLastPathComponent() }
    return try! Data(contentsOf: u.appendingPathComponent(pfad))
}
private func json(_ d: Data) -> Nachricht { try! JSONSerialization.jsonObject(with: d) as! Nachricht }

/// Gegenstück: mobil/android/…/WertungTest.kt, gleiche Fälle aus denselben Dateien. Gespeichert wird in echten Dateien.
final class WertungTests: XCTestCase {
    private var ordner = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent(UUID().uuidString)
    override func tearDown() { try? FileManager.default.removeItem(at: ordner) }
    private func neueAblage() -> Dateiablage { Dateiablage(ordner.appendingPathComponent(UUID().uuidString)) }

    func testRegeln() {
        let faelle = liste(json(gemeinsam("tests/digi-regeln.json"))["faelle"]).map { karte($0)! }
        let texte = Texte(gemeinsam("mobil/gemeinsam/wertung.json"))
        for f in faelle {
            let r = karte(f["runde"]).map { Runde($0) }, b = karte(f["bogen"]).map { Bogen($0) }, tanz = zahl(f["tanz"]) ?? 0
            let ist: Any
            switch wort(f["op"]) {
            case "pruefsumme": ist = Regeln.pruefsumme([(r!, b!)]) ?? -1
            case "pruefsummeAjs":
                let n = liste(f["runden"]).count
                let runden = liste(f["runden"]).map { Runde(karte($0)!.merging(["taenzeGesamt": n]) { _, x in x }) }
                let boegen = liste(f["boegen"]).map { x -> Bogen in let y = Bogen(karte(x)!); y.abgesendet = true; return y }
                ist = Regeln.pruefsumme(Array(zip(runden, boegen))) ?? -1
            case "kreuzStand": let s = Regeln.kreuzStand(r!, b!, tanz); ist = ["n": s.n, "v": s.v, "ok": s.ok] as Nachricht
            case "platzStand":
                let s = Regeln.platzStand(r!, b!, tanz)
                ist = ["n": s.n, "vergeben": s.vergeben, "doppelt": s.doppelt, "fehlt": s.fehlt, "ok": s.ok] as Nachricht
            case "platzAussage": ist = texte.text("de", Regeln.platzStand(r!, b!, tanz).aussage)
            case "fest": ist = r!.taenze.indices.map { Regeln.istFest(r!, b!, $0) }
            case "offenerTanz": ist = Regeln.offenerTanz(r!, b!, zahl(f["ab"])!)
            case "ajsHeat": ist = Regeln.ajsHeat(r!, b!)
            case "ajsOffen": ist = Regeln.ajsOffen(r!, b!, Regeln.heats(r!, 0)[zahl(f["heat"])!]).map { [$0.nr, $0.k + 1] }
            case "kreuz": Regeln.wechsleKreuz(r!, b!, 0, zahl(f["nr"])!); ist = [b!.werte[0], b!.lifts] as [Any]
            case "lift": Regeln.wechsleLift(r!, b!, 0, zahl(f["nr"])!); ist = [b!.werte[0], b!.lifts] as [Any]
            case "ajsUnklar": ist = Regeln.ajsUnklar(r!, b!).map { [$0.k + 1, $0.wert, $0.nummern, $0.waehlen] as [Any] }
            case "ajsWaehle":
                Regeln.ajsWaehle(r!, b!, Regeln.ajsUnklar(r!, b!)[0], zahlen(f["nummern"]))
                ist = [b!.werte, b!.werte2]
            case "ajsBelegt": ist = Regeln.ajsBelegt(r!, b!, AjsFeld(nr: zahl(f["nr"])!, k: zahl(f["spalte"])! - 1), zahl(f["wert"])!)
            case "ajsAusreisser": ist = Regeln.ajsAusreisser(r!, b!).map { [$0.nr, $0.k + 1] }
            case "ajsBekannt": ist = r!.bekannt
            case "ajsTeile": ist = Regeln.ajsTeile(r!.ajs!)
            case "unterschrift": ist = Regeln.unterschriftGueltig(tafel(f["striche"]))
            case "punktsummen": ist = Regeln.punktsummen(r!, b!)
            case "punkteOffen": ist = Regeln.punkteOffen(r!, b!).map { [$0.nr, $0.gebiet] }
            case "punktvorschlag": let x = Regeln.punktvorschlag(r!, b!); ist = ["werte": x.werte, "gleich": x.gleich] as Nachricht
            case "punktmaengel": ist = Regeln.punktmaengel(r!, b!).map { texte.text("de", $0) }
            case "abweichungen": ist = Regeln.abweichungen(r!, b!).map { texte.text("de", $0) }
            case "kreuzhinweise": ist = Regeln.kreuzhinweise(r!, b!, tanz).map { texte.text("de", $0) }
            case "absendefrage":
                let x = Regeln.absendefrage(r!, b!, liste(f["warnungen"]).map { wort($0) })
                ist = ["pruefen": x.pruefen, "zeilen": x.zeilen.map { texte.text("de", $0) }] as Nachricht
            case "maengel": ist = Regeln.maengel(r!, b!).map { texte.text("de", $0) }
            case "uebernimmPunkte": Regeln.uebernimmPunkte(r!, b!); ist = b!.werte
            case "uebernimmMerk": Regeln.uebernimmMerk(r!, b!, tanz, zahl(f["punkte"])!); ist = b!.werte[tanz]
            case "gleicheAb":
                let hinweis = b!.gleicheAb(r!) ?? ""
                ist = ["hinweis": hinweis, "werte": b!.werte, "revision": b!.revision, "abgesendet": b!.abgesendet,
                       "ausstehend": b!.ausstehend, "fest": b!.fest, "unterschrift": b!.unterschrift] as Nachricht
            case "auffuellbar": ist = Regeln.auffuellbar(r!, b!, tanz)
            case "merken":
                let nr = zahl(f["nr"])!
                var folge = [b!.merkpunkte(tanz, nr)]
                for _ in 0..<zahl(f["mal"])! { b!.merkeWeiter(tanz, nr); folge.append(b!.merkpunkte(tanz, nr)) }
                ist = ["folge": folge, "merk": b!.merk, "werte": b!.werte, "revision": b!.revision] as Nachricht
            default: XCTFail("unbekannt: \(wort(f["op"]))"); continue
            }
            XCTAssertEqual(jsonText(ist), jsonText(f["erwartet"]), "\(wort(f["op"])): \(wort(f["name"]))")
        }
        XCTAssertGreaterThanOrEqual(faelle.count, 63)
    }

    func testAblauf() {
        let datei = json(gemeinsam("tests/digi-ablauf.json"))
        let faelle = liste(datei["faelle"]).map { karte($0)! }
        for f in faelle { Spiel(karte(datei["runden"])!, neueAblage(), wort(f["name"])).spiele(liste(f["schritte"]).map { liste($0) }) }
        XCTAssertGreaterThanOrEqual(faelle.count, 69)
    }

    func testDateienUeberstehenSchaeden() throws {
        let w = ordner.appendingPathComponent("a")
        let a = Dateiablage(w)
        XCTAssertTrue(a.schreib("r/4/bogen//x..y", ["n": 1, "t": [[1, 2]]]))
        XCTAssertTrue(a.schreib("r/4/bogen/v 1/k", ["n": 2]))
        XCTAssertEqual(jsonText(a.lies("r/4/bogen//x..y")), jsonText(["n": 1, "t": [[1, 2]]] as Nachricht))
        XCTAssertEqual(a.namen("r/4/bogen//"), ["r/4/bogen//x..y"])
        XCTAssertEqual(a.namen("r/4/bogen/v 1/"), ["r/4/bogen/v 1/k"])
        XCTAssertNil(a.lies("r/4/bogen/v2/k"))
        // Abgerissen beim Schreiben: Der alte Inhalt gilt weiter.
        let datei = w.appendingPathComponent("_r/_4/_bogen/_v%201/_k.json")
        try Data("{\"n\":".utf8).write(to: datei.appendingPathExtension("neu"))
        XCTAssertEqual(zahl(a.lies("r/4/bogen/v 1/k")?["n"]), 2)
        XCTAssertEqual(a.namen("r/4/bogen/v 1/").count, 1)
        try Data("kein JSON".utf8).write(to: datei)
        XCTAssertNil(a.lies("r/4/bogen/v 1/k"))
        // Kein Platz oder keine Rechte: Es wird gemeldet, nicht verschwiegen.
        let zu = w.appendingPathComponent("datei")
        try Data().write(to: zu)
        XCTAssertFalse(Dateiablage(zu).schreib("a", ["n": 1]))
    }

    func testAltesVerschwindetUngesendetesBleibt() {
        let a = neueAblage()
        _ = a.schreib("r/4/bogen/v/da", ["revision": 2, "gesendet": 2])
        _ = a.schreib("r/4/bogen/v/offen", ["revision": 2, "gesendet": 1])
        _ = a.schreib("r/sitzung", ["sitzung": "s"])
        a.raeumeAuf(Date().addingTimeInterval(86_400))
        XCTAssertEqual(a.namen("r/4/bogen/v/").count, 2)
        a.raeumeAuf(Date().addingTimeInterval(40 * 86_400))
        XCTAssertEqual(a.namen("r/4/bogen/v/"), ["r/4/bogen/v/offen"])
        XCTAssertNotNil(a.lies("r/sitzung"))
    }

    /// Entwürfe aus dem Speicher der alten Webseite: nur Ungesendetes, mit Runde und Veranstaltung.
    func testAltbestand() {
        let a = neueAblage()
        let zu = #""runde":{"veranstaltung":"v1","turnierId":7,"runde":0,"tanz":null,"abdruck":"[\"kreuze\",[11,12,13],[\"Tango\",\"Quickstep\"]]"}"#
        let alt = [
            "tz-digi-bogen:4:k": #"{"werte":[[1,0,0],[0,0,0]],"revision":3,"gesendet":2,\#(zu)}"#,
            "tz-digi-bogen:4:da": #"{"werte":[[1,0,0],[0,0,0]],"revision":3,"gesendet":3,\#(zu)}"#,
            "tz-digi-bogen:4:kaputt": "{", "tz-digi-schrift": "2",
            "tz-digi-wr": #"{"id":4,"kennung":"A","name":"Erika Muster"}"#, "tz-digi-sitzung": #""s""#, "tz-digi-aktiv": #""k""#,
        ]
        XCTAssertEqual(Altbestand.uebernimm(alt, a, "r"), 1)
        XCTAssertEqual(Altbestand.uebernimm(alt, a, "r"), 0)
        let b = Bogen(a.lies("r/4/bogen/v1/k")!)
        XCTAssertEqual(b.werte, [[1, 0, 0], [0, 0, 0]])
        XCTAssertEqual(b.abdruck, Runde(karte(karte(json(gemeinsam("tests/digi-ablauf.json"))["runden"])!["k"])!).abdruck)
        XCTAssertTrue(b.offen)
        XCTAssertEqual(wort(a.lies("r/sitzung")?["sitzung"]), "s")
        XCTAssertNil(a.lies("r/4/bogen/v1/da"))
    }

    /// Ein Bogen ohne Merkpunkte sieht gespeichert aus wie bisher; mit ihnen übersteht er Schreiben und Lesen.
    func testMerkpunkteWerdenGespeichert() {
        let a = neueAblage()
        let b = Bogen([[1, 0]], [])
        XCTAssertNil(b.alsJson["merk"])
        for _ in 0..<3 { b.merkeWeiter(1, 12) }
        XCTAssertTrue(a.schreib("b", b.alsJson))
        let neu = Bogen(a.lies("b")!)
        XCTAssertEqual(neu.merk, ["1:12": 3])
        XCTAssertEqual(neu.werte, [[1, 0]])
        XCTAssertEqual(neu.revision, 0)
        XCTAssertFalse(neu.offen, "nichts zu senden")
        neu.merkeWeiter(1, 12)
        XCTAssertNil(neu.alsJson["merk"])
    }

    func testTexte() {
        let t = Texte(gemeinsam("mobil/gemeinsam/wertung.json"))
        XCTAssertEqual(t.text("de", Satz("kreuze", 2, 3).bei(Tanz(["name": "Tango", "nameEn": "Tango"]))), "Tango: 2 von 3 Kreuzen")
        XCTAssertEqual(t.text("en", Satz("fehlerAllgemein", .satz(Satz("f_abgesendet", .wort("x"))))),
                       "Error: The marks have already been submitted. Changes only after release at the competition computer.")
        XCTAssertEqual(t.text("de", Satz("fehlerAllgemein", .satz(Satz("f_neu", .wort("vom Rechner {0}"))))), "Fehler: vom Rechner {0}")
    }
}

private func jsonText(_ x: Any?) -> String {
    String(data: try! JSONSerialization.data(withJSONObject: [x ?? NSNull()], options: .sortedKeys), encoding: .utf8)!
}

/// Spielt die Schritte aus tests/digi-ablauf.json: Netz, Zeit und Bildschirm sind nachgestellt.
private final class Spiel: Wertungsumgebung {
    private struct Anfrage { let was: String; let koerper: Nachricht?; let fertig: (Antwort) -> Void }
    private let runden: Nachricht
    private let ablage: Ablage
    private let fall: String
    private(set) var jetzt = 0.0
    private var an = true
    private var offen: [Anfrage] = []
    private var dialog: Rueckfrage?
    private var start: Any = "-"
    private var w: Wertung!
    private let texte = Texte(gemeinsam("mobil/gemeinsam/wertung.json"))

    init(_ runden: Nachricht, _ ablage: Ablage, _ fall: String) { self.runden = runden; self.ablage = ablage; self.fall = fall; neu() }
    private func neu() { start = "-"; dialog = nil; offen = []; w = Wertung(self, ablage, rechner: "r", geraet: "G", geraetesprache: "de") }
    func zeichne() {}
    func frage(_ f: Rueckfrage) { dialog = f }
    func zurStartseite(_ text: Satz?) {
        XCTAssertEqual(start as? String, "-", "\(fall): einmal")
        start = text.map { $0.schluessel } ?? NSNull()
    }
    func anfrage(_ methode: String, _ pfad: String, _ koerper: Nachricht?, _ sitzung: String?, _ fertig: @escaping (Antwort) -> Void) {
        XCTAssertEqual(pfad != "anmelden", sitzung != nil, "\(fall): \(pfad) braucht eine Sitzung")
        // Auch der nachgestellte Rechner bekommt, was über das Netz ginge.
        offen.append(Anfrage(was: "\(methode) \(pfad.components(separatedBy: "?")[0])", koerper: koerper.map { json(jsonDaten($0)!) }, fertig: fertig))
        if !an { keineAntwort() }
    }
    private func keineAntwort() { while !offen.isEmpty { offen.removeFirst().fertig(Antwort(status: 0)) } }

    private func runde(_ x: Any) -> Nachricht {
        if let teile = x as? [Any] { return karte(runden[wort(teile[0])])!.merging(karte(teile[1])!) { _, b in b } }
        return karte(runden[wort(x)])!
    }

    func spiele(_ schritte: [[Any]]) {
        for (i, s) in schritte.enumerated() where !schritt(s, "\(fall), Schritt \(i + 1) \(jsonText(s))") { return }
    }
    /// false: Der Fall ist nicht mehr sinnvoll fortzusetzen.
    private func schritt(_ s: [Any], _ wo: String) -> Bool {
        func n(_ i: Int) -> Int { zahl(s[i])! }
        switch wort(s[0]) {
        case "start": w.starte(s[1] as? String)
        case "neu": neu()
        case "neustart": neu(); w.starte(nil)
        case "schliesse": w.schliesse()
        case "antwort":
            guard let i = offen.firstIndex(where: { $0.was.hasSuffix(wort(s[1])) }) else { XCTFail("\(wo): nur offen \(offen.map(\.was))"); return false }
            let a = offen.remove(at: i)
            var j = karte(s[3])!
            if j["runden"] != nil { j["runden"] = liste(j["runden"]).map { runde($0) } }
            a.fertig(n(2) < 0 ? Antwort(status: 0, fremd: true) : Antwort(status: n(2), json: j))
        case "netz": an = wort(s[1]) == "an"; if !an { keineAntwort() }
        case "zeit": jetzt = ((jetzt * 1000).rounded() + Double(n(1))) / 1000; w.takt()
        case "kreuz": w.kreuz(n(1))
        case "platz": w.platz(n(1), n(2))
        case "merke": w.merke(n(1))
        case "merkKreuze": w.merkKreuze(n(1))
        case "paarFehlt": w.paarFehlt()
        case "nummer":
            guard let feld = dialog?.nummer else { XCTFail("\(wo): kein Nummernfeld"); return false }
            wort(s[1]).forEach { feld.ziffer(Int(String($0))!) }
        case "ajsGanze": w.ajsTippeGanze(n(1))
        case "ajsTeil": w.ajsTippeTeil(n(1))
        case "liftWerten": w.liftWerten()
        case "lift": w.lift(n(1))
        case "feld": w.waehleFeld(AjsFeld(nr: n(1), k: wahr(s[2]) ? 1 : 0))
        case "punktfeld": w.waehlePunktfeld(Punktfeld(nr: n(1), gebiet: n(2)))
        case "punkte": zahlen(s[1]).forEach { w.punkte($0) }
        case "punkteWeiter": w.punkteWeiter()
        case "punkteAendern": w.aenderePunkte()
        case "heat": w.waehleHeat(n(1))
        case "bestaetige": w.bestaetige()
        case "unterschreibe": w.unterschreibe(tafel(s[1]))
        case "absenden": w.frageAbsenden()
        case "fertig": w.kehreZurueck()
        case "zurueck": w.geheZurueck()
        case "knopf":
            guard let k = dialog?.knoepfe.first(where: { $0.text.schluessel == wort(s[1]) }) else { XCTFail("\(wo): kein solcher Knopf"); return false }
            dialog = nil
            k.tu()
        case "pin": wort(s[1]).forEach { w.ziffer(Int(String($0))!) }
        case "neuAnmelden": w.neuAnmelden()
        case "abmelden": w.abmelden()
        case "tanz": w.waehleTanz(n(1))
        case "zumStart": w.zeigeStart()
        case "naechste": w.naechsteRunde()
        case "sprache": w.sprache = wort(s[1])
        case "soll": for (k, soll) in karte(s[1])! { pruefe(k, soll, wo) }
        default: XCTFail("\(wo): unbekannter Schritt"); return false
        }
        return true
    }

    private func pruefe(_ k: String, _ soll: Any, _ wo: String) {
        let r = w.gezeigteRunde
        let b = r.flatMap { $0.bekannt ? w.bogen($0) : nil }
        if k == "koerper" {
            let ist = offen.last?.koerper ?? [:]
            for (f, x) in karte(soll)! { XCTAssertEqual(jsonText(ist[f]), jsonText(x), "\(wo): koerper.\(f)") }
            return
        }
        let ist: Any?
        switch k {
        case "ansicht": ist = w.ansicht.rawValue
        case "offen": ist = offen.map(\.was)
        case "start": ist = start
        case "freigabe": ist = r?.freigabe
        case "naechste": ist = w.hatNaechste
        case "tanz": ist = w.tanz
        case "heat": ist = w.heat
        case "feld": ist = w.feld.map { [$0.nr, $0.k == 1] as [Any] }
        case "punktfeld": ist = w.punktfeld.map { [$0.nr, $0.gebiet] }
        case "punkte": ist = b?.punkte
        case "werte": ist = b?.werte
        case "merk": ist = b?.merk
        case "lifts": ist = b?.lifts
        case "ajsGanze": ist = w.feld.map { w.ajsGanze($0) }
        case "liftAn": ist = w.liftAn
        case "fest": ist = b?.fest
        case "revision": ist = b?.revision
        case "gesendet": ist = b?.gesendet
        case "wartetext": ist = w.wartetext.schluessel
        case "abgesendet": ist = b?.abgesendet
        case "rest": ist = w.restBisRueckkehr
        case "kannZurueck": ist = w.kannZurueck
        case "summe": ist = r.flatMap { w.summe($0) } != nil
        case "uhr": ist = w.uhr?.text
        case "dialog": ist = dialog?.titel.schluessel
        case "hauptknopf": ist = dialog?.knoepfe.first { $0.art == .haupt }?.text.schluessel
        case "dialogzeilen": ist = dialog?.zeilen.map(\.schluessel)
        case "dialogtexte": ist = dialog?.zeilen.map { texte.text("de", $0) }
        case "hinweis": ist = r.flatMap { w.hinweis($0) }?.schluessel
        case "warnung": ist = w.warnung?.schluessel
        case "tippGesperrt": ist = w.tippGesperrt
        case "verbindung": ist = w.verbindungstext.schluessel
        case "meldung": ist = w.meldung?.schluessel
        case "version": ist = w.versionstext?.schluessel
        case "sprache": ist = w.sprache
        case "wr": ist = w.wr?.name
        case "kannBestaetigen": ist = w.kannBestaetigen
        case "kannAbsenden": ist = w.kannAbsenden
        case "letzterHeat": ist = w.letzterHeat
        case "unterschriftFehlt": ist = w.unterschriftFehlt
        default: XCTFail("\(wo): unbekannte Prüfung \(k)"); return
        }
        XCTAssertEqual(jsonText(ist), jsonText(soll), "\(wo): \(k)")
    }
}
