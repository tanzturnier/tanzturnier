// Ablauf einer Wertung ohne UIKit und ohne Netz: Anmelden, Auftrag, Eingaben, Entwurf, Abgleich, Absenden, Korrektur,
// Ende der Runde (docs/digitale-wertung.md, „Verhalten des Geräts“). Vorlage: src/server/web/digi/digi.js.
// Gegenstück: mobil/android/…/Wertung.kt, gleiche Regeln; gemeinsame Testfälle: tests/digi-ablauf.json. Zeiten in Sekunden.
import Foundation

/// Schnittstelle /api/digi/v<N>, die diese App spricht. Meldet der Turnierrechner eine andere, ist eine Seite zu alt.
let schnittstelle = 1
private let abgleichZeit = 3.0
private let kontaktZeit = 9.0       // so lange gilt die Verbindung nach der letzten Antwort als da
private let rueckkehrZeit = 10.0    // von der Quittung zur Startseite
private let doppeltippZeit = 0.6

/// Antwort des Turnierrechners; Status 0 = keine. `fremd` = Zertifikat passt nicht zum Fingerabdruck.
struct Antwort {
    let status: Int
    var json: Nachricht = [:]
    var fremd = false
    var fehler: String { wort(json["fehler"]) }
    /// Später noch einmal: keine Antwort oder der Rechner ist gerade nicht in der Lage.
    var spaeter: Bool { status == 0 || status >= 500 }
}

/// Rückfrage oder Hinweis über der Maske. Darunter `nummer`: Ziffern für eine Startnummer.
struct Rueckfrage {
    enum Art { case haupt, normal, gefahr }
    struct Knopf {
        let text: Satz
        let art: Art
        let tu: () -> Void
        init(_ text: Satz, _ art: Art, _ tu: @escaping () -> Void = {}) { self.text = text; self.art = art; self.tu = tu }
    }
    let titel: Satz
    let zeilen: [Satz]
    let knoepfe: [Knopf]
    let nummer: Nummernfeld?
    init(_ titel: Satz, _ zeilen: [Satz], _ knoepfe: [Knopf], nummer: Nummernfeld? = nil) {
        self.titel = titel; self.zeilen = zeilen; self.knoepfe = knoepfe; self.nummer = nummer
    }
}

/// Eine getippte Startnummer, höchstens vier Stellen.
final class Nummernfeld {
    private(set) var text = ""
    var zahl: Int? { Int(text) }
    func ziffer(_ z: Int) { if text.count < 4 && (z > 0 || !text.isEmpty) { text += "\(z)" } }
    func loesche() { text = String(text.dropLast()) }
}

/// Dauerhafter Speicher; jeder Eintrag ist nach der Rückkehr geschrieben. false = ging nicht.
protocol Ablage: AnyObject {
    func lies(_ name: String) -> Nachricht?
    func schreib(_ name: String, _ n: Nachricht) -> Bool
    func weg(_ name: String)
    func namen(_ praefix: String) -> [String]
}

protocol Wertungsumgebung: AnyObject {
    var jetzt: Double { get }
    func anfrage(_ methode: String, _ pfad: String, _ koerper: Nachricht?, _ sitzung: String?, _ fertig: @escaping (Antwort) -> Void)
    func zeichne()
    func frage(_ f: Rueckfrage)
    /// Diese Wertung ist zu Ende; das Objekt tut danach nichts mehr.
    func zurStartseite(_ text: Satz?)
}

struct Wertungsrichter: Equatable {
    let id: Int
    let kennung: String
    let name: String
    let sprache: String
    init(_ n: Nachricht) { id = zahl(n["id"]) ?? 0; kennung = wort(n["kennung"]); name = wort(n["name"]); sprache = wort(n["sprache"]) }
    var alsJson: Nachricht { ["id": id, "kennung": kennung, "name": name, "sprache": sprache] }
}

struct Summe: Equatable {
    let turnierId: Int
    let runde: Int
    let zahl: Int
    let turnier: String
    let turnierEn: String
    let name: String
    let nameEn: String
    init(_ r: Runde, _ zahl: Int) {
        turnierId = r.turnierId; runde = r.runde; self.zahl = zahl; turnier = r.turnier; turnierEn = r.turnierEn; name = r.name; nameEn = r.nameEn
    }
    init(_ n: Nachricht) {
        func z(_ k: String) -> Int { Digi.zahl(n[k]) ?? 0 }
        turnierId = z("turnierId"); runde = z("runde"); zahl = z("zahl")
        turnier = wort(n["turnier"]); turnierEn = wort(n["turnierEn"]); name = wort(n["name"]); nameEn = wort(n["nameEn"])
    }
    var alsJson: Nachricht { ["turnierId": turnierId, "runde": runde, "zahl": zahl, "turnier": turnier, "turnierEn": turnierEn, "name": name, "nameEn": nameEn] }
}

/// Was die Maske zeigt.
enum Ansicht: String { case verbindet, anmeldung, verdraengt, version, warten, geaendert, unbekannt, start, punkte, kreuze, plaetze, ajs, uebersicht, abgesendet }
enum Verbindungsstand { case an, aus, unklar }
struct Uhr {
    let sekunden: Int
    var text: String { "\(sekunden / 60):\(sekunden % 60 < 10 ? "0" : "")\(sekunden % 60)" }
    var rot: Bool { sekunden <= 15 }
    var bestaetigen: Bool { sekunden <= 10 }
}

/// Eine Wertung an einem Turnierrechner, vom Schein bis zur Rückkehr zur Startseite.
/// `rechner` trennt den Speicher: der Fingerabdruck, damit eine neue Adresse oder ein neuer Port nichts ändert.
final class Wertung {
    static let sprachen = ["de", "en"]
    private unowned let u: Wertungsumgebung
    private let ablage: Ablage
    private let rechner: String
    private let geraet: String
    private let geraetesprache: String
    /// Übung ohne Turnierrechner (Training.swift): Abmelden gibt es nicht, zurück geht es zur Übersicht.
    let training: Bool

    private var sitzung: String?
    private var filmsitzung: String?            // Schlüssel des QR-Films: die letzte Sitzung, auch wenn sie nicht mehr gilt
    private(set) var wr: Wertungsrichter?
    private(set) var veranstaltung = ""
    private var kennung = ""                    // der Veranstaltung; trennt gleiche Nummern verschiedener Turniere
    private(set) var runden: [Runde] = []
    private var auftrag: Data?                  // wie gespeichert
    private var boegen: [String: Bogen] = [:]
    private var aktiv: String?                  // Freigabe der gewählten Runde
    private var gesendet: (turnierId: Int, runde: Int, freigabe: String)? // zuletzt in dieser Sitzung abgesendet
    private var sprachwahl: (fuer: String, sprache: String)?
    private(set) var tanz = 0
    private(set) var heat = 0
    private var startseite = false              // Startseite der Runde, bis der erste Tanz geöffnet ist
    private(set) var feld: AjsFeld?             // darein schreibt die AJS-Tastatur
    private var blatt: (freigabe: String, heat: Int)? // AJS 24: zum Ändern noch einmal geöffneter Heat oder Auftritt
    /// Getroffene Wahl an der Grenze, bis zum Absenden zurückzunehmen, solange die Werte noch die der Wahl sind.
    struct Grenzrueck { let x: AjsUnklar, gewaehlt: [Int], vorher: [Int], nachher: [Int] }
    private var grenzruecken: [String: Grenzrueck] = [:]
    private var gewaehlt: (AjsUnklar, [Int])?  // AJS 24: an der Grenze schon angetippt, solange noch Paare fehlen
    private var ganze: [String: Int] = [:]     // AJS: ganze Zahl getippt, der Bruchteil fehlt noch: zählt nicht als Wert und wird nicht gesendet
    private var punkteingabe: String?           // Formation: Freigabe, deren Punkteingabe offen ist
    private(set) var punktfeld: Punktfeld?      // darein schreibt die Punkttastatur
    private(set) var striche: [[Int]] = []
    private var hinweise: [String: String] = [:]
    private var uhren: [String: Double] = [:]
    private var vorgegeben = ""                 // Freigabe, die der Turnierrechner vorgibt
    private var rueckkehr: Double?
    private var verdraengt = false
    private var meldetAn = false
    private(set) var meldung: Satz?             // auf der Anmeldeseite
    private(set) var pin = ""
    private var versionsfehler: String?
    private(set) var fremd = false
    private(set) var speicherfehler = false
    private var online = false
    private var gescheitert = false             // letzte Anfrage blieb ohne Antwort
    private var kontakt = 0.0
    private var naechster = 0.0
    private var zu = false
    private var letzterTipp = -doppeltippZeit
    var akku: (prozent: Int, laedt: Bool)?

