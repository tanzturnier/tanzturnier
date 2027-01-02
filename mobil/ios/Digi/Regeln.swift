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
    /// Noten einzeln, gleiche erlaubt: AJS 3.0 und die Notensumme im Team Match der WDSF (G.2).
    static let einfache: Set<String> = ["ajs-3", "notensumme@1"]
    let verfahren: String
    let min: Int
    let max: Int
    let schritt: Int
    let solo: Bool
    let nurPraesentation: Bool
    /// AJS 24: Kreuze oder Plätze statt einer Punktsumme; im Finale jeder Wert nur einmal, sonst `verlangt` Kreuze je Wert.
    let skating: Bool
    let finale: Bool
    let verlangt: Int
    /// Werte je Paar, wie der Turnierrechner sie nennt: Team Match einer, AJS 24 einer bis vier, Vorträge bis fünf; ohne Angabe im Solotanz zwei.
    let spalten: Int
    /// Je Wert die Komponenten, die er umfasst.
    let komponenten: [[Komponente]]
    init(_ n: Nachricht) {
        verfahren = wort(n["verfahren"]); min = zahl(n["min"]) ?? 0; max = zahl(n["max"]) ?? 0; schritt = zahl(n["schritt"]) ?? 0
        solo = wahr(n["solo"]); nurPraesentation = wahr(n["nurPraesentation"])
        skating = wahr(n["skating"]); finale = wahr(n["finale"]); verlangt = zahl(n["verlangt"]) ?? 0
        let werte = zahl(n["werte"]) ?? 0
        spalten = werte > 0 ? werte : wahr(n["solo"]) && !wahr(n["skating"]) ? 2 : 1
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
    /// `begegnungen`: Battle, die Gruppen sind Paarungen, in jeder bekommt einer das Kreuz.
    let merkpunkte: Bool, paarMelden: Bool, begegnungen: Bool
    /// Der Wertungsrichter darf Vorgemerkte auf einmal ankreuzen, auch bei der WDSF (7.7 verbietet nur das Umwandeln von selbst); nicht im Battle.
    let merkKreuze: Bool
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
        merkpunkte = wahr(n["merkpunkte"]); paarMelden = wahr(n["paarMelden"]); begegnungen = wahr(n["begegnungen"]); merkKreuze = wahr(n["merkKreuze"])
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
        if istAjs, let ajs { return (AjsVorgabe.einfache.contains(ajs.verfahren) || (ajs.verfahren == "ajs-skating@1" && ajs.skating)) && ajs.max > ajs.min && taenze.count == 1 }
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
    /// Die Tänze im `Bogen.abdruck` eines alten Bogens, wenn Art und Paare dieselben sind; sonst nil.
    func alteTaenze(_ alt: String) -> [String]? {
        func teile(_ x: String) -> [Substring] { x.split(separator: "|", maxSplits: 2, omittingEmptySubsequences: false) }
        let a = teile(alt), b = teile(abdruck)
        return a.count == 3 && a[0] == b[0] && a[1] == b[1] ? a[2].split(separator: ",", omittingEmptySubsequences: false).map(String.init) : nil
    }
    var kuerzel: [String] { gebiete.map(\.kuerzel) }
    func spalte(_ nr: Int) -> Int { startnummern.firstIndex(of: nr) ?? 0 }
    func leererBogen() -> Bogen {
        func leer(_ n: Int) -> [[Int]] { Array(repeating: Array(repeating: istAjs ? -1 : 0, count: startnummern.count), count: n) }
        return Bogen(leer(istAjs ? 1 : taenze.count), leer(istAjs ? (ajs?.spalten ?? 1) - 1 : 0))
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
    /// Merkpunkte, „Tanzindex:Startnummer“ → 1 bis `merkMax`. Sie bleiben auf dem Gerät, werden nie gesendet und nie von selbst zu einem Kreuz (WDSF 7.7).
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

    /// Absolute Wertung: der `k`-te Wert eines Starters, ab 0.
    func ajsWert(_ k: Int, _ s: Int) -> Int { k == 0 ? werte[0][s] : werte2[k - 1][s] }
    func setzeAjs(_ k: Int, _ s: Int, _ wert: Int) { if k == 0 { werte[0][s] = wert } else { werte2[k - 1][s] = wert } }

    func gehoertZu(_ r: Runde) { turnierId = r.turnierId; runde = r.runde; tanz = r.tanz; abdruck = r.abdruck }
    func passtZu(_ r: Runde) -> Bool {
        func gleich(_ t: [[Int]], _ zeilen: Int) -> Bool { t.count == zeilen && t.allSatisfy { $0.count == r.startnummern.count } }
        return gleich(werte, r.istAjs ? 1 : r.taenze.count) && ((r.ajs?.spalten ?? 1) == 1 || gleich(werte2, (r.ajs?.spalten ?? 1) - 1))
    }

    func vergissPunkte() { gebiete = []; punkte = [] }

    /// Gleicht mit dem Stand des Turnierrechners ab. Was hier neuer ist oder gerade abgesendet wird, bleibt.
    /// Ergebnis ist der Hinweis dazu: „korrektur“ = abgesendeter Bogen wieder offen, „anderesGeraet“ = hier Ungesendetes ersetzt.
    func gleicheAb(_ r: Runde) -> String? {
        let sRevision = zahl(r.bogen?["revision"]) ?? 0
        // Der Rechner weiß weniger, als er quittiert hat (Neustart, bevor der Stand auf der Platte war): noch einmal senden.
        if !abgesendet && !ausstehend && gesendet > sRevision { gesendet = sRevision }
        // Ging die Quittung verloren und ist der Bogen inzwischen zur Korrektur geöffnet (R4-WT-2), war die Abgabe angekommen:
        // nicht noch einmal senden, sondern unten wieder öffnen.
        if ausstehend, let s = r.bogen, s["abgesendet"] as? Bool != true, s["korrektur"] as? Bool == true, sRevision > revision {
            ausstehend = false
            abgesendet = true
        }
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
            werte2 = passt && !leer.werte2.isEmpty ? neu.werte2 : leer.werte2 // bei einem Wert je Paar bleibt sie leer, auch wenn der Rechner eine schickt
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
    /// So viele Paare teilen sich zulässig den letzten Platz (WDSF 7.20), Lifts mitgezählt, sonst 0.
    var letzte = 0
    /// Neben einem „L“, der schlechtesten Wertung (TSO F I 6.7.2), ist der letzte Platz der letzte der Runde, sonst `n`.
    var letzterNebenLift: Int?
    var letzter: Int { letzterNebenLift ?? n }
    /// Diese Plätze lassen sich vergeben.
    var auswahl: [Int] { Array(stride(from: 1, through: n, by: 1)) + (letzter > n ? [letzter] : []) }
    var ok: Bool { doppelt.isEmpty && fehlt.isEmpty }
    /// Für Zählleiste und Tanzliste. Ein geteilter letzter Platz ist zulässig, kann aber ein Vertipper sein: nie „alle vergeben“.
    var aussage: Satz { letzte > 0 ? Satz("geteilterLetzter", letzter, letzte) : ok ? Satz("plaetzeVoll") : Satz("plaetzeOffen", vergeben, n) }
}
/// Ein Eingabefeld der absoluten Wertung; `k` = der wievielte Wert des Paars, ab 0.
struct AjsFeld: Equatable {
    let nr: Int
    var k = 0
}
/// AJS 24: Werte, die der Wertungsrichter noch klären muss; `waehlen` = so viele der Paare kommen weiter, 0 = im Finale doppelt vergeben.
struct AjsUnklar: Equatable {
    let k: Int
    let wert: Int
    let nummern: [Int]
    let waehlen: Int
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

/// Was mit einem Bogen aus dem QR-Film geschieht.
enum Filmstand: String {
    case neu, gleich, frage, abgesendet, verworfen, bestaetigt, passtNicht
    /// Warum er nicht übernommen wird.
    var satz: String? {
        switch self {
        case .neu, .gleich, .frage: return nil
        case .abgesendet: return "filmAbgesendet"
        case .verworfen: return "filmVerworfen"
        case .bestaetigt: return "filmBestaetigt"
        case .passtNicht: return "filmPasstNicht"
        }
    }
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
        if r.begegnungen && b.werte[i][r.spalte(nr)] == 1 { // das neue Kreuz löst das des Gegners ab
            for x in r.taenze[i].gruppen.first(where: { $0.contains(nr) }) ?? [] where x != nr && r.startnummern.contains(x) { b.werte[i][r.spalte(x)] = 0 }
        }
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
        let vorher = r.istPlaetze ? platzStand(r, b, i).letzter : 0, hatte = lifte(r, b, i) > 0
        b.lifts = lifts.allSatisfy(\.isEmpty) ? [] : lifts
        let platz = b.werte[i][r.spalte(nr)]
        if neu { b.werte[i][r.spalte(nr)] = 0 }
        if !r.istPlaetze { return }
        let stand = platzStand(r, b, i), n = stand.n
        var w = b.werte[i]
        // Wer sich den letzten Platz schon teilte (auch mit einem Lift), bleibt dort; ein einzelner Letzter rückt auf wie die übrigen.
        let auf = w.indices.filter { w[$0] == vorher && !r.taenze[i].ausgefallen.contains(r.startnummern[$0]) }
        let geteilt = r.mehrereLetzte && auf.count + (neu && platz == vorher ? 1 : 0) >= (hatte ? 1 : 2) ? auf : []
        for s in geteilt { w[s] = stand.letzter }
        if neu {
            if platz > 0 { for s in w.indices where w[s] > platz && !geteilt.contains(s) { w[s] -= 1 } }
            let frei = !w.contains(n) // sonst wäre der letzte Platz unbemerkt doppelt
            for s in w.indices where w[s] > n && !geteilt.contains(s) { w[s] = frei ? n : 0 }
        }
        b.werte[i] = w
    }
    private static func lifte(_ r: Runde, _ b: Bogen, _ i: Int) -> Int { b.liftsIn(i).filter { !r.taenze[i].ausgefallen.contains($0) }.count }

    /// Paare mit genau `m` Merkpunkten, die noch ein Kreuz bekommen können.
    static func vorgemerkt(_ r: Runde, _ b: Bogen, _ i: Int, _ m: Int) -> [Int] {
        r.startnummern.filter { b.werte[i][r.spalte($0)] != 1 && b.merkpunkte(i, $0) == m && !r.taenze[i].ausgefallen.contains($0) && !b.liftsIn(i).contains($0) }
    }
    static func kreuzeAn(_ r: Runde, _ b: Bogen, _ i: Int, _ nummern: [Int]) {
        for nr in nummern where !r.taenze[i].ausgefallen.contains(nr) { b.werte[i][r.spalte(nr)] = 1 }
    }
    static func uebernimmMerk(_ r: Runde, _ b: Bogen, _ i: Int, _ m: Int) { if r.merkKreuze { kreuzeAn(r, b, i, vorgemerkt(r, b, i, m)) } }
    /// Vorschlag bei zu wenigen Kreuzen: von drei Merkpunkten abwärts, nur ganze Gruppen. Passt eine nicht mehr ganz, entscheidet der Wertungsrichter.
    static func auffuellbar(_ r: Runde, _ b: Bogen, _ i: Int) -> [Int] {
        if !r.merkKreuze { return [] }
        let st = kreuzStand(r, b, i)
        var liste: [Int] = []
        for m in (1...Bogen.merkMax).reversed() {
            let gruppe = vorgemerkt(r, b, i, m)
            if st.n + liste.count + gruppe.count > st.v { break }
            liste += gruppe
        }
        return liste.sorted()
    }

    /// Wer keinen Platz bekommt, zählt nicht; die übrigen teilen sich 1 bis n (wie am Turnierrechner).
    static func platzStand(_ r: Runde, _ b: Bogen, _ i: Int) -> Platzstand {
        let aus = ohnePlatz(r, b, i)
        let werte = zip(r.startnummern, b.werte[i]).filter { !aus.contains($0.0) }.map(\.1)
        let n = werte.count, k = werte.filter { $0 == n }.count, lifte = lifte(r, b, i)
        if r.mehrereLetzte && lifte > 0 { // neben „L“ gibt es den letzten Platz der Runde weiter, auch für mehrere
            let letzter = r.startnummern.count, hinten = werte.filter { $0 == letzter }.count
            let doppelt = (1...letzter).filter { p in p < letzter && werte.filter { $0 == p }.count > 1 }
            let fehlt = stride(from: 1, through: min(n, max(1, n - hinten)), by: 1).filter { !werte.contains($0) }
            return Platzstand(n: n, vergeben: werte.filter { ($0 > 0 && $0 <= n) || $0 == letzter }.count, doppelt: doppelt, fehlt: fehlt,
                              letzte: hinten > 0 && doppelt.isEmpty && fehlt.isEmpty ? hinten + lifte : 0, letzterNebenLift: letzter)
        }
        if r.mehrereLetzte && k > 1 && k < n && werte.filter({ $0 != n }).sorted() == Array(1...(n - k)) {
            return Platzstand(n: n, vergeben: n, doppelt: [], fehlt: [], letzte: k)
        }
        let alle = Array(1...max(1, r.startnummern.count))
        return Platzstand(n: werte.count, vergeben: werte.filter { $0 > 0 && $0 <= werte.count }.count, doppelt: alle.filter { p in werte.filter { $0 == p }.count > 1 },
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
        let unbestaetigt = heat.contains { nr in
            let s = r.spalte(nr)
            return !r.taenze[0].ausgefallen.contains(nr) && (s < b.fest.count ? b.fest[s] : 0) == 0
        }
        // AJS 24: Bestätigte Paare bleiben änderbar, ohne Wert ist der Heat wieder offen.
        return unbestaetigt || (r.ajs?.skating == true && !ajsOffen(r, b, heat).isEmpty)
    }
    static func ajsHeat(_ r: Runde, _ b: Bogen) -> Int { heats(r, 0).firstIndex { ajsHeatOffen(r, b, $0) } ?? -1 }
    /// Leere Felder eines Heats in Zeilenreihenfolge.
    static func ajsOffen(_ r: Runde, _ b: Bogen, _ heat: [Int]) -> [AjsFeld] {
        heat.filter { !r.taenze[0].ausgefallen.contains($0) }.flatMap { nr -> [AjsFeld] in
            let s = r.spalte(nr)
            return (0..<(r.ajs?.spalten ?? 1)).filter { b.ajsWert($0, s) < 0 }.map { AjsFeld(nr: nr, k: $0) }
        }
    }
    /// AJS 24: Wer hat diesen Wert im Finale schon? 0 = niemand.
    static func ajsBelegt(_ r: Runde, _ b: Bogen, _ f: AjsFeld, _ wert: Int) -> Int {
        guard let a = r.ajs, a.skating, a.finale else { return 0 }
        return r.startnummern.enumerated().first { s, nr in nr != f.nr && !r.taenze[0].ausgefallen.contains(nr) && b.ajsWert(f.k, s) == wert }?.element ?? 0
    }
    /// AJS 24, wie src/kern/ajs24.cpp: im Finale doppelte Werte, sonst je Wert ein Gleichstand an der Grenze.
    /// Ausgefallene zählen in der Auswahlrunde mit, wenn sie schon einen Wert haben.
    static func ajsUnklar(_ r: Runde, _ b: Bogen) -> [AjsUnklar] {
        guard let a = r.ajs, a.skating, a.finale || a.verlangt > 0 else { return [] }
        return (0..<a.spalten).flatMap { k -> [AjsUnklar] in
            var reihe: [(nr: Int, w: Int)] = r.startnummern.enumerated().map { s, nr in (nr: nr, w: b.ajsWert(k, s)) }
            reihe = reihe.filter { !r.taenze[0].ausgefallen.contains($0.nr) || (!a.finale && $0.w >= 0) }.sorted { ($1.w, $0.nr) < ($0.w, $1.nr) }
            func mit(_ w: Int) -> [Int] { reihe.filter { $0.w == w }.map(\.nr) }
            if a.finale {
                var werte: [Int] = []
                for x in reihe where x.w >= 0 && !werte.contains(x.w) { werte.append(x.w) }
                return werte.filter { mit($0).count > 1 }.map { AjsUnklar(k: k, wert: $0, nummern: mit($0), waehlen: 0) }
            }
            if a.verlangt >= reihe.count || reihe.contains(where: { $0.w < 0 }) || reihe[a.verlangt - 1].w != reihe[a.verlangt].w { return [] }
            let w = reihe[a.verlangt].w
            return [AjsUnklar(k: k, wert: w, nummern: mit(w), waehlen: a.verlangt - reihe.filter { $0.w > w }.count)]
        }
    }
    /// Die Gewählten steigen um einen Schritt; steht der Wert schon ganz oben, sinken die anderen.
    static func ajsWaehle(_ r: Runde, _ b: Bogen, _ u: AjsUnklar, _ gewaehlt: [Int]) {
        guard let a = r.ajs else { return }
        let hoch = u.wert + a.schritt <= a.max
        for nr in u.nummern where gewaehlt.contains(nr) == hoch {
            let s = r.spalte(nr)
            b.setzeAjs(u.k, s, b.ajsWert(u.k, s) + (hoch ? a.schritt : -a.schritt))
        }
    }
    /// AJS 24: Werte, die mindestens 3,0 neben der Mitte der eigenen Wertung liegen, meist ein Tippfehler.
    static func ajsAusreisser(_ r: Runde, _ b: Bogen) -> [AjsFeld] {
        guard let a = r.ajs, a.skating else { return [] }
        return (0..<a.spalten).flatMap { k -> [AjsFeld] in
            var z: [(nr: Int, w: Int)] = r.startnummern.enumerated().map { s, nr in (nr: nr, w: b.ajsWert(k, s)) }
            z = z.filter { $0.w >= 0 && !r.taenze[0].ausgefallen.contains($0.nr) }
            let da = z.map(\.w).sorted()
            if da.count < 3 { return [] }
            let mitte2 = da[(da.count - 1) / 2] + da[da.count / 2]
            return z.filter { abs(2 * $0.w - mitte2) >= 600 }.map { AjsFeld(nr: $0.nr, k: k) }
        }
    }
    /// AJS 24 wertet in Zehnteln: 8,5.
    static func zehntel(_ v: Int) -> Satz { Satz("dezimal", .zahl(v / 100), .zahl(v % 100 / 10)) }
    static func ajsUnklarSatz(_ r: Runde, _ u: AjsUnklar) -> Satz {
        let x = Satz(u.waehlen > 0 ? "grenzeOffen" : "wertMehrfach", .satz(zehntel(u.wert)), .wort(u.nummern.map(String.init).joined(separator: ", ")))
        guard let a = r.ajs, a.spalten > 1, u.k < a.komponenten.count else { return x }
        return Satz("mitKriterium", .wort(a.komponenten[u.k].map(\.kuerzel).joined(separator: " + ")), .satz(x))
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
            return (n > 0 ? [Satz("ajsFehlend", n)] : []) + ajsUnklar(r, b).map { ajsUnklarSatz(r, $0) }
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
    /// Hinweise über den Kreuzen eines Tanzes: Kreuz für ein ausgefallenes Paar, zwei Kreuze in einer Begegnung.
    static func kreuzhinweise(_ r: Runde, _ b: Bogen, _ i: Int) -> [Satz] {
        let aus = r.taenze[i].ausgefallen
        func an(_ nr: Int) -> Bool { b.werte[i][r.spalte(nr)] == 1 }
        var liste: [Satz] = []
        for nr in r.startnummern where aus.contains(nr) && an(nr) { liste.append(Satz("kreuzAusgefallen", nr)) }
        if !r.begegnungen { return liste }
        // Zwei Kreuze kommen von einem Gerät mit älterem Programmstand: Der Turnierrechner nimmt so keine Bestätigung an.
        for paarung in heats(r, i) {
            let beide = paarung.filter { !aus.contains($0) && an($0) }
            if beide.count > 1 { liste.append(Satz("beideKreuz", beide[0], beide[1])) }
        }
        return liste
    }
    /// Kreuze für Paare, die schon zum ersten Tanz ausgefallen sind: Danach fragt der Turnierrechner beim Absenden.
    static func kreuzeOhnePaar(_ r: Runde, _ b: Bogen) -> [Satz] {
        if !r.istKreuze { return [] }
        var liste: [Satz] = []
        for nr in r.startnummern where r.taenze[0].ausgefallen.contains(nr) {
            let s = r.spalte(nr)
            let n = b.werte.filter { $0[s] == 1 }.count
            if n == 1 { liste.append(Satz("kreuzTanztNicht", nr)) } else if n > 1 { liste.append(Satz("kreuzeTanztNicht", nr, n)) }
        }
        return liste
    }
    /// Zeilen der Rückfrage nach der Warnung des Turnierrechners. `pruefen`: Es geht nicht nur um die Kreuzzahl, die Überschrift bleibt allgemein.
    /// Kennt nur der Turnierrechner den Grund, beginnen seine Zeilen zu einzelnen Paaren mit „Nr.“.
    static func absendefrage(_ r: Runde, _ b: Bogen, _ warnungen: [String]) -> (pruefen: Bool, zeilen: [Satz]) {
        let ohnePaar = kreuzeOhnePaar(r, b)
        let eigene = abweichungen(r, b) + ohnePaar
        let vomRechner = eigene.isEmpty && warnungen.contains { $0.hasPrefix("Nr. ") }
        let pruefen = r.istPlaetze || !ohnePaar.isEmpty || !punktmaengel(r, b).isEmpty || vomRechner
        return (pruefen, eigene.isEmpty ? warnungen.map { Satz("roh", .wort($0)) } : eigene)
    }
    /// Mehrere Paare auf dem letzten Platz: zulässig, aber nur mit Rückfrage.
    private static func geteilteLetzte(_ r: Runde, _ b: Bogen) -> [Satz] {
        r.taenze.enumerated().compactMap { i, t -> Satz? in
            let st = platzStand(r, b, i)
            return st.letzte > 0 ? Satz(st.letzter > st.n ? "mehrereLetzteLift" : "mehrereLetzte", st.letzter, st.letzte).bei(t) : nil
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

    // MARK: QR-Film von Digi zu Digi (Film.swift)

    /// `lokal` liegt auf diesem Gerät, abgeglichen mit `Runde.bogen`, dem Stand des Turnierrechners.
    static func filmstand(_ r: Runde?, _ lokal: Bogen?, _ film: Bogen) -> Filmstand {
        guard let r, let lokal, r.passt, r.bekannt, film.passtZu(r) else { return .passtNicht }
        let rechner = r.bogen.map { Bogen($0) }
        if lokal.abgesendet || lokal.ausstehend || rechner?.abgesendet == true { return .abgesendet }
        if film.verworfen < rechner?.verworfen ?? 0 { return .verworfen }
        func fest(_ b: Bogen) -> [Int] { (0..<(r.istAjs ? r.startnummern.count : r.taenze.count)).map { $0 < b.fest.count ? b.fest[$0] : 0 } }
        func lifts(_ b: Bogen) -> [[Int]] { r.taenze.indices.map { b.liftsIn($0) } }
        // Abgesendet heißt dort: alles bestätigt. Was der Turnierrechner davon noch nicht weiß, macht den Bogen nicht anders.
        if film.werte == lokal.werte && (r.ajs?.spalten == 1 || film.werte2 == lokal.werte2) && lifts(film) == lifts(lokal) && punkteVon(r, film) == punkteVon(r, lokal) {
            if film.ausstehend { return .neu }
            if fest(film) == fest(lokal) { return .gleich }
        }
        if let rechner, rechner.passtZu(r), andersBestaetigt(r, rechner, film) { return .bestaetigt }
        return lokal.offen || rechner?.revision ?? 0 > film.gesendet ? .frage : .neu
    }
    /// Ist am Turnierrechner etwas bestätigt, das im Film anders steht? Er nähme es nicht an („tanz_bestaetigt“).
    private static func andersBestaetigt(_ r: Runde, _ rechner: Bogen, _ film: Bogen) -> Bool {
        if r.ajs?.skating == true { return false } // bis zum Absenden bleibt dort alles änderbar
        if r.istAjs {
            return r.startnummern.indices.contains { s in s < rechner.fest.count && rechner.fest[s] != 0 && (0..<(r.ajs?.spalten ?? 1)).contains { film.ajsWert($0, s) != rechner.ajsWert($0, s) } }
        }
        return r.taenze.indices.contains { i in
            istFest(r, rechner, i) && (film.werte[i] != rechner.werte[i] || film.liftsIn(i) != rechner.liftsIn(i) || (!rechner.punkte.isEmpty && punkteVon(r, film) != punkteVon(r, rechner)))
        }
    }
    /// Die Revision liegt über allen bekannten, damit dieser Stand gilt und noch hinausgeht. Die eigenen Merkpunkte bleiben.
    static func uebernimmFilm(_ r: Runde, _ lokal: Bogen, _ film: Bogen) {
        let rechner = r.bogen.map { Bogen($0) }
        lokal.revision = max(rechner?.revision ?? 0, lokal.revision, film.revision) + 1
        lokal.gesendet = rechner?.revision ?? 0 // genau diese: Sonst hielte der nächste Abgleich den Stand am Rechner für neuer
        lokal.verworfen = rechner?.verworfen ?? 0
        lokal.werte = film.werte
        lokal.werte2 = r.ajs?.spalten == 1 ? [] : film.werte2
        lokal.ausstehend = film.ausstehend
        lokal.bestaetigt = film.bestaetigt
        lokal.fest = film.fest
        lokal.unterschrift = film.unterschrift
        lokal.gebiete = film.gebiete
        lokal.punkte = film.punkte
        lokal.lifts = film.lifts
    }
    /// Die Werte zum Abschreiben auf den Papierzettel, je Tanz eine Zeile, am Ende die Nummern mit „L“. Werte trennt das `komma` der Sprache.
    static func klartext(_ r: Runde, _ b: Bogen, _ komma: String) -> [(tanz: Tanz, text: String)] {
        func wert(_ v: Int) -> String {
            if v < 0 { return "–" }
            let rest = v % 100
            return "\(v / 100)\(komma)" + (r.ajs?.skating == true ? "\(rest / 10)" : rest < 10 ? "0\(rest)" : "\(rest)")
        }
        return r.taenze.enumerated().map { i, t in
            let w = b.werte[i]
            var teile: [String]
            if r.istAjs { teile = r.startnummern.enumerated().map { s, nr in "\(nr): " + (0..<(r.ajs?.spalten ?? 1)).map { wert(b.ajsWert($0, s)) }.joined(separator: " / ") } }
            else if r.istPlaetze { teile = zip(w, r.startnummern).filter { $0.0 > 0 }.sorted { $0 < $1 }.map { "\($0.0): \($0.1)" } }
            else { teile = [zip(w, r.startnummern).filter { $0.0 == 1 }.map { "\($0.1)" }.joined(separator: ", ")].filter { !$0.isEmpty } }
            let lifts = b.liftsIn(i)
            if !lifts.isEmpty { teile.append("L: " + lifts.map(String.init).joined(separator: ", ")) }
            return (t, teile.isEmpty ? "–" : teile.joined(separator: "   "))
        }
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
            let weitere = b.werte2.map { s < $0.count ? $0[s] : -1 }.filter { $0 >= 0 }.map(ajsText).joined()
            return "\(r.startnummern[s])\(ajsText(w[s]))\(weitere)"
        }.joined()
    }
    /// Prüfsumme der Runde; nil, solange nicht alles abgesendet ist. AJS: `boegen` aller Tänze, jeder eine eigene Freigabe.
    static func pruefsumme(_ boegen: [(Runde, Bogen)]) -> Int? {
        guard let r = boegen.first?.0, boegen.allSatisfy({ $0.1.abgesendet }), !r.istAjs || boegen.count == r.taenzeGesamt else { return nil }
        return pruefsumme(boegen.flatMap { x, b in x.taenze.enumerated().map { i, t in (name: t.nameEn.isEmpty ? t.name : t.nameEn, text: textDesTanzes(x, b, i)) } })
    }
}
