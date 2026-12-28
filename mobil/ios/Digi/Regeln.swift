// Regeln einer Wertung ohne UIKit und ohne Netz: Runde und Bogen wie in /api/digi/v1/auftrag, gültige Kreuzzahl, Plätze,
// Bestätigung, Punkte je Wertungsgebiet, AJS, Unterschrift, Prüfsumme (docs/digitale-wertung.md). Vorlage: src/server/web/digi/digi.js.
// Gegenstück: mobil/android/…/Regeln.kt, gleiche Regeln; gemeinsame Testfälle: tests/digi-regeln.json.
import CryptoKit
import Foundation

/// Ein eingesetzter Wert: Zahl, Text oder selbst wieder ein Satz.
enum Wert: Equatable {
    case zahl(Int), wort(String)
    indirect case satz(Satz)
}

/// Ein Text der Wertungsmaske: Schlüssel aus mobil/gemeinsam/wertung.json, eingesetzte Werte, davor bei Bedarf der Tanz.
struct Satz: Equatable {
    let schluessel: String
    let werte: [Wert]
    var tanz: Tanz?
    init(_ schluessel: String, _ werte: Wert...) { self.schluessel = schluessel; self.werte = werte }
    init(_ schluessel: String, _ zahlen: Int...) { self.schluessel = schluessel; werte = zahlen.map { .zahl($0) } }
    init(_ schluessel: String) { self.schluessel = schluessel; werte = [] }
    func bei(_ t: Tanz) -> Satz { var s = self; s.tanz = t; return s }
}

// Lesen von JSON: Was fehlt oder nicht passt, wird leer.
func zahl(_ x: Any?) -> Int? { (x as? NSNumber)?.intValue ?? x as? Int }
func wort(_ x: Any?) -> String { x as? String ?? "" }
func liste(_ x: Any?) -> [Any] { x as? [Any] ?? [] }
func zahlen(_ x: Any?) -> [Int] { liste(x).compactMap { zahl($0) } }
func tafel(_ x: Any?) -> [[Int]] { liste(x).map { zahlen($0) } }
func karte(_ x: Any?) -> Nachricht? { x as? Nachricht }
func wahr(_ x: Any?) -> Bool { x as? Bool ?? false }
/// Gleicher Inhalt ergibt gleiche Daten.
func jsonDaten(_ n: Nachricht) -> Data? { JSONSerialization.isValidJSONObject(n) ? try? JSONSerialization.data(withJSONObject: n, options: .sortedKeys) : nil }

struct Tanz: Equatable {
    let name: String
    let nameEn: String
    let gruppen: [[Int]]
    let ausgefallen: Set<Int>
    let stand: Int?
    /// Finale mit Solotänzen: erst solo, dann in der Gruppe, eine Wertung.
    let solo: Bool
    init(_ n: Nachricht) {
        name = wort(n["name"]); nameEn = wort(n["nameEn"]); gruppen = tafel(n["gruppen"]); ausgefallen = Set(zahlen(n["ausgefallen"])); stand = zahl(n["stand"]); solo = wahr(n["solo"])
    }
}

struct AjsVorgabe {
    struct Komponente { let kuerzel: String; let name: String }
    let verfahren: String
    let min: Int
    let max: Int
    let schritt: Int
    let solo: Bool
    let nurPraesentation: Bool
    /// Je Wert die Komponenten, die er umfasst.
    let komponenten: [[Komponente]]
    init(_ n: Nachricht) {
        verfahren = wort(n["verfahren"]); min = zahl(n["min"]) ?? 0; max = zahl(n["max"]) ?? 0; schritt = zahl(n["schritt"]) ?? 0
        solo = wahr(n["solo"]); nurPraesentation = wahr(n["nurPraesentation"])
        let k = liste(n["komponentenNamen"]).map { w in liste(w).compactMap { karte($0) }.map { Komponente(kuerzel: wort($0["kuerzel"]), name: wort($0["name"])) } }
        komponenten = k.isEmpty ? liste(n["komponenten"]).map { [Komponente(kuerzel: wort($0), name: "")] } : k
    }
}

/// Wertungsgebiet einer Formationsrunde; `nullErlaubt` = 0 Punkte erlaubt (Lift).
struct Gebiet {
    let kuerzel: String
    let name: String
    let nullErlaubt: Bool
    init(_ n: Nachricht) { kuerzel = wort(n["kuerzel"]); name = wort(n["name"]); nullErlaubt = wahr(n["null"]) }
}