    init(_ u: Wertungsumgebung, _ ablage: Ablage, rechner: String, geraet: String, geraetesprache: String, training: Bool = false) {
        self.training = training
        self.u = u; self.ablage = ablage; self.rechner = rechner; self.geraet = geraet; self.geraetesprache = geraetesprache
    }

    // MARK: Beginn und Ende

    /// Mit `schein` neu anmelden, sonst dort weiter, wo die App zuletzt war: auch ohne Turnierrechner.
    func starte(_ schein: String?) {
        if let schein { melde(["schein": schein], ersetzen: false); return }
        let s = ablage.lies("\(rechner)/sitzung") ?? [:]
        func nichtLeer(_ k: String) -> String? { let w = wort(s[k]); return w.isEmpty ? nil : w }
        sitzung = nichtLeer("sitzung")
        filmsitzung = nichtLeer("filmsitzung") ?? sitzung // ältere Fassungen merken sie nicht getrennt
        wr = karte(s["wr"]).map { Wertungsrichter($0) }
        aktiv = nichtLeer("aktiv")
        gesendet = karte(s["gesendet"]).map { (zahl($0["turnierId"]) ?? 0, zahl($0["runde"]) ?? 0, wort($0["freigabe"])) }
        sprachwahl = karte(s["sprachwahl"]).map { (wort($0["fuer"]), wort($0["sprache"])) }
        verdraengt = wahr(s["verdraengt"])
        if let wr, let a = ablage.lies("\(rechner)/\(wr.id)/auftrag") { setzeAuftrag(a); auftrag = jsonDaten(a) }
        startseite = unberuehrt
        zeige()
        gleicheAb()
    }

    /// Die Turnierleitung verlässt die Wertung. Alles bleibt gespeichert.
    func schliesse() { zu = true }

    private func merkeSitzung() {
        var n: Nachricht = ["verdraengt": verdraengt]
        if let sitzung { n["sitzung"] = sitzung }
        if let filmsitzung { n["filmsitzung"] = filmsitzung }
        if let wr { n["wr"] = wr.alsJson }
        if let aktiv { n["aktiv"] = aktiv }
        if let g = gesendet { n["gesendet"] = ["turnierId": g.turnierId, "runde": g.runde, "freigabe": g.freigabe] as Nachricht }
        if let s = sprachwahl { n["sprachwahl"] = ["fuer": s.fuer, "sprache": s.sprache] }
        schreib("\(rechner)/sitzung", n)
    }
    private func schreib(_ name: String, _ n: Nachricht) { speicherfehler = !ablage.schreib(name, n) }

    func takt() {
        if zu { return }
        if u.jetzt >= naechster { gleicheAb() }
        pruefeRueckkehr()
        if warntOhne != gezeigtOhne { zeige() } // die Karenz läuft auch ohne Antwort ab
    }

    // MARK: Bögen

    private func ort(_ freigabe: String) -> String { "\(rechner)/\(wr?.id ?? 0)/bogen/\(kennung)/\(freigabe)" }
    func bogen(_ r: Runde) -> Bogen {
        if let b = boegen[r.freigabe] { return b }
        let alt = ablage.lies(ort(r.freigabe)).map { Bogen($0) }
        let b = alt?.passtZu(r) == true ? alt! : r.leererBogen()
        boegen[r.freigabe] = b
        return b
    }
    private func speichere(_ r: Runde, _ b: Bogen) { b.gehoertZu(r); schreib(ort(r.freigabe), b.alsJson) }

    /// Neu freigegeben, während hier noch etwas zu übertragen war: Der Bogen zieht zur neuen Kennung um.
    private func uebernimmAlte() {
        for name in ablage.namen(ort("")) where !runden.contains(where: { ort($0.freigabe) == name }) {
            guard let alt = ablage.lies(name).map({ Bogen($0) }), alt.ausstehend || alt.abgesendet || alt.revision > 0,
                  let neu = runden.first(where: { $0.passt && $0.turnierId == alt.turnierId && $0.runde == alt.runde && $0.tanz == alt.tanz }),
                  ablage.lies(ort(neu.freigabe)) == nil else { continue }
            if alt.abdruck == neu.abdruck {
                if !alt.offen { continue }
                alt.gesendet = 0
                boegen[neu.freigabe] = alt
                speichere(neu, alt)
            } else if (alt.offen || neu.bogen == nil) && behaeltTaenze(neu, alt) {
                hinweise[neu.freigabe] = "taenzeGeaendert"
            } else {
                // Kam nur ein Paar dazu, hat der Turnierrechner den Bogen schon angepasst; die Merkpunkte kennt nur dieses Gerät.
                if alt.offen || neu.bogen == nil { hinweise[neu.freigabe] = "nichtUebertragen" }
                else if !neu.gleicheTaenze(alt.abdruck) { hinweise[neu.freigabe] = "taenzeGeaendert" } // neu zu bestätigen
                if !alt.merk.isEmpty && neu.gleicheTaenze(alt.abdruck) {
                    let b = neu.leererBogen()
                    b.merk = alt.merk
                    boegen[neu.freigabe] = b
                    speichere(neu, b)
                }
            }
            ablage.weg(name)
        }
    }
    /// Nur die Tänze haben sich geändert: Was für die übrigen eingegeben ist, bleibt (wie am Turnierrechner). Zu bestätigen und zu
    /// unterschreiben ist neu. Punkte je Gebiet und „L“ hängen an der Stelle des Tanzes, die gibt es dort nicht mehr.
    private func behaeltTaenze(_ neu: Runde, _ alt: Bogen) -> Bool {
        guard let namen = neu.alteTaenze(alt.abdruck) else { return false }
        let stelle: [Int?] = neu.taenze.map { namen.firstIndex(of: $0.name) }
        if neu.istAjs || !neu.gebiete.isEmpty || alt.lifts.contains(where: { !$0.isEmpty }) { return false }
        if stelle.allSatisfy({ $0 == nil }) || Set(namen).count != namen.count || alt.werte.count != namen.count { return false }
        // Ein anderes Gerät hat weitergewertet.
        if let stand = neu.bogen, wahr(stand["abgesendet"]) || (stand["eigen"] != nil && !wahr(stand["eigen"])) { return false }
        let b = neu.leererBogen()
        for (t, i) in stelle.enumerated() { if let i { b.werte[t] = alt.werte[i] } }
        guard b.passtZu(neu) else { return false }
        b.gesendet = zahl(neu.bogen?["revision"]) ?? 0
        b.revision = max(b.gesendet, alt.revision) + 1 // damit dieser Stand gilt und noch hinausgeht
        b.verworfen = zahl(neu.bogen?["verworfen"]) ?? 0
        for (k, n) in alt.merk {
            let teile = k.split(separator: ":")
            guard teile.count == 2, let i = Int(teile[0]), let t = stelle.firstIndex(where: { $0 == i }) else { continue }
            b.merk["\(t):\(teile[1])"] = n
        }
        boegen[neu.freigabe] = b
        speichere(neu, b)
        return true
    }

    private var aktiveRunde: Runde? { runden.first { $0.freigabe == aktiv } }
    private var wertbareRunde: Runde? { aktiveRunde.flatMap { $0.passt && $0.bekannt ? $0 : nil } }
    private var wertbar: [Runde] { runden.filter { $0.passt && $0.bekannt } }
    private var ungesendet: Int { wertbar.filter { bogen($0).offen }.count }
    /// Etwas, das nur dieses Gerät noch loswird. Freigaben, die es am Turnierrechner nicht mehr gibt, halten niemanden fest; ihr Bogen bleibt liegen.
    private var haeltFest: Bool { wr != nil && ungesendet > 0 }

    // MARK: Anmelden und abmelden

