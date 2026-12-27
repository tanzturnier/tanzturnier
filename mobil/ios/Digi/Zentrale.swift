// Regeln der Verbindung zu den Turnierrechnern, ohne UIKit und ohne Netz (docs/digitale-wertung.md,
// „Digi-App: Suche und Verbindung“). Gegenstück: mobil/android/…/Zentrale.kt, gleiche Regeln, gleiche Testfälle.
// Zeiten in Sekunden.
import Foundation

let pulsZeit = 1.0
let getrenntZeit = 5.0    // so lange darf ein Rechner schweigen
let bindungZeit = 60.0    // so lange hält eine feste Bindung ohne Kontakt
let pinFrist = 3.0        // so lange wird auf die Antworten aller Rechner gewartet
let nochmalZeit = 2.0

typealias Nachricht = [String: Any]

struct Turnier: Equatable { let name, flaeche, rechner: String }
struct Besitzer: Equatable { let rechner: Rechner; let name: String }

/// Wem das Digi fest gehört. Der Rechner beansprucht es mit jedem Puls, entschieden wird hier: Der erste behält es.
struct Bindung {
    private(set) var besitzer: Besitzer?
    /// Am Digi gelöst, der Rechner weiß es noch nicht.
    private(set) var geloest: Set<String>
    private var kontakt: Double

    init(_ besitzer: Besitzer?, _ geloest: Set<String>, _ jetzt: Double) {
        self.besitzer = besitzer
        self.geloest = geloest
        kontakt = jetzt
    }

    /// Ohne Kontakt ist das Digi nach einer Minute frei; die Bindung lebt wieder auf, wenn sie bis dahin niemand übernimmt.
    func gilt(_ jetzt: Double) -> Bool { besitzer != nil && jetzt - kontakt <= bindungZeit }

    /// true: Dem Rechner noch einmal sagen, dass die Bindung hier gelöst wurde.
    mutating func puls(_ r: Rechner, _ name: String, _ fest: Bool, _ jetzt: Double) -> Bool {
        let meiner = besitzer?.rechner.schluessel == r.schluessel
        if !fest {
            geloest.remove(r.schluessel)
            if meiner { besitzer = nil }
            return false
        }
        if geloest.contains(r.schluessel) { return true }
        // Dasselbe Programm nach einem Neustart auf einem anderen Port: gleiches Zertifikat, der alte Port schweigt.
        let umgezogen = besitzer?.rechner.k == r.k && jetzt - kontakt > getrenntZeit
        if !meiner && !umgezogen && gilt(jetzt) { return false }
        besitzer = Besitzer(rechner: r, name: name)
        kontakt = jetzt
        return false
    }

    mutating func loese() -> Rechner? {
        guard let r = besitzer?.rechner else { return nil }
        geloest.insert(r.schluessel)
        besitzer = nil
        return r
    }
}

/// Ein Treffer auf eine PIN; der `schein` ersetzt sie bei der Anmeldung.
struct Treffer: Equatable { let rechner: Rechner; let name, schein, wr: String; let turniere: [String] }

enum PinErgebnis: Equatable { case einer(Treffer), mehrere([Treffer]), warten(Int), falsch, niemand }

/// Eine PIN geht an alle verbundenen Rechner; hier laufen die Antworten zusammen.
struct PinFrage {
    let nr: Int
    private var offen: Set<String>
    private let beginn: Double
    private var treffer: [Treffer] = []
    private var sperre = 0
    private var geantwortet = false

    init(_ nr: Int, _ offen: Set<String>, _ beginn: Double) { self.nr = nr; self.offen = offen; self.beginn = beginn }

    mutating func antwort(_ schluessel: String, _ t: Treffer?, _ sekunden: Int) {
        guard offen.remove(schluessel) != nil else { return }
        geantwortet = true
        if let t { treffer.append(t) }
        sperre = max(sperre, sekunden)
    }
    mutating func weg(_ schluessel: String) { offen.remove(schluessel) }

    func ergebnis(_ jetzt: Double) -> PinErgebnis? {
        if !offen.isEmpty && jetzt - beginn < pinFrist { return nil }
        if treffer.count == 1 { return .einer(treffer[0]) }
        if treffer.count > 1 { return .mehrere(treffer) }
        if sperre > 0 { return .warten(sperre) }
        return geantwortet ? .falsch : .niemand
    }
}