/// Eine freigegebene Runde, bei absoluter Wertung ein einzelner Tanz.
final class Runde {
    let freigabe: String, turnierId: Int, runde: Int, tanz: Int?
    let passt: Bool, fertig: Bool, art: String
    let turnier: String, turnierEn: String, name: String, nameEn: String, starter: String, starterEn: String
    let startnummern: [Int], taenze: [Tanz], kreuzvorgabe: Int, kreuzzahlFest: Bool, mehrereLetzte: Bool, lift: Bool, ajs: AjsVorgabe?, unterschrift: Bool, taenzeGesamt: Int, uhrRest: Int?
    /// WDSF 7.17: Gedächtnisstütze je Paar und Tanz, siehe `Bogen.merk`. 7.21: Ein Paar, das auf dem Bogen fehlt, lässt sich melden.
    /// `mehrereLetzte`: WDSF 7.20, TSO F I 6.7.5. `lift`: DTV, in jeder Runde erkennt der Wertungsrichter einen Lift und wertet „L“ (TSO F I 6.7.2), siehe `Bogen.lifts`.
    let merkpunkte: Bool, paarMelden: Bool
    /// Formation: Diese Gebiete bepunktet der Wertungsrichter vor den Kreuzen oder Plätzen; sonst leer.
    let gebiete: [Gebiet], punkteMax: Int
    /// Startfolge der Punkteingabe.
    let folge: [Int]
    /// Stand des Bogens am Turnierrechner.
    let bogen: Nachricht?

    init(_ n: Nachricht) {
        freigabe = wort(n["freigabe"]); turnierId = zahl(n["turnierId"]) ?? 0; runde = zahl(n["runde"]) ?? 0; tanz = zahl(n["tanz"])
        passt = wahr(n["passt"]); fertig = wahr(n["rundeFertig"]); art = wort(n["art"])
        turnier = wort(n["turnier"]); turnierEn = wort(n["turnierEn"]); name = wort(n["rundenName"]); nameEn = wort(n["rundenNameEn"])
        starter = wort(n["starter"]); starterEn = wort(n["starterEn"])
        startnummern = zahlen(n["startnummern"]); taenze = liste(n["taenze"]).map { Tanz(karte($0) ?? [:]) }
        kreuzvorgabe = zahl(n["kreuzvorgabe"]) ?? 0; kreuzzahlFest = wahr(n["kreuzzahlFest"]); mehrereLetzte = wahr(n["mehrereLetzte"]); lift = wahr(n["lift"]) // WDSF: nur mit genau der verlangten Kreuzzahl
        ajs = karte(n["ajs"]).map { AjsVorgabe($0) }; unterschrift = wahr(n["unterschrift"])
        merkpunkte = wahr(n["merkpunkte"]); paarMelden = wahr(n["paarMelden"])
        taenzeGesamt = zahl(n["taenzeGesamt"]) ?? 0; uhrRest = zahl(karte(n["uhr"])?["restMs"]); bogen = karte(n["bogen"])
        gebiete = liste(n["gebiete"]).compactMap { karte($0) }.map { Gebiet($0) }; punkteMax = zahl(n["punkteMax"]) ?? 10
        let nummern = Set(zahlen(n["startnummern"])), f = zahlen(n["folge"]).filter { nummern.contains($0) }
        folge = f.isEmpty ? zahlen(n["startnummern"]) : f
    }

    var istAjs: Bool { art == "ajs" }
    var istPlaetze: Bool { art == "plaetze" }
    var istKreuze: Bool { art == "kreuze" }

    /// false: Diese Fassung der App kann die Runde nicht richtig anzeigen und zeigt sie deshalb gar nicht.
    var bekannt: Bool {
        guard !startnummern.isEmpty, !taenze.isEmpty else { return false }
        if istAjs, let ajs { return ajs.verfahren == "ajs-3" && ajs.max > ajs.min && taenze.count == 1 }
        return istKreuze || istPlaetze
    }