    private func melde(_ daten: Nachricht, ersetzen: Bool) {
        meldetAn = true
        meldung = Satz("pruefe")
        zeige()
        u.anfrage("POST", "anmelden", daten.merging(["geraet": geraet, "ersetzen": ersetzen]) { _, b in b }, nil) { [weak self] a in
            guard let self, !self.zu else { return }
            self.netz(a)
            let neu = karte(a.json["wertungsrichter"]).map { Wertungsrichter($0) }
            if a.status == 200, let neu {
                self.meldetAn = false
                self.meldung = nil
                self.pin = ""
                self.verdraengt = false
                self.versionsfehler = nil
                if self.wr?.id != neu.id {
                    let s = self.ablage.lies("\(self.rechner)/sitzung")
                    let zuletzt = wort(s?["aktiv"])
                    self.aktiv = zahl(karte(s?["wr"])?["id"]) == neu.id && !zuletzt.isEmpty ? zuletzt : nil
                    self.boegen = [:]
                    self.runden = []
                    self.auftrag = nil
                }
                self.wr = neu
                self.holtStand = true
                self.geholt = false
                self.sitzung = wort(a.json["sitzung"])
                self.filmsitzung = self.sitzung
                self.gesendet = nil
                self.sprachwahl = nil
                self.merkeSitzung()
                self.zeige()
                self.gleicheAb()
                return
            }
            if a.fehler == "bereits_angemeldet" {
                self.meldung = nil
                let w = [neu?.kennung ?? "", neu?.name ?? ""].filter { !$0.isEmpty }.joined(separator: " – ")
                let belegt = wahr(a.json["andererVerbunden"]) // dort wertet gerade jemand: eher ist die PIN vertippt
                self.u.frage(Rueckfrage(
                    Satz("uebernehmenTitel"), [Satz("uebernehmenText", .wort(w))] + (belegt ? [Satz("uebernehmenAnderes")] : []),
                    [.init(Satz("uebernehmen"), belegt ? .gefahr : .haupt) { [weak self] in self?.melde(daten, ersetzen: true) },
                     .init(Satz("abbrechen"), belegt ? .haupt : .normal) { [weak self] in self?.meldetAn = false; self?.zeige() }]))
                self.zeige()
                return
            }
            self.meldetAn = false
            self.pin = ""
            if a.fremd { self.meldung = Satz("fremd") }
            else if a.status == 0 { self.meldung = Satz("keinServer") }
            else if self.pruefeVersion(a) { self.meldung = self.versionsfehler.map { Satz($0) }; self.versionsfehler = nil }
            else {
                switch a.fehler {
                case "pin_falsch": self.meldung = Satz("pinFalsch")
                case "schein_ungueltig": self.meldung = Satz("scheinUngueltig")
                case "zu_viele_versuche": self.meldung = Satz("zuViele", zahl(a.json["sekunden"]) ?? 30)
                case "geraet_gebunden": self.meldung = Satz("f_geraet_gebunden")
                default: self.meldung = Satz("fehlerAllgemein", a.status)
                }
            }
            self.zeige()
        }
    }

    func ziffer(_ z: Int) {
        if meldetAn || pin.count >= 6 { return }
        pin += "\(z)"
        meldung = nil
        if pin.count == 6 { melde(["pin": pin], ersetzen: false) } else { zeige() }
    }
    func loescheZiffer(alle: Bool) { pin = alle ? "" : String(pin.dropLast()); zeige() }
    func neuAnmelden() { verdraengt = false; merkeSitzung(); zeige() }

    func abmelden() {
        guard let s = sitzung else { return }
        u.anfrage("POST", "abmelden", nil, s) { _ in } // kommt es nicht an, beendet die Meldung der App die Sitzung
        sitzung = nil
        filmsitzung = nil
        filminhalt = nil
        sprachwahl = nil
        rueckkehr = nil
        merkeSitzung()
        zeige()
    }

    private func sitzungVerloren(_ a: Antwort) {
        sitzung = nil
        filminhalt = nil
        verdraengt = a.fehler == "verdraengt"
        merkeSitzung()
        zeige()
    }

    // MARK: Netz

    private func netz(_ a: Antwort) {
        gescheitert = a.status == 0
        online = !gescheitert
        fremd = a.fremd
        if online { kontakt = u.jetzt }
    }

    /// true: App und Turnierrechner sprechen nicht dieselbe Schnittstelle.
    private func pruefeVersion(_ a: Antwort) -> Bool {
        if a.status != 200 && a.fehler != "version" && a.status != 404 { return false }
        guard let v = zahl(a.json["version"]) ?? (a.status == 200 || a.fehler.isEmpty ? 0 : nil) else { return false }
        versionsfehler = v == schnittstelle ? nil : v > schnittstelle ? "versionApp" : "versionRechner"
        return versionsfehler != nil
    }

    private var laeuft = false
    private var nochmal = false
    private var holtStand = false     // frisch angemeldet: erst den Stand des Turnierrechners holen, dann weiterwerten
    private var geholt = false        // seit Start und Anmeldung kam ein Auftrag: Erst dann sagt Runde.bogen, was der Turnierrechner hat
    private var rechnerfehler = false

    /// Holt den Auftrag und sendet Entwürfe und Abgaben nach. Läuft alle drei Sekunden und bei jeder Meldung über den WebSocket.
    func gleicheAb() {
        if zu { return }
        naechster = u.jetzt + abgleichZeit
        guard let s = sitzung else { return }
        if laeuft { nochmal = true; return }
        laeuft = true
        let film = filminhalt // kam vor dieser Anfrage: Ihre Antwort ist damit frisch genug
        let stand = akku.map { "?akku=\($0.prozent)&laedt=\($0.laedt ? 1 : 0)" } ?? ""
        u.anfrage("GET", "auftrag\(stand)", nil, s) { [weak self] a in
            guard let self, !self.zu else { return }
            self.netz(a)
            if s == self.sitzung { self.holtStand = false }
            if s != self.sitzung { self.fertig() }
            else if a.status == 401 { self.sitzungVerloren(a); self.fertig() }
            else if self.pruefeVersion(a) || a.status != 200 {
                if film != nil { self.filminhalt = nil; self.sageFilm([Satz("filmKeinNetz")]) }
                self.zeige()
                self.fertig()
            } else {
                self.uebernimm(a.json)
                self.geholt = true
                if let film { self.filminhalt = nil; self.pruefeFilm(film) }
                self.sendeNach(self.wertbar.filter { self.bogen($0).offen }[...], s) { [weak self] in self?.pruefeRueckkehr(); self?.fertig() }
            }
        }
    }
    private func fertig() {
        laeuft = false
        if nochmal { nochmal = false; gleicheAb() }
    }

    private func sendeNach(_ offen: ArraySlice<Runde>, _ s: String, _ danach: @escaping () -> Void) {
        guard let r = offen.first else { danach(); return }
        let weiter: (Bool) -> Void = { [weak self] gut in
            guard let self else { return }
            if gut && self.sitzung == s { self.sendeNach(offen.dropFirst(), s, danach) } else { danach() }
        }
        if bogen(r).ausstehend { sendeAb(r, weiter) } else { sendeEntwurf(r); weiter(true) }
    }

    /// Runden und Namen aus einem Auftrag, frisch geholt oder gespeichert.
    private func setzeAuftrag(_ n: Nachricht) {
        let k = wort(n["veranstaltungskennung"])
        if k != kennung { boegen = [:] }
        kennung = k
        veranstaltung = wort(n["veranstaltung"])
        runden = liste(n["runden"]).compactMap { karte($0) }.map { Runde($0) }
        vorgegeben = wort(n["vorgabe"])
        fremdeSummen = liste(n["pruefsummen"]).compactMap { karte($0) }.map { x in
            var y = x
            y["name"] = x["rundenName"]; y["nameEn"] = x["rundenNameEn"]
            return Summe(y)
        }
        for r in runden where boegen[r.freigabe]?.passtZu(r) == false { boegen[r.freigabe] = nil }
        ordne()
    }

    private func uebernimm(_ n: Nachricht) {
        if let neu = karte(n["wertungsrichter"]).map({ Wertungsrichter($0) }), neu.id == wr?.id, neu != wr { wr = neu; merkeSitzung() }
        // Restzeit und Bogen ändern sich ständig; nach einem Neustart zählt der Bogen auf dem Gerät.
        var bleibt = n
        bleibt["runden"] = liste(n["runden"]).compactMap { karte($0) }.map { $0.filter { $0.key != "uhr" && $0.key != "bogen" } }
        setzeAuftrag(n)
        let daten = jsonDaten(bleibt) ?? Data()
        if daten != auftrag || speicherfehler { schreib("\(rechner)/\(wr?.id ?? 0)/auftrag", bleibt) }
        auftrag = daten
        uebernimmAlte()
        for r in runden {
            merkeUhr(r)
            if !r.passt { hinweise[r.freigabe] = "rundeGeaendert"; continue }
            if hinweise[r.freigabe] == "rundeGeaendert" { hinweise[r.freigabe] = nil }
            if !r.bekannt { continue }
            let b = bogen(r)
            let alt = jsonDaten(b.alsJson)
            if let h = b.gleicheAb(r) {
                hinweise[r.freigabe] = h
                if r.freigabe == aktiv { striche = []; tanz = 0; heat = 0; startseite = false }
            }
            if jsonDaten(b.alsJson) != alt { speichere(r, b) }
            if b.abgesendet { merkeSumme(r) }
        }
        folgeVorgabe()
        zeige()
    }