/// Eigenes Protokoll des Geräts (docs/diagnose.md): Verbindungen, Abbrüche, Fehler. Nie PINs oder Wertungen.
/// Jeder verbundene Turnierrechner bekommt es; was noch keiner hat, überlebt auch einen Neustart der App.
/// `beginn` muss höher sein als jede Nummer eines früheren Starts, sonst hielte der Rechner die Zeilen für bekannt.
final class Geraeteprotokoll {
    static let zeilen = 300
    static let zeichen = 3500  // der Rechner nimmt 8 KB je Nachricht, Umlaute zählen doppelt
    static let nochmal = 10.0
    static let versuche = 3    // ältere Turnierrechner antworten nie

    private var alle: [String]
    private var erste: Int
    private var bestaetigt: Int
    private let uhrzeit: () -> String
    private(set) var stand = 0  // ändert sich mit jeder Zeile und Quittung: Anlass zum Speichern

    init(_ beginn: Int, _ alt: [String] = [], uhrzeit: @escaping () -> String = { "" }) {
        alle = Array(alt.suffix(Self.zeilen))
        erste = beginn
        bestaetigt = beginn - 1
        self.uhrzeit = uhrzeit
    }

    func vermerke(_ text: String) {
        alle.append(String((uhrzeit() + " " + text).trimmingCharacters(in: .whitespaces).prefix(250)))
        if alle.count > Self.zeilen { alle.removeFirst(); erste += 1 }
        stand += 1
    }

    /// Die nächsten Zeilen nach `bis`, höchstens so viele, wie in eine Nachricht passen.
    func nach(_ bis: Int) -> (ab: Int, zeilen: [String])? {
        let ab = max(bis + 1, erste)
        var platz = Self.zeichen
        let teil = Array(alle.dropFirst(ab - erste).prefix { platz -= $0.count + 3; return platz >= 0 })
        return teil.isEmpty ? nil : (ab, teil)
    }

    /// Nummer der letzten Zeile. Mehr kann kein Rechner bestätigen; die Nummer kommt aus dem Netz.
    var letzte: Int { erste + alle.count - 1 }

    func quittiert(_ bis: Int) { if bis > bestaetigt { bestaetigt = bis; stand += 1 } }
    func ungesendet() -> [String] { Array(alle.dropFirst(max(0, bestaetigt + 1 - erste))) }
}

/// Was die Startseite zeigt.
struct Startbild: Equatable {
    let wr: String?          // fest zugeordneter Wertungsrichter
    let turniere: [Turnier]
    let rechner: [String]    // verbundene Turnierrechner
    let fest: String?        // fest gebunden an
    let name: String
}

/// Netz, Speicher und Bildschirm; in den Tests ein Merkzettel.
protocol Umgebung: AnyObject {
    func verbinde(_ r: Rechner)
    func trenne(_ r: Rechner)
    func sende(_ r: Rechner, _ n: Nachricht)
    /// Angaben zum Gerät für `stand`: system, app, ip, wlan, signal, akku, laedt.
    func geraet() -> Nachricht
    func merkeBindung(_ b: Besitzer?, _ geloest: Set<String>)
    func merkeName(_ name: String)
    func merkeWertung(_ r: Rechner?)
    func oeffneWertung(_ r: Rechner, _ schein: String?)
    func zeigeStart()
    func holeAuftrag()
    func pinErgebnis(_ e: PinErgebnis)
}

final class Zentrale {
    private final class Verbindung {
        var adressen: [Rechner]
        var nr = 0
        var offen = false
        var verbindet = false
        var gefunden = true          // antwortet noch auf die Suche
        var kontakt = 0.0
        var naechster = 0.0
        var name = ""
        var turniere: [Turnier] = []
        var wr: String?
        var bereit = false
        var freigaben: String?
        var gesendet: NSDictionary?
        var protokollBis = 0           // letzte bestätigte Zeile
        var protokollUm: Double?       // unbeantwortet seit, nil = nichts unterwegs
        var protokollVersuche = 0
        init(_ r: Rechner) { adressen = [r] }
        var rechner: Rechner { adressen[nr % adressen.count] }
    }

    let digi: String
    private(set) var name: String
    /// Rechner der laufenden Wertung; nil = Startseite.
    private(set) var wertung: Rechner?
    private(set) var bindung: Bindung
    private unowned let u: Umgebung
    private let geheimnis: String
    private let protokoll: Geraeteprotokoll
    private var v: [(s: String, x: Verbindung)] = [] // in der Reihenfolge des Findens
    private var frage: PinFrage?
    private var ohnePin = false       // die laufende Frage kommt vom fest zugeordneten Digi selbst
    private var naechsteOhnePin = 0.0
    private var nummer = 0