    /// Dieselben Starter und Tänze in derselben Reihenfolge?
    var abdruck: String { "\(art)|\(startnummern.map(String.init).joined(separator: ","))|\(taenze.map(\.name).joined(separator: ","))" }
    /// Dieselbe Art und dieselben Tänze wie im `Bogen.abdruck` eines alten Bogens: Dann sind höchstens die Paare andere.
    func gleicheTaenze(_ alt: String) -> Bool {
        func teile(_ x: String) -> [Substring] { x.split(separator: "|", maxSplits: 2, omittingEmptySubsequences: false) }
        let a = teile(alt), b = teile(abdruck)
        return a.count == 3 && a[0] == b[0] && a[2] == b[2]
    }
    var kuerzel: [String] { gebiete.map(\.kuerzel) }
    func spalte(_ nr: Int) -> Int { startnummern.firstIndex(of: nr) ?? 0 }
    func leererBogen() -> Bogen {
        func leer(_ n: Int) -> [[Int]] { Array(repeating: Array(repeating: istAjs ? -1 : 0, count: startnummern.count), count: n) }
        return Bogen(leer(istAjs ? 1 : taenze.count), leer(ajs?.solo == true ? 1 : 0))
    }
}

/// Die eigene Wertung einer Runde, wie sie auf dem Gerät liegt.
final class Bogen {
    var werte: [[Int]]
    var werte2: [[Int]]
    var revision = 0
    var gesendet = 0            // zuletzt quittierte Revision
    var abgesendet = false      // vom Turnierrechner quittiert
    var ausstehend = false      // abgesendet, Quittung fehlt noch
    var bestaetigt = false      // trotz abweichender Kreuzzahl
    var verworfen = 0
    var fest: [Int] = []        // Kreuze, Plätze: je Tanz der bestätigte Stand; AJS: je Starter 1
    var unterschrift: [[Int]] = []
    // Formation: punkte[Gebiet][Starter], -1 = offen; gebiete = Kürzel, zu denen sie gehören.
    var gebiete: [String] = []
    var punkte: [[Int]] = []
    /// Je Tanz die Startnummern mit „L“, aufsteigend; leer = nirgends. In der Endrunde haben sie keinen Platz, sonst bleibt ihr Kreuz, wie es ist.
    var lifts: [[Int]] = []
    static let merkMax = 3
    /// Merkpunkte, „Tanzindex:Startnummer“ → 1 bis `merkMax`. Sie bleiben auf dem Gerät, werden nie gesendet und nie zu einem Kreuz (WDSF 7.7).
    var merk: [String: Int] = [:]
    var kurz = ""
    var wdsf: Int?              // Prüfsumme des Turnierrechners
    // Zu welcher Runde er gehört, falls sie unter neuer Kennung wiederkommt.
    var turnierId = 0
    var runde = 0
    var tanz: Int?
    var abdruck = ""

    init(_ werte: [[Int]], _ werte2: [[Int]]) { self.werte = werte; self.werte2 = werte2 }

    init(_ n: Nachricht) {
        werte = tafel(n["werte"]); werte2 = tafel(n["werte2"]); revision = zahl(n["revision"]) ?? 0; gesendet = zahl(n["gesendet"]) ?? 0
        abgesendet = wahr(n["abgesendet"]); ausstehend = wahr(n["ausstehend"]); bestaetigt = wahr(n["bestaetigt"]); verworfen = zahl(n["verworfen"]) ?? 0
        fest = zahlen(n["fest"]); unterschrift = tafel(n["unterschrift"]); kurz = wort(n["kurz"]); wdsf = zahl(n["wdsf"])
        turnierId = zahl(n["turnierId"]) ?? 0; runde = zahl(n["runde"]) ?? 0; tanz = zahl(n["tanz"]); abdruck = wort(n["abdruck"])
        gebiete = liste(n["gebiete"]).map { wort($0) }; punkte = tafel(n["punkte"]); lifts = tafel(n["lifts"])
        merk = (karte(n["merk"]) ?? [:]).compactMapValues { zahl($0) }
    }

    var alsJson: Nachricht {
        var n: Nachricht = [
            "werte": werte, "werte2": werte2, "revision": revision, "gesendet": gesendet, "abgesendet": abgesendet, "ausstehend": ausstehend,
            "bestaetigt": bestaetigt, "verworfen": verworfen, "fest": fest, "unterschrift": unterschrift, "kurz": kurz,
            "turnierId": turnierId, "runde": runde, "abdruck": abdruck,
        ]
        if let wdsf { n["wdsf"] = wdsf }
        if let tanz { n["tanz"] = tanz }
        if !gebiete.isEmpty { n["gebiete"] = gebiete; n["punkte"] = punkte }
        if !lifts.isEmpty { n["lifts"] = lifts }
        if !merk.isEmpty { n["merk"] = merk }
        return n
    }