    /// Zeigt die vorgegebene Runde. Eine begonnene bleibt bis zum Absenden, die Quittung dieser Sitzung
    /// bis zur Rückkehr oder „Zur nächsten Runde“. Bei absoluter Wertung geht es gleich zum nächsten Tanz.
    private func folgeVorgabe() {
        guard let v = vorgabe else { return }
        let j = aktiveRunde
        if v.freigabe == j?.freigabe { return }
        if let j, j.passt, j.bekannt {
            let b = bogen(j)
            if b.ausstehend || (!b.abgesendet && b.revision > 0) { return }
            let naechsterTanz = v.istAjs && v.turnierId == j.turnierId && v.runde == j.runde
            if b.abgesendet && (naechste == nil || (gesendet?.freigabe == j.freigabe && !naechsterTanz)) { return }
        }
        waehle(v.freigabe)
    }

    /// Punkte je Wertungsgebiet und Lifts gehen nur bei Runden mit, die danach fragen.
    private func mitZusatz(_ n: Nachricht, _ r: Runde, _ b: Bogen) -> Nachricht {
        var x = n
        if !r.gebiete.isEmpty { x["gebiete"] = b.gebiete; x["punkte"] = b.punkte }
        if r.lift { x["lifts"] = b.lifts }
        return x
    }

    private func sendeAb(_ r: Runde, _ danach: @escaping (Bool) -> Void) {
        guard let s = sitzung else { danach(false); return }
        let b = bogen(r)
        u.anfrage("POST", "runde/\(r.freigabe)/absenden", mitZusatz([
            "revision": b.revision, "werte": b.werte, "werte2": b.werte2, "verworfen": b.verworfen, "bestaetigt": b.bestaetigt, "fest": b.fest,
            "unterschrift": b.unterschrift,
        ], r, b), s) { [weak self] a in
            guard let self, !self.zu else { return }
            self.netz(a)
            if self.sitzung != s { danach(false); return }
            self.rechnerfehler = a.status >= 500 // nicht angenommen, aber auch nicht abgelehnt: Die Abgabe bleibt ausstehend
            if a.spaeter { self.zeige(); danach(false); return }
            if a.status == 401 { self.sitzungVerloren(a); danach(false); return }
            b.ausstehend = false
            if a.status == 200 || a.fehler == "abgesendet" {
                b.abgesendet = true
                if a.status == 200 {
                    b.gesendet = b.revision
                    b.kurz = wort(a.json["kurz"])
                    b.wdsf = zahl(a.json["wdsf"])
                }
                self.gesendet = (r.turnierId, r.runde, r.freigabe)
                self.merkeSitzung()
                self.striche = []
                self.nochmal = true // ist damit die Runde fertig?
            } else if a.fehler == "entwurf_verworfen" {
                let leer = r.leererBogen()
                b.werte = leer.werte
                b.werte2 = leer.werte2
                b.verworfen += 1
                b.fest = []
                b.lifts = []
                b.vergissPunkte()
            } else if a.fehler == "warnung" {
                let frage = Regeln.absendefrage(r, b, liste(a.json["warnungen"]).map { wort($0) })
                self.frageAbweichung(r, frage.pruefen, frage.zeilen)
            } else {
                if a.fehler == "tanz_bestaetigt" { b.revision = 0; b.gesendet = 0 } // der bestätigte Stand am Turnierrechner gilt, der nächste Abgleich holt ihn
                let selbst = Regeln.maengel(r, b)
                self.u.frage(Rueckfrage(Satz("fehlerAllgemein", .satz(self.ablehnung(a))), selbst.isEmpty ? liste(a.json["meldungen"]).map { Satz("roh", .wort(wort($0))) } : selbst,
                                        [.init(Satz("zurWertung"), .haupt)]))
            }
            self.speichere(r, b)
            if b.abgesendet { self.merkeSumme(r) }
            self.zeige()
            danach(true)
        }
    }
    /// Text zum Fehlercode; kennt die App ihn nicht, der deutsche Text des Turnierrechners.
    private func ablehnung(_ a: Antwort) -> Satz {
        let t = wort(a.json["text"])
        return Satz("f_\(a.fehler)", .wort(t.isEmpty ? "\(a.status)" : t))
    }

    // Je Runde nur eine Übertragung gleichzeitig; nach der Quittung folgt sofort der jüngste Stand.
    private var laufend: Set<String> = []
    private func sendeEntwurf(_ r: Runde) {
        guard let s = sitzung else { return }
        let b = bogen(r)
        guard !b.abgesendet, !b.ausstehend, b.revision > b.gesendet, laufend.insert("\(s):\(r.freigabe)").inserted else { return }
        let revision = b.revision
        let koerper: Nachricht = ["revision": revision, "werte": b.werte, "werte2": b.werte2, "verworfen": b.verworfen, "fest": b.fest]
        u.anfrage("PUT", "runde/\(r.freigabe)/entwurf", mitZusatz(koerper, r, b), s) { [weak self] a in
            guard let self else { return }
            self.laufend.remove("\(s):\(r.freigabe)")
            if self.zu { return }
            self.netz(a)
            if self.sitzung != s { return }
            if a.status == 401 { self.sitzungVerloren(a); return }
            let jetziger = self.bogen(r)
            if a.fehler == "tanz_bestaetigt" { jetziger.revision = 0; jetziger.gesendet = 0; self.speichere(r, jetziger) } // Stand des Turnierrechners gilt
            // Nur eine echte Quittung zählt. Ging sie verloren, bestätigt der nächste Auftrag den Stand.
            if a.status == 200 && !wahr(a.json["veraltet"]) && zahl(a.json["revision"]) == revision {
                jetziger.gesendet = max(jetziger.gesendet, revision)
                self.speichere(r, jetziger)
                self.sendeEntwurf(r)
            }
            self.zeige()
        }
    }

    // MARK: QR-Film: Ungesendetes auf ein anderes Digi (digi-kommunikation.md 6.6a)

    /// Alles, was nur dieses Gerät hat, nicht nur die gezeigte Runde.
    var filmboegen: [(runde: Runde, bogen: Bogen)] { training || wr == nil ? [] : wertbar.map { ($0, bogen($0)) }.filter { $0.1.offen } }
    /// Auch ohne Sitzung: Ein verdrängtes Gerät hat vielleicht noch Ungesendetes.
    var kannFilmZeigen: Bool { filmsitzung != nil && !filmboegen.isEmpty }
    private var filmbilder: (sitzung: String, inhalt: Data, bilder: [String])?
    /// Die Bilder des Films, leer = nichts offen. Gewürfelt wird nur einmal je Stand, sonst wechselte der Film beim Zeigen.
    func film() -> [String] {
        guard let s = filmsitzung, let wr, kannFilmZeigen, let inhalt = jsonDaten(Film.inhalt(kennung, wr.id, filmboegen.map { ($0.runde.freigabe, $0.bogen) })) else { return [] }
        if let f = filmbilder, f.sitzung == s, f.inhalt == inhalt { return f.bilder }
        guard let film = Film.packe(inhalt).flatMap({ Film.verschluessle($0, s, Film.nonce()) }) else { return [] }
        let bilder = Film.bilder(film)
        filmbilder = (s, inhalt, bilder)
        return bilder
    }

    var kannFilmHolen: Bool { sitzung != nil && !training && versionsfehler == nil }
    private var filminhalt: Nachricht? // geöffnet, wartet auf den frischen Stand des Turnierrechners
    /// Lässt den gelesenen Film vom Turnierrechner öffnen und übernimmt ihn. Das Ergebnis kommt immer als Rückfrage oder Meldung.
    func holeFilm(_ film: String) {
        guard let s = sitzung, kannFilmHolen else { return }
        if holtStand || !geholt { sageFilm([Satz("filmKeinNetz")]); gleicheAb(); return }
        u.anfrage("POST", "film", ["film": film], s) { [weak self] a in
            guard let self, !self.zu else { return }
            self.netz(a)
            if self.sitzung != s { return }
            if a.status == 401 { self.sitzungVerloren(a); return }
            if a.status == 0 { self.sageFilm([Satz("filmKeinNetz")]) }
            else if a.status == 200, let inhalt = karte(a.json["inhalt"]) { self.filminhalt = inhalt; self.gleicheAb() } // der Auftrag kann älter sein als das zuletzt Gesendete
            else if a.fehler.hasPrefix("film_") { self.sageFilm([self.ablehnung(a)]) }
            else { self.sageFilm([Satz("fehlerAllgemein", .satz(self.ablehnung(a)))]) } // etwa ein Turnierrechner, der den Film nicht kennt
            self.zeige()
        }
    }
    private func sageFilm(_ zeilen: [Satz]) { u.frage(Rueckfrage(Satz("filmHolen"), zeilen, [.init(Satz("zurWertung"), .haupt)])) }