    init(_ u: Umgebung, geheimnis: String, name: String, besitzer: Besitzer?, geloest: Set<String>, laufend: Rechner?, jetzt: Double,
         protokoll: Geraeteprotokoll = Geraeteprotokoll(1)) {
        self.u = u
        self.protokoll = protokoll
        self.geheimnis = geheimnis
        self.name = name
        digi = digiId(geheimnis)
        wertung = laufend
        bindung = Bindung(besitzer, geloest, jetzt)
        for r in [laufend, besitzer?.rechner].compactMap({ $0 }) where verbindung(r) == nil {
            let x = Verbindung(r)
            x.gefunden = false
            v.append((r.schluessel, x))
        }
    }

    private func verbindung(_ r: Rechner) -> Verbindung? { v.first { $0.s == r.schluessel }?.x }
    var verbunden: Bool { v.contains { $0.x.offen } }
    /// Unter welcher Adresse derselbe Rechner gerade antwortet.
    func aktuell(_ r: Rechner) -> Rechner { verbindung(r)?.rechner ?? r }

    // MARK: Suche

    func gefunden(_ r: Rechner, _ jetzt: Double) {
        if let x = verbindung(r) {
            x.gefunden = true
            if !x.adressen.contains(r) { x.adressen.append(r) }
        } else { v.append((r.schluessel, Verbindung(r))) }
        verbindeFaellige(jetzt)
    }

    /// Meldet sich auf die Suche nicht mehr. Eine stehende Verbindung bleibt, sie weiß es besser.
    func verschwunden(_ r: Rechner) { verbindung(r)?.gefunden = false; raeumeAuf() }

    private func raeumeAuf() {
        let bleibt = [wertung?.schluessel, bindung.besitzer?.rechner.schluessel]
        v.removeAll { !$0.x.gefunden && !$0.x.offen && !$0.x.verbindet && !bleibt.contains($0.s) }
    }

    // MARK: Verbindungen

    private func verbindeFaellige(_ jetzt: Double) {
        for (s, x) in v {
            if x.offen || x.verbindet || jetzt < x.naechster || (wertung != nil && wertung?.schluessel != s) { continue }
            x.verbindet = true
            x.kontakt = jetzt
            u.verbinde(x.rechner)
        }
    }

    func offen(_ r: Rechner, _ jetzt: Double) {
        guard let x = verbindung(r), x.verbindet, x.rechner == r else { return }
        x.verbindet = false
        x.offen = true
        x.kontakt = jetzt
        x.protokollUm = nil
        x.protokollVersuche = 0
        protokoll.vermerke("Verbunden mit \(r.adresse)")
        var n = stand(jetzt)
        x.gesendet = n as NSDictionary
        n["art"] = "hallo"
        n["version"] = 1
        n["geraet"] = kennungFuer(geheimnis, r.k)
        u.sende(r, n)
    }

    func getrennt(_ r: Rechner, _ jetzt: Double) {
        guard let x = verbindung(r), x.rechner == r, x.offen || x.verbindet else { return }
        if x.offen {
            protokoll.vermerke("Verbindung zu \(r.adresse) (\(x.name)) verloren" + (wertung == nil ? "" : ", während der Wertung"))
        } else if x.protokollVersuche >= 0 { // einmal, nicht im Takt der Versuche
            x.protokollVersuche = -1
            protokoll.vermerke("\(r.adresse) nicht erreichbar")
        }
        if !x.offen { x.nr += 1 } // nächste Adresse desselben Rechners versuchen
        beende(r.schluessel, x)
        x.naechster = jetzt + nochmalZeit
        raeumeAuf()
        pruefeFrage(jetzt)
        if wertung == nil { u.zeigeStart() }
    }

    private func beende(_ s: String, _ x: Verbindung) {
        x.offen = false
        x.verbindet = false
        x.turniere = []
        x.bereit = false
        x.gesendet = nil
        frage?.weg(s)
    }

    private func stand(_ jetzt: Double) -> Nachricht {
        var n = u.geraet()
        n["art"] = "stand"
        n["digi"] = digi
        n["name"] = name
        n["zustand"] = wertung == nil ? "start" : "wertung"
        n["fest"] = geltender(jetzt).map { ["kennung": $0.rechner.k, "rechner": $0.name] as Any } ?? NSNull()
        return n
    }