    /// Etwas, das der Turnierrechner noch nicht hat.
    var offen: Bool { ausstehend || (!abgesendet && revision > gesendet) }

    func liftsIn(_ tanz: Int) -> [Int] { tanz < lifts.count ? lifts[tanz] : [] }
    func merkpunkte(_ tanz: Int, _ nr: Int) -> Int { merk["\(tanz):\(nr)"] ?? 0 }
    /// 0, 1, 2, 3 und wieder 0.
    func merkeWeiter(_ tanz: Int, _ nr: Int) {
        let n = (merkpunkte(tanz, nr) + 1) % (Self.merkMax + 1)
        merk["\(tanz):\(nr)"] = n > 0 ? n : nil
    }

    func gehoertZu(_ r: Runde) { turnierId = r.turnierId; runde = r.runde; tanz = r.tanz; abdruck = r.abdruck }
    func passtZu(_ r: Runde) -> Bool {
        func gleich(_ t: [[Int]], _ zeilen: Int) -> Bool { t.count == zeilen && t.allSatisfy { $0.count == r.startnummern.count } }
        return gleich(werte, r.istAjs ? 1 : r.taenze.count) && (r.ajs?.solo != true || gleich(werte2, 1))
    }

    func vergissPunkte() { gebiete = []; punkte = [] }

    /// Gleicht mit dem Stand des Turnierrechners ab. Was hier neuer ist oder gerade abgesendet wird, bleibt.
    /// Ergebnis ist der Hinweis dazu: „korrektur“ = abgesendeter Bogen wieder offen, „anderesGeraet“ = hier Ungesendetes ersetzt.
    func gleicheAb(_ r: Runde) -> String? {
        let sRevision = zahl(r.bogen?["revision"]) ?? 0
        // Der Rechner weiß weniger, als er quittiert hat (Neustart, bevor der Stand auf der Platte war): noch einmal senden.
        if !abgesendet && !ausstehend && gesendet > sRevision { gesendet = sRevision }
        // Seit der letzten Quittung hat ein anderes Gerät weitergewertet (Tausch): Sein Stand gilt.
        var hinweis: String?
        if r.bogen?["eigen"] as? Bool == false && sRevision > gesendet {
            if offen { hinweis = "anderesGeraet" }
            ausstehend = false
            unterschrift = []
            revision = gesendet
        }
        guard let s = r.bogen, !ausstehend else { return hinweis }
        let neu = Bogen(s), leer = r.leererBogen()
        func nimm() {
            let passt = neu.passtZu(r)
            werte = passt ? neu.werte : leer.werte // ohne Bogen schickt der Rechner bei AJS eine leere Zeile
            werte2 = passt && !neu.werte2.isEmpty ? neu.werte2 : leer.werte2
            lifts = passt ? neu.lifts : []
            revision = sRevision
            gesendet = sRevision
            // Der Rechner schickt Punkte nur, wenn sie zu den Gebieten der Runde gehören.
            gebiete = s["punkte"] is [Any] ? r.kuerzel : []
            punkte = gebiete.isEmpty ? [] : neu.punkte
        }
        if sRevision >= revision || neu.abgesendet { nimm(); if s["fest"] != nil { fest = neu.fest } }
        if neu.verworfen > verworfen { nimm(); fest = []; verworfen = neu.verworfen; vergissPunkte() }
        if neu.abgesendet { abgesendet = true; return hinweis }
        if !abgesendet { return hinweis }
        abgesendet = false // alles wieder offen, danach neu unterschreiben
        fest = []
        unterschrift = []
        return "korrektur"
    }
}

struct Kreuzstand {
    let n: Int
    let v: Int
    var ok: Bool { v > 0 ? n == v : n > 0 }
    var zuViele: Bool { v > 0 && n > v }
}
struct Platzstand {
    let n: Int
    let vergeben: Int
    let doppelt: [Int]
    let fehlt: [Int]
    /// So viele Paare teilen sich zulässig den letzten Platz (WDSF 7.20), sonst 0.
    var letzte = 0
    var ok: Bool { doppelt.isEmpty && fehlt.isEmpty }
}
/// Ein Eingabefeld der absoluten Wertung; `zweiter` = zweite Komponente im Solotanz.
struct AjsFeld: Equatable {
    let nr: Int
    var zweiter = false
}
/// Ein Eingabefeld der Punkte je Wertungsgebiet; `gebiet` zählt ab 0.
struct Punktfeld: Equatable {
    let nr: Int
    let gebiet: Int
}
/// Kreuze oder Plätze aus den Summen; `gleich`: Startnummern, zwischen denen die Summe nicht entscheidet.
struct Punktvorschlag {
    var werte: [Int]
    var gleich: [Int]
}