    private func pruefeFilm(_ n: Nachricht) {
        guard wort(n["v"]) == kennung, let id = zahl(n["wr"]), id == wr?.id else { sageFilm([Satz("filmPasstNicht")]); return }
        uebernimmFilm(liste(n["boegen"]).compactMap { karte($0) }.map { (wort($0["freigabe"]), Film.bogen($0)) }, behalten: nil)
    }
    /// `behalten`: Antwort auf die Rückfrage, diese Freigaben bleiben, wie sie sind; nil = noch nicht gefragt. Bis dahin ändert sich nichts.
    private func uebernimmFilm(_ boegen: [(String, Bogen)], behalten: Set<String>?) {
        let staende = boegen.map { freigabe, film -> (runde: Runde?, film: Bogen, stand: Filmstand) in
            let r = runden.first { $0.freigabe == freigabe }
            return (r, film, Regeln.filmstand(r, r.flatMap { $0.passt && $0.bekannt ? bogen($0) : nil }, film))
        }
        let fraglich = Set(staende.filter { $0.stand == .frage }.compactMap { $0.runde?.freigabe })
        if behalten == nil && !fraglich.isEmpty {
            let s = sitzung
            // Der Stand wird danach neu geprüft, er kann sich inzwischen geändert haben.
            func antwort(_ behalten: Set<String>) -> () -> Void {
                { [weak self] in if let self, !self.zu, self.sitzung == s { self.uebernimmFilm(boegen, behalten: behalten); self.gleicheAb() } }
            }
            u.frage(Rueckfrage(Satz("filmFrageTitel"), [Satz("filmFrageText")], [.init(Satz("filmErsetzen"), .gefahr, antwort([])), .init(Satz("filmBehalten"), .haupt, antwort(fraglich))]))
            return
        }
        var uebernommen = false
        for x in staende where x.stand == .neu || x.stand == .frage {
            guard let r = x.runde, behalten?.contains(r.freigabe) != true else { continue }
            let b = bogen(r)
            Regeln.uebernimmFilm(r, b, x.film)
            speichere(r, b)
            if r.freigabe == aktiv { zeigeVonVorn() }
            uebernommen = true
        }
        var zeilen = uebernommen ? [Satz("filmFertig")] : []
        for x in staende { if let h = x.stand.satz, !zeilen.contains(Satz(h)) { zeilen.append(Satz(h)) } }
        if !zeilen.isEmpty { sageFilm(zeilen) } else if staende.allSatisfy({ $0.stand == .gleich }) { sageFilm([Satz("filmGleich")]) }
        zeige()
    }
    /// Der gezeigte Bogen ist ein anderer geworden: Nichts Angefangenes gilt mehr.
    private func zeigeVonVorn() {
        tanz = 0
        heat = 0
        startseite = false
        striche = []
        liftFuer = nil
        feld = nil
        ganze = [:]
        blatt = nil
        gewaehlt = nil
        grenzruecken = [:]
        punkteingabe = nil
        punktfeld = nil
    }

    // MARK: Eingaben

    /// Ändert den Bogen der gewählten Runde, speichert und sendet ihn.
    private func aendere(_ tu: (Runde, Bogen) -> Void) {
        guard let r = wertbareRunde, sitzung != nil else { return }
        let b = bogen(r)
        if b.abgesendet || b.ausstehend { return }
        tu(r, b)
        startseite = false
        b.revision += 1
        speichere(r, b)
        sendeEntwurf(r)
        zeige()
    }