    private func geltender(_ jetzt: Double) -> Besitzer? { bindung.gilt(jetzt) ? bindung.besitzer : nil }

    /// Meldet jede Änderung allen verbundenen Rechnern, auch bei fester Bindung: Jeder sieht alle Digis.
    private func meldeStand(_ jetzt: Double) {
        let n = stand(jetzt)
        for (_, x) in v where x.offen && x.gesendet != n as NSDictionary { x.gesendet = n as NSDictionary; u.sende(x.rechner, n) }
    }

    func takt(_ jetzt: Double) {
        for (_, x) in v {
            if (x.offen || x.verbindet) && jetzt - x.kontakt > getrenntZeit {
                let r = x.rechner
                if x.offen { protokoll.vermerke("\(r.adresse): \(Int(jetzt - x.kontakt)) s keine Antwort") }
                u.trenne(r)
                getrennt(r, jetzt)
            } else if x.offen {
                u.sende(x.rechner, ["art": "puls"])
                sendeProtokoll(x, jetzt)
            }
        }
        verbindeFaellige(jetzt)
        meldeStand(jetzt)
        pruefeFrage(jetzt)
        beginneOhnePin(jetzt)
        if wertung == nil { u.zeigeStart() }
    }

    private func sendeProtokoll(_ x: Verbindung, _ jetzt: Double) {
        if x.protokollVersuche >= Geraeteprotokoll.versuche { return }
        if let um = x.protokollUm, jetzt - um < Geraeteprotokoll.nochmal { return }
        guard let (ab, zeilen) = protokoll.nach(x.protokollBis) else { return }
        x.protokollUm = jetzt
        x.protokollVersuche += 1
        u.sende(x.rechner, ["art": "protokoll", "ab": ab, "zeilen": zeilen])
    }

    // MARK: Nachrichten

    func nachricht(_ r: Rechner, _ n: Nachricht, _ jetzt: Double) {
        guard let x = verbindung(r), x.offen, x.rechner == r else { return }
        x.kontakt = jetzt
        switch n["art"] as? String {
        case "hallo":
            let name = n["rechner"] as? String ?? ""
            x.name = name.isEmpty ? r.adresse : name
        case "stand": uebernimm(x, n, jetzt)
        case "puls":
            let vorher = bindung
            if bindung.puls(r, x.name, n["fest"] as? Bool == true, jetzt) { u.sende(r, ["art": "loesen"]) }
            if bindung.besitzer != vorher.besitzer || bindung.geloest != vorher.geloest {
                u.merkeBindung(bindung.besitzer, bindung.geloest)
                meldeStand(jetzt)
            }
        case "protokoll":
            x.protokollBis = max(x.protokollBis, min(n["bis"] as? Int ?? 0, protokoll.letzte))
            x.protokollUm = nil
            x.protokollVersuche = 0
            protokoll.quittiert(x.protokollBis)
        case "pin":
            guard let nr = frage?.nr, n["nr"] as? Int == nr else { return }
            var t: Treffer?
            if n["gefunden"] as? Bool == true, let schein = n["schein"] as? String, !schein.isEmpty {
                t = Treffer(rechner: r, name: x.name, schein: schein, wr: wrText(n["wr"]) ?? "", turniere: n["turniere"] as? [String] ?? [])
            }
            frage?.antwort(r.schluessel, t, n["sekunden"] as? Int ?? 0)
            pruefeFrage(jetzt)
        default: break
        }
        if wertung == nil { u.zeigeStart() }
    }

    private func uebernimm(_ x: Verbindung, _ n: Nachricht, _ jetzt: Double) {
        x.turniere = (n["turniere"] as? [Nachricht] ?? []).compactMap { t in
            (t["name"] as? String).map { Turnier(name: $0, flaeche: t["flaeche"] as? String ?? "", rechner: x.name) }
        }
        x.wr = wrText(n["wr"])
        x.bereit = n["bereit"] as? Bool == true
        if let neu = n["name"] as? String, !neu.isEmpty, neu != name {
            name = neu
            u.merkeName(name)
            meldeStand(jetzt)
        }
        let alt = x.freigaben
        x.freigaben = n["freigaben"] as? String
        if wertung?.schluessel == x.rechner.schluessel && alt != x.freigaben { u.holeAuftrag() }
        beginneOhnePin(jetzt)
    }