enum Regeln {
    static let feldB = 1000 // Unterschriftsfeld wie am Turnierrechner geprüft
    static let feldH = 300
    static let maxStriche = 150
    static let maxZahlen = 7000

    static func kreuzStand(_ r: Runde, _ b: Bogen, _ i: Int) -> Kreuzstand { Kreuzstand(n: b.werte[i].filter { $0 == 1 }.count, v: r.kreuzvorgabe) }

    /// Kreuz setzen oder zurücknehmen. Je Paar gilt eine Wertung: Ein Kreuz löst „L“ ab.
    static func wechsleKreuz(_ r: Runde, _ b: Bogen, _ i: Int, _ nr: Int) {
        if b.liftsIn(i).contains(nr) { wechsleLift(r, b, i, nr) }
        b.werte[i][r.spalte(nr)] = 1 - b.werte[i][r.spalte(nr)]
    }

    /// Wer im Finale in diesem Tanz keinen Platz bekommt: ausgefallen oder mit „L“ gewertet.
    static func ohnePlatz(_ r: Runde, _ b: Bogen, _ i: Int) -> Set<Int> { r.taenze[i].ausgefallen.union(b.liftsIn(i)) }
    /// „L“ setzen oder zurücknehmen. In der Endrunde gibt das Paar seinen Platz frei, wer dahinter lag, rückt auf:
    /// Die Reihenfolge des Wertungsrichters bleibt. In den anderen Runden steht „L“ an der Stelle des Kreuzes.
    static func wechsleLift(_ r: Runde, _ b: Bogen, _ i: Int, _ nr: Int) {
        if !r.lift || !r.startnummern.contains(nr) || r.taenze[i].ausgefallen.contains(nr) { return }
        let neu = !b.liftsIn(i).contains(nr)
        var lifts = r.taenze.indices.map { b.liftsIn($0) }
        lifts[i] = neu ? (lifts[i] + [nr]).sorted() : lifts[i].filter { $0 != nr }
        b.lifts = lifts.allSatisfy(\.isEmpty) ? [] : lifts
        if !neu { return }
        if !r.istPlaetze { b.werte[i][r.spalte(nr)] = 0; return }
        var w = b.werte[i]
        let platz = w[r.spalte(nr)]
        w[r.spalte(nr)] = 0
        if platz > 0 { w = w.map { $0 > platz ? $0 - 1 : $0 } }
        let n = r.startnummern.count - ohnePlatz(r, b, i).count
        let frei = !w.contains(n) // sonst wäre der letzte Platz unbemerkt doppelt
        b.werte[i] = w.map { $0 > n ? (frei ? n : 0) : $0 }
    }

    /// Wer keinen Platz bekommt, zählt nicht; die übrigen teilen sich 1 bis n (wie am Turnierrechner).
    static func platzStand(_ r: Runde, _ b: Bogen, _ i: Int) -> Platzstand {
        let aus = ohnePlatz(r, b, i)
        let werte = zip(r.startnummern, b.werte[i]).filter { !aus.contains($0.0) }.map(\.1)
        let n = werte.count, k = werte.filter { $0 == n }.count
        if r.mehrereLetzte && k > 1 && k < n && werte.filter({ $0 != n }).sorted() == Array(1...(n - k)) {
            return Platzstand(n: n, vergeben: n, doppelt: [], fehlt: [], letzte: k)
        }
        let alle = Array(1...max(1, r.startnummern.count))
        return Platzstand(n: werte.count, vergeben: werte.filter { $0 > 0 }.count, doppelt: alle.filter { p in werte.filter { $0 == p }.count > 1 },
                          fehlt: alle.filter { $0 <= werte.count && !werte.contains($0) })
    }

    /// Bestätigte Tänze sind fest. Ändert sich der Stand des Tanzes am Rechner (Ausfall, andere Kreuzzahl), ist er wieder offen.
    static func istFest(_ r: Runde, _ b: Bogen, _ i: Int) -> Bool {
        let f = i < b.fest.count ? b.fest[i] : 0
        return f != 0 && (r.taenze[i].stand == nil || f == r.taenze[i].stand)
    }
    /// Nächster offener Tanz ab `ab`, von vorn weiter; -1 = alle bestätigt.
    static func offenerTanz(_ r: Runde, _ b: Bogen, _ ab: Int) -> Int {
        r.taenze.indices.map { (ab + $0) % r.taenze.count }.first { !istFest(r, b, $0) } ?? -1
    }