    func kreuz(_ nr: Int) { if liftAn { lift(nr) } else { aendere { r, b in Regeln.wechsleKreuz(r, b, tanz, nr) } } }
    func platz(_ nr: Int, _ p: Int) { aendere { r, b in b.werte[tanz][r.spalte(nr)] = b.werte[tanz][r.spalte(nr)] == p ? 0 : p } }
    /// Nach „L“ in der Fußzeile gibt der nächste Tipp auf ein Paar ein „L“, danach wird wieder normal gewertet.
    var liftAn: Bool { liftFuer.map { $0.freigabe == aktiv && $0.tanz == tanz } ?? false }
    private var liftFuer: (freigabe: String, tanz: Int)?
    func liftWerten() {
        guard let r = wertbareRunde, r.lift else { return }
        liftFuer = liftAn ? nil : (r.freigabe, tanz)
        zeige()
    }
    /// „L“ für ein Paar im gezeigten Tanz, noch einmal nimmt es zurück.
    func lift(_ nr: Int) {
        liftFuer = nil
        if aktiveRunde?.lift == true { aendere { r, b in Regeln.wechsleLift(r, b, tanz, nr) } }
    }
    /// Merkpunkt für den gezeigten Tanz. Keine neue Revision: Es gibt nichts zu senden.
    func merke(_ nr: Int) {
        guard let r = wertbareRunde, r.merkpunkte, sitzung != nil, !r.taenze[tanz].ausgefallen.contains(nr) else { return }
        let b = bogen(r)
        if b.abgesendet || b.ausstehend { return }
        startseite = false
        b.merkeWeiter(tanz, nr)
        speichere(r, b)
        zeige()
    }
    /// Alle mit `m` Merkpunkten im gezeigten Tanz ankreuzen. Anders als die Merkpunkte selbst sind das Wertungen.
    func merkKreuze(_ m: Int) {
        guard let r = wertbareRunde, r.istKreuze, r.merkKreuze, !Regeln.vorgemerkt(r, bogen(r), tanz, m).isEmpty else { return }
        aendere { r, b in Regeln.uebernimmMerk(r, b, tanz, m) }
    }
    func waehleFeld(_ f: AjsFeld) { feld = f; zeige() }
    private func feldname(_ f: AjsFeld) -> String { "\(f.nr)/\(f.k)" }
    private func setze(_ r: Runde, _ b: Bogen, _ f: AjsFeld, _ wert: Int) {
        b.setzeAjs(f.k, r.spalte(f.nr), wert)
    }
    private func ajsWert(_ r: Runde, _ f: AjsFeld) -> Int { bogen(r).ajsWert(f.k, r.spalte(f.nr)) }
    /// AJS 24: ein bestätigter Heat oder Auftritt, der zum Ändern offen ist.
    var geoeffnet: Bool { blatt != nil && blatt?.freigabe == aktiveRunde?.freigabe }
    func oeffneHeat(_ h: Int, _ nr: Int? = nil) {
        guard let r = wertbareRunde, r.ajs?.skating == true else { return }
        let alle = Regeln.heats(r, 0)
        guard alle.indices.contains(h) else { return }
        blatt = (r.freigabe, h)
        feld = AjsFeld(nr: nr ?? alle[h][0])
        zeige()
    }
    func grenzwahl(_ x: AjsUnklar) -> [Int] { gewaehlt.flatMap { $0.0 == x ? $0.1 : nil } ?? [] }
    /// Gleichstand an der Grenze: Ein Tipp wählt ein Paar oder nimmt es zurück. Mit dem letzten ändern sich die Werte.
    func waehleAnGrenze(_ x: AjsUnklar, _ nr: Int) {
        guard tippFrei() else { return }
        let alt = grenzwahl(x)
        let neu = alt.contains(nr) ? alt.filter { $0 != nr } : alt + [nr]
        if neu.count < x.waehlen { gewaehlt = (x, neu); zeige(); return }
        gewaehlt = nil
        aendere { r, b in
            guard Regeln.ajsUnklar(r, b).contains(x) else { return }
            let vorher = werte(r, x)
            Regeln.ajsWaehle(r, b, x, neu)
            grenzruecken["\(r.freigabe):\(x.k)"] = Grenzrueck(x: x, gewaehlt: neu, vorher: vorher, nachher: werte(r, x))
        }
    }
    private func werte(_ r: Runde, _ x: AjsUnklar) -> [Int] { x.nummern.map { ajsWert(r, AjsFeld(nr: $0, k: x.k)) } }
    func grenzrueck(_ k: Int) -> Grenzrueck? {
        guard let r = aktiveRunde, let g = grenzruecken["\(r.freigabe):\(k)"], werte(r, g.x) == g.nachher else { return nil }
        return g
    }
    func nimmWahlZurueck(_ k: Int) {
        guard tippFrei(), let g = grenzrueck(k) else { return }
        aendere { r, b in
            for (i, nr) in g.x.nummern.enumerated() { b.setzeAjs(k, r.spalte(nr), g.vorher[i]) }
            grenzruecken["\(r.freigabe):\(k)"] = nil
        }
    }
    /// Die ganze Zahl eines Felds, auch solange der Bruchteil fehlt; -1 = noch nichts getippt.
    func ajsGanze(_ f: AjsFeld) -> Int {
        guard let r = aktiveRunde, r.istAjs, r.startnummern.contains(f.nr) else { return -1 }
        let v = ajsWert(r, f)
        return v >= 0 ? v / 100 : ganze[feldname(f)] ?? -1
    }
    /// Erster Tipp: Der Bruchteil ist nie vorbelegt, bis er getippt ist, fehlt der Wert. Nur wo es keine Wahl gibt (10), steht er gleich fest.
    func ajsTippeGanze(_ z: Int) {
        guard let f = feld, let r = aktiveRunde, let a = r.ajs, z != ajsGanze(f) else { return }
        let teile = Regeln.ajsTeile(a).filter { z * 100 + $0 >= a.min && z * 100 + $0 <= a.max && Regeln.ajsBelegt(r, bogen(r), f, z * 100 + $0) == 0 }
        if teile.count == 1 { ajs(z * 100 + teile[0]); return }
        ganze[feldname(f)] = z
        if ajsWert(r, f) >= 0 { aendere { r, b in setze(r, b, f, -1) } } else { zeige() }
    }
    /// Zweiter Tipp.
    func ajsTippeTeil(_ teil: Int) {
        guard let f = feld, ajsGanze(f) >= 0 else { return }
        ajs(ajsGanze(f) * 100 + teil)
    }
    /// Ein vollständiger Wert; es geht zum nächsten offenen Feld.
    func ajs(_ wert: Int) {
        guard let f = feld else { return }
        if let r = aktiveRunde, r.istAjs, Regeln.ajsBelegt(r, bogen(r), f, wert) > 0 { return }
        ganze[feldname(f)] = nil
        aendere { r, b in
            setze(r, b, f, wert)
            let h = Regeln.heats(r, 0)[heat]
            func ort(_ x: AjsFeld) -> Int { (h.firstIndex(of: x.nr) ?? -1) * (r.ajs?.spalten ?? 1) + x.k }
            let offen = Regeln.ajsOffen(r, b, h)
            if let n = offen.first(where: { ort($0) > ort(f) }) ?? offen.first { feld = n }
        }
    }
    func waehlePunktfeld(_ f: Punktfeld) { punktfeld = f; zeige() }
    /// Ein Tipp je Wert, danach springt die Eingabe zum nächsten offenen Feld.
    func punkte(_ wert: Int) {
        guard let f = punktfeld else { return }
        aendere { r, b in
            var p = Regeln.punkteVon(r, b)
            p[f.gebiet][r.spalte(f.nr)] = wert
            b.punkte = p
            b.gebiete = r.kuerzel
            func ort(_ x: Punktfeld) -> Int { (r.folge.firstIndex(of: x.nr) ?? -1) * r.gebiete.count + x.gebiet }
            let offen = Regeln.punkteOffen(r, b)
            if let n = offen.first(where: { ort($0) > ort(f) }) ?? offen.first { punktfeld = n }
        }
    }
    var punkteFertig: Bool { wertbareRunde.map { Regeln.punkteOffen($0, bogen($0)).isEmpty } == true }
    /// Von den Punkten zu den Kreuzen oder Plätzen, aus den Summen vorbelegt.
    func punkteWeiter() {
        guard ansicht == .punkte, punkteFertig, tippFrei() else { return }
        aendere { r, b in
            Regeln.uebernimmPunkte(r, b)
            punkteingabe = nil
            punktfeld = nil
        }
    }
    func aenderePunkte() { punkteingabe = aktiv; zeige() }
    func waehleTanz(_ i: Int) { liftFuer = nil; tanz = i; heat = 0; startseite = false; zeige() }
    func waehleHeat(_ h: Int) { heat = h; startseite = false; zeige() }
    func zeigeStart() { liftFuer = nil; startseite = true; zeige() }
    /// Der Turnierrechner gibt genau eine Runde vor, ausgewählt wird hier nie. Ein älterer Rechner nennt keine: dann die erste offene.
    private var vorgabe: Runde? { runden.first { $0.freigabe == vorgegeben } ?? wertbar.first { !bogen($0).abgesendet } ?? runden.last }
    /// Was nach der Quittung folgt; nil = nichts mehr offen.
    private var naechste: Runde? { vorgabe.flatMap { $0.freigabe != gezeigteRunde?.freigabe && !($0.passt && $0.bekannt && bogen($0).abgesendet) ? $0 : nil } }
    var hatNaechste: Bool { naechste != nil }
    func naechsteRunde() {
        if let n = naechste { waehle(n.freigabe) }
        zeige()
    }
    /// Eine neue Runde beginnt mit ihrer Startseite; wer schon gewertet hat, landet gleich im Tanz.
    private var unberuehrt: Bool { aktiveRunde.map { $0.passt && $0.bekannt && !$0.istAjs && bogen($0).revision == 0 } ?? false }
    private func waehle(_ freigabe: String) {
        aktiv = freigabe
        merkeSitzung()
        tanz = 0
        heat = 0
        startseite = unberuehrt
        feld = nil
        ganze = [:]
        punktfeld = nil
        striche = []
    }

    /// Ein Doppeltipp auf „Bestätigen“ darf nicht gleich den nächsten Tanz bestätigen.
    private func tippFrei() -> Bool {
        if u.jetzt - letzterTipp < doppeltippZeit { return false }
        letzterTipp = u.jetzt
        return true
    }

    func bestaetige() {
        guard let r = wertbareRunde, kannBestaetigen, tippFrei() else { return }
        if r.istAjs {
            let h = Regeln.heats(r, 0)[heat]
            let senden = gleichSenden
            blatt = nil
            aendere { _, x in
                x.fest = r.startnummern.enumerated().map { s, nr in h.contains(nr) || (s < x.fest.count && x.fest[s] != 0) ? 1 : 0 }
                feld = nil
            }
            if senden { sendeAb(bestaetigt: false) }
            return
        }
        let i = tanz, b = bogen(r)
        let st = Regeln.kreuzStand(r, b, i)
        let mehr = r.istKreuze ? Regeln.auffuellbar(r, b, i) : [] // auffüllen anbieten, bestätigt wird danach
        let vorschlag = mehr.isEmpty ? [] : [Satz("auffuellenText", .wort(mehr.map { "\($0)" }.joined(separator: ", ")))]
        let zurWertung = Rueckfrage.Knopf(Satz("zurWertung"), mehr.isEmpty ? .haupt : .normal)
        let fuelle: [Rueckfrage.Knopf] = mehr.isEmpty ? [] : [.init(Satz("auffuellen"), .haupt) { [weak self] in if self?.aktiv == r.freigabe { self?.aendere { x, y in Regeln.kreuzeAn(x, y, i, mehr) } } }]
        if r.istKreuze && r.kreuzzahlFest && !st.ok {
            u.frage(Rueckfrage(Satz("abweichungTitel"), [Regeln.kreuzsatz(st).bei(r.taenze[i]), Satz("kreuzzahlFest")] + vorschlag, [zurWertung] + fuelle))
            return
        }
        let zuPunkten = Regeln.punktmaengel(r, b).isEmpty // Wertung und Punkte widersprechen sich nicht
        let letzte = r.istPlaetze && Regeln.platzStand(r, b, i).letzte > 0 // WDSF 7.20: nachfragen
        if zuPunkten && !letzte && (r.istPlaetze || Regeln.kreuzStand(r, b, i).ok) { bestaetigeTanz(i); return }
        let zeilen = Regeln.abweichungen(r, b).filter { $0.tanz == nil || $0.tanz == r.taenze[i] } + vorschlag + [Satz("bestaetigenText")]
        let kreuzzahl = zuPunkten && !letzte
        u.frage(Rueckfrage(Satz(kreuzzahl ? "abweichungTitel" : "wertungPruefen"), (kreuzzahl ? [Satz("abweichungText")] : []) + zeilen, [
            .init(Satz("trotzdemBestaetigen"), .gefahr) { [weak self] in if self?.aktiv == r.freigabe { self?.bestaetigeTanz(i) } },
            zurWertung,
        ] + fuelle))
    }
    private func bestaetigeTanz(_ i: Int) {
        aendere { r, b in
            b.fest = r.taenze.enumerated().map { n, t in n == i ? (t.stand ?? 0 != 0 ? t.stand! : 1) : n < b.fest.count ? b.fest[n] : 0 }
            let offen = Regeln.offenerTanz(r, b, i)
            if offen >= 0 { tanz = offen }
            heat = 0
        }
    }
    var kannBestaetigen: Bool {
        guard let r = wertbareRunde else { return false }
        if r.istAjs { return Regeln.ajsOffen(r, bogen(r), Regeln.heats(r, 0)[heat]).isEmpty }
        return r.istPlaetze ? Regeln.platzStand(r, bogen(r), tanz).ok : true
    }
    /// AJS: Mit diesem Bestätigen geht die Wertung hinaus. AJS 24: Ein Gleichstand an der Grenze kommt vorher in der Übersicht.
    var gleichSenden: Bool {
        guard let r = wertbareRunde else { return false }
        return letzterHeat && !r.unterschrift && !geoeffnet && Regeln.ajsUnklar(r, bogen(r)).isEmpty
    }
    /// AJS: Danach ist kein Heat mehr offen.
    var letzterHeat: Bool {
        guard let r = wertbareRunde else { return false }
        return !Regeln.heats(r, 0).dropFirst(heat + 1).contains { Regeln.ajsHeatOffen(r, bogen(r), $0) }
    }