    // MARK: Startseite

    /// Rechner, deren Turniere dieses Digi zeigt: der Besitzer oder, ohne Bindung, alle.
    private func zustaendige(_ jetzt: Double) -> [Verbindung] {
        let nur = geltender(jetzt)?.rechner.schluessel
        return v.filter { $0.x.offen && (nur == nil || $0.s == nur) }.map { $0.x }
    }

    func startbild(_ jetzt: Double) -> Startbild {
        let b = geltender(jetzt)
        return Startbild(wr: b.flatMap { verbindung($0.rechner)?.wr }, turniere: zustaendige(jetzt).flatMap { $0.turniere },
                         rechner: v.filter { $0.x.offen && !$0.x.name.isEmpty }.map { $0.x.name }, fest: b?.name, name: name)
    }

    func pin(_ pin: String, _ jetzt: Double) {
        guard wertung == nil, frage == nil || ohnePin else { return }
        stelle(zustaendige(jetzt).filter { !$0.turniere.isEmpty }, ["art": "pin", "pin": pin], false, jetzt)
    }

    private func beginneOhnePin(_ jetzt: Double) {
        guard wertung == nil, frage == nil, jetzt >= naechsteOhnePin, let b = geltender(jetzt), let x = verbindung(b.rechner),
              x.offen, x.wr != nil, x.bereit else { return }
        naechsteOhnePin = jetzt + getrenntZeit
        stelle([x], ["art": "werten"], true, jetzt)
    }

    private func stelle(_ an: [Verbindung], _ n: Nachricht, _ selbst: Bool, _ jetzt: Double) {
        ohnePin = selbst
        nummer += 1
        frage = PinFrage(nummer, Set(an.map { $0.rechner.schluessel }), jetzt)
        var mitNr = n
        mitNr["nr"] = nummer
        an.forEach { u.sende($0.rechner, mitNr) }
        pruefeFrage(jetzt)
    }

    private func pruefeFrage(_ jetzt: Double) {
        guard let e = frage?.ergebnis(jetzt) else { return }
        frage = nil
        if case .einer(let t) = e { beginne(t, jetzt); return }
        switch e {
        case .falsch: protokoll.vermerke("Anmeldung gescheitert: Falsch")
        case .niemand: protokoll.vermerke("Anmeldung gescheitert: Niemand")
        case .warten: protokoll.vermerke("Anmeldung gescheitert: Warten")
        default: break
        }
        if !ohnePin { u.pinErgebnis(e) }
    }

    /// Ab hier spricht die App nur noch mit diesem Rechner, bis die Runde fertig ist.
    func beginne(_ t: Treffer, _ jetzt: Double) {
        guard wertung == nil, let x = verbindung(t.rechner) else { return }
        frage = nil
        wertung = t.rechner
        protokoll.vermerke("Wertung begonnen bei \(t.rechner.adresse) (\(t.name))")
        u.merkeWertung(t.rechner)
        for (s, y) in v where y !== x && (y.offen || y.verbindet) {
            if y.offen { u.sende(y.rechner, ["art": "tschuess", "bei": t.name]) }
            u.trenne(y.rechner)
            beende(s, y)
        }
        meldeStand(jetzt)
        u.oeffneWertung(t.rechner, t.schein)
    }

    /// Die Seite ist fertig (oder die Turnierleitung verlässt sie): wieder mit allen sprechen.
    func zurueck(_ jetzt: Double) {
        guard wertung != nil else { return }
        wertung = nil
        protokoll.vermerke("Wertung beendet")
        u.merkeWertung(nil)
        v.forEach { $0.x.naechster = 0 }
        naechsteOhnePin = jetzt + nochmalZeit // der Rechner braucht einen Moment, bis er die Runde als fertig kennt
        meldeStand(jetzt)
        verbindeFaellige(jetzt)
        u.zeigeStart()
    }

    func loeseBindung(_ jetzt: Double) {
        guard let r = bindung.loese() else { return }
        u.merkeBindung(nil, bindung.geloest)
        if verbindung(r)?.offen == true { u.sende(r, ["art": "loesen"]) }
        meldeStand(jetzt)
        if wertung == nil { u.zeigeStart() }
    }

    private func wrText(_ x: Any?) -> String? {
        guard let m = x as? Nachricht else { return nil }
        let t = [m["kennung"] as? String, m["name"] as? String].compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: " – ")
        return t.isEmpty ? nil : t
    }
}