    /// WDSF 7.9: je Heat eine eigene Seite; sonst stehen alle Gruppen untereinander.
    static func seiten(_ r: Runde, _ i: Int) -> Int { r.istAjs || (r.istKreuze && r.kreuzzahlFest) ? heats(r, i).count : 1 }
    static func heats(_ r: Runde, _ i: Int) -> [[Int]] {
        let g = r.taenze[i].gruppen.map { $0.filter { r.startnummern.contains($0) } }.filter { !$0.isEmpty }
        let alle = g.isEmpty ? [r.startnummern] : g
        return r.ajs?.solo == true ? alle.flatMap { $0 }.map { [$0] } : alle // Solotanz: einer nach dem anderen, gewertet wird nach jedem Auftritt
    }

    /// AJS: Paare, die in diesem Heat noch unbestätigt sind.
    static func ajsHeatOffen(_ r: Runde, _ b: Bogen, _ heat: [Int]) -> Bool {
        heat.contains { nr in
            let s = r.spalte(nr)
            return !r.taenze[0].ausgefallen.contains(nr) && (s < b.fest.count ? b.fest[s] : 0) == 0
        }
    }
    static func ajsHeat(_ r: Runde, _ b: Bogen) -> Int { heats(r, 0).firstIndex { ajsHeatOffen(r, b, $0) } ?? -1 }
    /// Leere Felder eines Heats in Zeilenreihenfolge.
    static func ajsOffen(_ r: Runde, _ b: Bogen, _ heat: [Int]) -> [AjsFeld] {
        heat.filter { !r.taenze[0].ausgefallen.contains($0) }.flatMap { nr -> [AjsFeld] in
            let s = r.spalte(nr)
            return (b.werte[0][s] < 0 ? [AjsFeld(nr: nr)] : []) + (r.ajs?.solo == true && b.werte2[0][s] < 0 ? [AjsFeld(nr: nr, zweiter: true)] : [])
        }
    }
    /// Bruchteile der AJS-Tastatur (0, 25, 50, 75), leer = Raster passt nicht zu zwei Tippern.
    static func ajsTeile(_ a: AjsVorgabe) -> [Int] {
        a.schritt <= 0 || 100 % a.schritt != 0 || a.min % a.schritt != 0 || 100 / a.schritt > 10 ? [] : (0..<100 / a.schritt).map { $0 * a.schritt }
    }

    static func allesBestaetigt(_ r: Runde, _ b: Bogen) -> Bool { (r.istAjs ? ajsHeat(r, b) : offenerTanz(r, b, 0)) < 0 }

    /// Was dem Absenden entgegensteht.
    static func maengel(_ r: Runde, _ b: Bogen) -> [Satz] {
        if r.istAjs {
            let n = ajsOffen(r, b, r.startnummern).count
            return n > 0 ? [Satz("ajsFehlend", n)] : []
        }
        if !r.istPlaetze { return r.kreuzzahlFest ? kreuzabweichungen(r, b) : [] }
        return r.taenze.enumerated().flatMap { i, t -> [Satz] in
            let st = platzStand(r, b, i)
            return st.doppelt.map { Satz("platzDoppelt", $0).bei(t) } + st.fehlt.map { Satz("platzFehlt", $0).bei(t) }
        }
    }
    /// Tänze, deren Kreuzzahl von der Vorgabe abweicht, und was nicht zu den Punkten passt: Warnung, nur mit `kreuzzahlFest` ein Hindernis.
    static func abweichungen(_ r: Runde, _ b: Bogen) -> [Satz] {
        (r.istKreuze ? kreuzabweichungen(r, b) : r.istPlaetze ? geteilteLetzte(r, b) : []) + punktmaengel(r, b)
    }
    /// Mehrere Paare auf dem letzten Platz: zulässig, aber nur mit Rückfrage.
    private static func geteilteLetzte(_ r: Runde, _ b: Bogen) -> [Satz] {
        r.taenze.enumerated().compactMap { i, t -> Satz? in
            let st = platzStand(r, b, i)
            return st.letzte > 0 ? Satz("mehrereLetzte", st.n, st.letzte).bei(t) : nil
        }
    }
    private static func kreuzabweichungen(_ r: Runde, _ b: Bogen) -> [Satz] {
        r.taenze.enumerated().compactMap { i, t -> Satz? in
            let st = kreuzStand(r, b, i)
            return st.ok ? nil : kreuzsatz(st).bei(t)
        }
    }
    static func kreuzsatz(_ st: Kreuzstand) -> Satz { st.v > 0 ? Satz("kreuze", st.n, st.v) : Satz("kreuzeOhneVorgabe", st.n) }