    // MARK: Training

    /// Eine Übung mittendrin beenden: zurück zur Übersicht der Übungen.
    func trainingBeenden() {
        if !training { return }
        u.frage(Rueckfrage(Satz("trainingBeenden"), [Satz("trainingBeendenText")], [
            .init(Satz("trainingBeenden"), .gefahr) { [weak self] in if let self, !self.zu { self.zu = true; self.u.zurStartseite(nil) } }, .init(Satz("weiterUeben"), .haupt),
        ]))
    }

    // MARK: Fehlendes Paar melden (WDSF 7.21)

    func paarFehlt() {
        guard let r = wertbareRunde, r.paarMelden else { return }
        let feld = Nummernfeld()
        u.frage(Rueckfrage(Satz("paarFehlt"), [Satz("paarFehltText")], [
            .init(Satz("paarMelden"), .haupt) { [weak self] in if let nr = feld.zahl { self?.meldePaar(r, nr) } },
            .init(Satz("abbrechen"), .normal),
        ], nummer: feld))
    }
    private func meldePaar(_ r: Runde, _ nr: Int) {
        guard let s = sitzung else { return }
        u.anfrage("POST", "runde/\(r.freigabe)/paar", ["startnummer": nr], s) { [weak self] a in
            guard let self, !self.zu else { return }
            self.netz(a)
            if self.sitzung != s { return }
            if a.status == 401 { self.sitzungVerloren(a); return }
            let antwort = a.status == 200 && wahr(a.json["gemeldet"]) ? Satz("paarGemeldet", nr) : a.status == 422 ? self.ablehnung(a) : Satz("paarNichtGemeldet", nr)
            self.u.frage(Rueckfrage(Satz("paarFehlt"), [antwort], [.init(Satz("zurWertung"), .haupt)]))
            self.zeige()
        }
    }

    // MARK: Übersicht, Unterschrift, Absenden

    func unterschreibe(_ neu: [[Int]]) { striche = neu; zeige() }
    var unterschriftFehlt: Bool { aktiveRunde?.unterschrift == true && !Regeln.unterschriftGueltig(striche) }
    var kannAbsenden: Bool { wertbareRunde.map { Regeln.allesBestaetigt($0, bogen($0)) && Regeln.ajsUnklar($0, bogen($0)).isEmpty } == true && !unterschriftFehlt }

    func frageAbsenden() {
        guard let r = wertbareRunde, kannAbsenden else { return }
        let b = bogen(r)
        let maengel = Regeln.maengel(r, b)
        if !maengel.isEmpty {
            u.frage(Rueckfrage(Satz("absendenTitel"), (r.istPlaetze ? [Satz("plaetzeUnvollstaendig")] : r.istKreuze ? [Satz("kreuzzahlFest")] : []) + maengel, [.init(Satz("zurWertung"), .haupt)]))
            return
        }
        // Abweichende Kreuzzahlen sind beim Bestätigen des Tanzes schon ausdrücklich bestätigt, ein Kreuz für ein ausgefallenes Paar nicht.
        let bestaetigt = !Regeln.abweichungen(r, b).isEmpty && Regeln.kreuzeOhnePaar(r, b).isEmpty
        if r.unterschrift { sendeAb(bestaetigt: bestaetigt); return } // die Unterschrift ist die Rückfrage
        u.frage(Rueckfrage(Satz("absendenTitel"), [Satz("absendenText")], [
            .init(Satz("absenden"), .haupt) { [weak self] in self?.sendeAb(bestaetigt: bestaetigt) },
            .init(Satz("abbrechen"), .normal),
        ]))
    }
    private func frageAbweichung(_ r: Runde, _ pruefen: Bool, _ liste: [Satz]) {
        let zeilen = liste + [Satz("absendenText")]
        u.frage(Rueckfrage(Satz(pruefen ? "wertungPruefen" : "abweichungTitel"), (pruefen ? [] : [Satz("abweichungText")]) + zeilen, [
            // „Zurück“ unten: Dort lag eben „Wertung absenden“, ein zweiter Tipp darf nicht senden.
            .init(Satz("trotzdem"), .gefahr) { [weak self] in if self?.aktiv == r.freigabe { self?.sendeAb(bestaetigt: true) } },
            .init(Satz("zurWertung"), .haupt),
        ]))
    }
    private func sendeAb(bestaetigt: Bool) {
        guard let r = wertbareRunde else { return }
        let b = bogen(r)
        if b.abgesendet || b.ausstehend { return }
        b.ausstehend = true
        b.bestaetigt = bestaetigt
        if r.unterschrift && !striche.isEmpty { b.unterschrift = striche }
        speichere(r, b)
        zeige()
        gleicheAb()
    }

    // MARK: Ende der Runde

    /// Die abgesendete Runde, wenn sie laut Turnierrechner fertig ist und hier nichts Ungesendetes liegt.
    private func fertigeRunde() -> Runde? {
        guard let g = gesendet, sitzung != nil, !haeltFest else { return nil }
        let diese = runden.filter { $0.turnierId == g.turnierId && $0.runde == g.runde && $0.fertig }
        return diese.first { $0.freigabe == g.freigabe } ?? diese.first
    }
    private func pruefeRueckkehr() {
        if zu { return }
        let war = rueckkehr
        if fertigeRunde() == nil { rueckkehr = nil }
        else if let r = rueckkehr { if u.jetzt >= r { kehreZurueck(); return } }
        else { rueckkehr = u.jetzt + rueckkehrZeit }
        if war != nil || rueckkehr != nil { zeige() }
    }
    /// Sekunden bis zur Rückkehr zur Startseite; nil = noch nicht fertig.
    var restBisRueckkehr: Int? { rueckkehr.map { aufgerundet($0 - u.jetzt) } }
    func kehreZurueck() {
        if fertigeRunde() == nil { return }
        verlasse()
    }
    /// Hier gibt es nichts (mehr) zu werten, und keine Rückkehr läuft von selbst: angemeldet, bevor eine Runde frei ist,
    /// oder noch einmal, nachdem alles abgesendet war. Dann steht der Weg zur Startseite gleich da und nicht nur unter „Aa“.
    var kannZurueck: Bool {
        guard kannAbmelden, !haeltFest, rueckkehr == nil, !hatNaechste else { return false }
        switch ansicht {
        case .warten, .geaendert: return true
        case .abgesendet: return gezeigteRunde?.fertig == true // bei absoluter Wertung kommt sonst noch ein Tanz
        default: return false
        }
    }
    func geheZurueck() { if kannZurueck { verlasse() } }
    private func verlasse() {
        gesendet = nil
        aktiv = nil
        abmelden()
    }
    /// Volle Sekunden, auf die Millisekunde genau gerechnet.
    private func aufgerundet(_ s: Double) -> Int { max(0, Int((s * 1000).rounded() + 999) / 1000) }

    // MARK: Prüfsummen