    // MARK: Punkte je Wertungsgebiet (Formation, wie src/kern/punktzettel.cpp)
    // Die Summe bestimmt Kreuz oder Platz, bei gleicher Summe entscheidet der Wertungsrichter selbst.

    /// Alle offen, wenn die Punkte zu anderen Gebieten gehören (WR-Gruppen neu gelost).
    static func punkteVon(_ r: Runde, _ b: Bogen) -> [[Int]] {
        let n = r.startnummern.count
        if b.gebiete == r.kuerzel && b.punkte.count == r.gebiete.count && b.punkte.allSatisfy({ $0.count == n }) { return b.punkte }
        return Array(repeating: Array(repeating: -1, count: n), count: r.gebiete.count)
    }
    /// Je Starter die Summe; -1 = noch nicht vollständig.
    static func punktsummen(_ r: Runde, _ b: Bogen) -> [Int] {
        let p = punkteVon(r, b)
        return r.startnummern.indices.map { s -> Int in p.contains { $0[s] < 0 } ? -1 : p.reduce(0) { $0 + $1[s] } }
    }
    private struct Punktzeile {
        let nr: Int
        let s: Int
        let summe: Int
        let wert: Int
    }
    private static func punktzeilen(_ r: Runde, _ b: Bogen) -> [Punktzeile] {
        let summen = punktsummen(r, b)
        return r.startnummern.enumerated().map { s, nr in Punktzeile(nr: nr, s: s, summe: summen[s], wert: b.werte[0][s]) }.filter { !r.taenze[0].ausgefallen.contains($0.nr) }
    }
    /// Offene Felder in Startfolge.
    static func punkteOffen(_ r: Runde, _ b: Bogen) -> [Punktfeld] {
        let p = punkteVon(r, b)
        return r.folge.filter { !r.taenze[0].ausgefallen.contains($0) }.flatMap { nr -> [Punktfeld] in
            let s = r.spalte(nr)
            return p.indices.filter { p[$0][s] < 0 }.map { Punktfeld(nr: nr, gebiet: $0) }
        }
    }
    /// Fehlende Punkte, und Kreuze oder Plätze, die den Summen widersprechen.
    static func punktmaengel(_ r: Runde, _ b: Bogen) -> [Satz] {
        if r.gebiete.isEmpty { return [] }
        let alle = punktzeilen(r, b), offen = alle.filter { $0.summe < 0 }, l = alle.filter { $0.summe >= 0 }
        var maengel: [Satz] = offen.isEmpty ? [] : [Satz("punkteFehlenBei", .wort(offen.map { "\($0.nr)" }.joined(separator: ", ")))]
        if r.istPlaetze {
            let p = l.filter { $0.wert > 0 }.sorted { ($0.wert, $0.s) < ($1.wert, $1.s) }
            for (x, y) in zip(p, p.dropFirst()) where y.summe > x.summe && y.wert > x.wert {
                maengel.append(Satz("punktePlatz", x.nr, x.summe, x.wert, y.nr, y.summe, y.wert))
            }
            return maengel
        }
        // Höchste Summe ohne Kreuz, bei Gleichstand der erste.
        guard let ohne = l.filter({ $0.wert == 0 }).min(by: { (-$0.summe, $0.s) < (-$1.summe, $1.s) }) else { return maengel }
        for z in l where z.wert != 0 && z.summe < ohne.summe { maengel.append(Satz("punkteKreuz", z.nr, z.summe, ohne.nr, ohne.summe)) }
        return maengel
    }
    static func punktvorschlag(_ r: Runde, _ b: Bogen) -> Punktvorschlag {
        var x = Punktvorschlag(werte: Array(repeating: 0, count: r.startnummern.count), gleich: [])
        let l = punktzeilen(r, b).filter { $0.summe >= 0 }.sorted { (-$0.summe, $0.s) < (-$1.summe, $1.s) }
        let v = r.kreuzvorgabe
        if r.istPlaetze {
            for (i, z) in l.enumerated() {
                if l.filter({ $0.summe == z.summe }).count == 1 { x.werte[z.s] = i + 1 } else { x.gleich.append(z.nr) }
            }
        } else if v > 0 {
            let grenze = l.count > v && l[v - 1].summe == l[v].summe ? l[v].summe : -1
            for (i, z) in l.enumerated() {
                if z.summe == grenze { x.gleich.append(z.nr) } else if i < v { x.werte[z.s] = 1 }
            }
        }
        return x
    }
    /// Nach der Punkteingabe: Was schon vollständig ist und zu den Summen passt, bleibt.
    static func uebernimmPunkte(_ r: Runde, _ b: Bogen) {
        let fertig = r.istPlaetze ? platzStand(r, b, 0).ok : kreuzStand(r, b, 0).ok
        if !fertig || !punktmaengel(r, b).isEmpty { b.werte[0] = punktvorschlag(r, b).werte }
    }

    /// Ein einzelner Tipper ist keine Unterschrift.
    static func unterschriftGueltig(_ striche: [[Int]]) -> Bool {
        var laenge = 0.0
        for s in striche {
            for i in stride(from: 2, to: s.count - 1, by: 2) { laenge += hypot(Double(s[i] - s[i - 2]), Double(s[i + 1] - s[i - 1])) }
        }
        return laenge >= 150
    }

    // MARK: WDSF-Prüfsumme

    /// „Scoring checksum“: je Tanz SHA-1 über den Text der Wertung, dann SHA-1 darüber in der Reihenfolge der englischen Tanznamen.
    private static func pruefsumme(_ taenze: [(name: String, text: String)]) -> Int {
        // Stabil sortieren: Gleichnamige Tänze behalten ihre Reihenfolge.
        let sortiert = taenze.enumerated().sorted { $0.element.name == $1.element.name ? $0.offset < $1.offset : $0.element.name.utf8.lexicographicallyPrecedes($1.element.name.utf8) }
        let h = Array(Insecure.SHA1.hash(data: sortiert.reduce(into: Data()) { $0.append(contentsOf: Insecure.SHA1.hash(data: Data($1.element.text.utf8))) }))
        return (Int(h[18]) * 256 + Int(h[19])) % 10000
    }
    /// 875 wird „8.75“, 850 „8.5“, 900 „9“: so schreibt es das Beispiel der WDSF.
    private static func ajsText(_ v: Int) -> String {
        let rest = v % 100
        return "\(v / 100)" + (rest == 0 ? "" : rest % 10 == 0 ? ".\(rest / 10)" : rest < 10 ? ".0\(rest)" : ".\(rest)")
    }
    private static func textDesTanzes(_ r: Runde, _ b: Bogen, _ i: Int) -> String {
        let spalten = r.startnummern.indices.sorted { r.startnummern[$0] < r.startnummern[$1] }
        let w = b.werte[i]
        if r.istPlaetze { return spalten.filter { w[$0] > 0 }.sorted { (w[$0], r.startnummern[$0]) < (w[$1], r.startnummern[$1]) }.map { "\(r.startnummern[$0])" }.joined() }
        if r.istKreuze { return spalten.filter { w[$0] == 1 }.map { "\(r.startnummern[$0])" }.joined() }
        return spalten.filter { w[$0] >= 0 && !r.taenze[0].ausgefallen.contains(r.startnummern[$0]) }.map { s in
            let zweiter = i < b.werte2.count && s < b.werte2[i].count ? b.werte2[i][s] : -1
            return "\(r.startnummern[s])\(ajsText(w[s]))\(zweiter >= 0 ? ajsText(zweiter) : "")"
        }.joined()
    }
    /// Prüfsumme der Runde; nil, solange nicht alles abgesendet ist. AJS: `boegen` aller Tänze, jeder eine eigene Freigabe.
    static func pruefsumme(_ boegen: [(Runde, Bogen)]) -> Int? {
        guard let r = boegen.first?.0, boegen.allSatisfy({ $0.1.abgesendet }), !r.istAjs || boegen.count == r.taenzeGesamt else { return nil }
        return pruefsumme(boegen.flatMap { x, b in x.taenze.enumerated().map { i, t in (name: t.nameEn.isEmpty ? t.name : t.nameEn, text: textDesTanzes(x, b, i)) } })
    }
}