    func summe(_ r: Runde) -> Int? {
        Regeln.pruefsumme((r.istAjs ? wertbar.filter { $0.istAjs && $0.turnierId == r.turnierId && $0.runde == r.runde } : [r]).map { ($0, bogen($0)) })
    }
    private var summenort: String { "\(rechner)/\(wr?.id ?? 0)/summen/\(kennung)" }
    /// Vom Turnierrechner: Runden, die auf einem anderen Gerät abgegeben wurden (WDSF 7.23). Eigene Zahlen gehen vor.
    private var fremdeSummen: [Summe] = []
    var summen: [Summe] {
        if wr == nil { return [] }
        let e = eigeneSummen
        return e + fremdeSummen.filter { x in !e.contains { $0.turnierId == x.turnierId && $0.runde == x.runde } }
    }
    /// Bleiben bis zum Ende der Veranstaltung auf dem Gerät, zum Abgleich mit dem Ausdruck.
    private var eigeneSummen: [Summe] { wr == nil ? [] : liste(ablage.lies(summenort)?["summen"]).compactMap { karte($0) }.map { Summe($0) } }
    private func merkeSumme(_ r: Runde) {
        guard let neu = summe(r).map({ Summe(r, $0) }) else { return }
        var alle = eigeneSummen
        if alle.contains(neu) { return }
        if let i = alle.firstIndex(where: { $0.turnierId == r.turnierId && $0.runde == r.runde }) { alle[i] = neu } else { alle.append(neu) }
        schreib(summenort, ["summen": alle.map(\.alsJson)])
    }

    // MARK: Countdown der Musik (AJS)

    /// Der Turnierrechner schickt die Restzeit; das Gerät zählt selbst weiter, auch ohne Verbindung.
    private func merkeUhr(_ r: Runde) {
        guard let rest = r.uhrRest else { uhren[r.freigabe] = nil; return }
        let ende = u.jetzt + Double(rest) / 1000
        if let alt = uhren[r.freigabe], abs(alt - ende) <= 0.4 { return } // sonst springt die Anzeige
        uhren[r.freigabe] = ende
    }
    var uhr: Uhr? {
        guard let ende = aktiv.flatMap({ uhren[$0] }), ende - u.jetzt >= -20 else { return nil }
        return Uhr(sekunden: aufgerundet(ende - u.jetzt))
    }

    // MARK: Anzeige

    private var sprachlage: (fuer: String, vorgabe: String) {
        if let w = wr, Self.sprachen.contains(w.sprache) { return ("wr\(w.id):\(w.sprache)", w.sprache) }
        let vorgabe = Self.sprachen.contains(geraetesprache) ? geraetesprache : "de"
        return ("anmeldung:\(vorgabe)", vorgabe)
    }
    /// Sprache des Wertungsrichters; wer am Gerät umstellt, behält seine Wahl bis zur nächsten Anmeldung oder bis der Rechner eine andere schickt.
    var sprache: String {
        get { let l = sprachlage; return sprachwahl?.fuer == l.fuer ? sprachwahl!.sprache : l.vorgabe }
        set { sprachwahl = (sprachlage.fuer, newValue); merkeSitzung(); zeige() }
    }

    /// Rückt die Auswahl zurecht: bestätigte Tänze und Heats sind nicht mehr wählbar.
    private func ordne() {
        guard let r = wertbareRunde else { return }
        let b = bogen(r)
        if r.istAjs {
            if let x = blatt, x.freigabe != r.freigabe || !Regeln.heats(r, 0).indices.contains(x.heat) { blatt = nil }
            heat = blatt?.heat ?? max(0, Regeln.ajsHeat(r, b))
            let h = Regeln.heats(r, 0)[heat]
            let aus = r.taenze[0].ausgefallen
            if let f = feld, h.contains(f.nr), !aus.contains(f.nr), f.k < r.ajs?.spalten ?? 1 { return }
            feld = Regeln.ajsOffen(r, b, h).first ?? h.first { !aus.contains($0) }.map { AjsFeld(nr: $0) }
            return
        }
        tanz = min(max(0, tanz), r.taenze.count - 1)
        if Regeln.istFest(r, b, tanz) { let offen = Regeln.offenerTanz(r, b, tanz); if offen >= 0 { tanz = offen; heat = 0 } }
        heat = min(max(0, heat), Regeln.seiten(r, tanz) - 1)
    }

    /// Die Punkteingabe bleibt offen, bis „Weiter“ getippt ist; gewählt ist immer ein gültiges Feld.
    private func ordnePunkte() {
        guard ansicht == .punkte, let r = wertbareRunde else { return }
        punkteingabe = r.freigabe
        let aus = r.taenze[0].ausgefallen
        if let f = punktfeld, r.folge.contains(f.nr), !aus.contains(f.nr), f.gebiet < r.gebiete.count { return }
        punktfeld = Regeln.punkteOffen(r, bogen(r)).first ?? r.folge.first { !aus.contains($0) }.map { Punktfeld(nr: $0, gebiet: 0) }
    }

    /// Die gezeigte Runde: bei der Rückkehr die fertige, sonst die gewählte.
    var gezeigteRunde: Runde? { (rueckkehr != nil ? fertigeRunde() : nil) ?? aktiveRunde }

    var ansicht: Ansicht {
        if sitzung == nil { return verdraengt ? .verdraengt : meldetAn ? .verbindet : .anmeldung }
        if versionsfehler != nil { return .version }
        if auftrag == nil || holtStand { return .verbindet }
        guard let r = gezeigteRunde else { return .warten }
        if !r.passt { return .geaendert }
        if !r.bekannt { return .unbekannt }
        let b = bogen(r)
        if b.abgesendet || b.ausstehend { return .abgesendet }
        if Regeln.allesBestaetigt(r, b) && !geoeffnet { return .uebersicht }
        if startseite && !r.istAjs { return .start }
        // Formation: erst die Punkte je Wertungsgebiet, dann Kreuze oder Plätze.
        if !r.gebiete.isEmpty && !r.istAjs && (punkteingabe == r.freigabe || !Regeln.punkteOffen(r, b).isEmpty) { return .punkte }
        return r.istAjs ? .ajs : r.istPlaetze ? .plaetze : .kreuze
    }
    /// Überschrift, solange die Quittung fehlt.
    var wartetext: Satz { Satz(rechnerfehler ? "nichtGespeichert" : "ausstehend") }
    var kannAbmelden: Bool { sitzung != nil && !training }
    var versionstext: Satz? { versionsfehler.map { Satz($0) } }
    func hinweis(_ r: Runde) -> Satz? { hinweise[r.freigabe].map { Satz($0) } }

    /// Was über der Maske steht, weil es alle Eingaben betrifft.
    /// R2-WT-1: Die Maske ist eben gerückt; der Tipp, der schon unterwegs war, träfe das falsche Feld.
    var tippGesperrt: Bool { u.jetzt - verschobenUm < 0.35 }
    private var verschobenUm = -1_000_000.0
    private var gezeigtOhne = false
    private var warntOhne: Bool { warnung?.schluessel == "ohneVerbindung" }
    /// Wie digi.js (ohneKontakt): Ein einzelner Aussetzer beim Abfragen lässt die Maske in Ruhe.
    private var ohneKontakt: Bool {
        let seit = u.jetzt - kontakt
        return gescheitert ? seit >= 5 : kontakt > 0 && seit >= kontaktZeit
    }
    var warnung: Satz? {
        if speicherfehler { return Satz("speicherVoll") }
        if fremd { return Satz("fremd") }
        return ohneKontakt && [.start, .punkte, .kreuze, .plaetze, .ajs, .uebersicht, .verbindet].contains(ansicht) ? Satz("ohneVerbindung") : nil
    }
    var verbindung: Verbindungsstand {
        if online && u.jetzt - kontakt < kontaktZeit { return .an }
        return !online && !gescheitert ? .unklar : .aus // noch keine Antwort und kein Fehler
    }
    var verbindungstext: Satz {
        switch verbindung {
        case .unklar: return Satz("verbindet")
        case .aus: return wr != nil && ungesendet > 0 ? Satz("ungesendet", ungesendet) : Satz("getrennt")
        case .an:
            guard sitzung != nil, let b = wertbareRunde.map({ bogen($0) }), b.revision > 0, !b.abgesendet else { return Satz("verbunden") }
            return Satz(b.gesendet < b.revision ? "uebertragung" : "gesichert")
        }
    }

    private func zeige() {
        if zu { return }
        if sitzung == nil && !verdraengt && !meldetAn && !haeltFest {
            zu = true
            u.zurStartseite(meldung)
            return
        }
        ordne()
        ordnePunkte()
        if warntOhne != gezeigtOhne { gezeigtOhne = warntOhne; verschobenUm = u.jetzt }
        u.zeichne()
    }
}
