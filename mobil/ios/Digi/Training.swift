// Trainingsmodus: Übungsrunden aus mobil/gemeinsam/training.json und ein nachgestellter Turnierrechner dafür. Gewertet wird
// mit der echten Wertung und Maske, nichts geht ins Netz oder in den Speicher. Gegenstück: mobil/android/…/Training.kt.
import Foundation

/// Eine Übung je Wertungsmodus.
struct Uebung {
    let name: String
    let nameEn: String
    let hinweis: String
    let hinweisEn: String
    /// Wie im Auftrag des Turnierrechners; was immer gleich ist, kommt hier dazu. Absolute Wertung: ein Eintrag je Tanz.
    let runden: [Nachricht]

    init(_ n: Nachricht) {
        let titel = wort(n["name"]), titelEn = wort(n["nameEn"])
        name = titel; nameEn = titelEn; hinweis = wort(n["hinweis"]); hinweisEn = wort(n["hinweisEn"])
        let alle = liste(n["runden"]).compactMap { karte($0) }
        runden = alle.enumerated().map { i, r in
            var r = r
            r["freigabe"] = "t\(i)"
            r["turnierId"] = 1
            r["runde"] = 0
            r["passt"] = true
            r["turnier"] = "Training: \(titel)"
            r["turnierEn"] = "Training: \(titelEn)"
            r["unterschrift"] = i == alle.count - 1
            if wort(r["art"]) == "ajs" { r["tanz"] = i; r["taenzeGesamt"] = alle.count }
            return r
        }
    }

    static func lies(_ daten: Data) -> [Uebung] {
        liste(((try? JSONSerialization.jsonObject(with: daten)) as? Nachricht)?["uebungen"]).compactMap { karte($0) }.map { Uebung($0) }
    }
}

/// Beantwortet die Anfragen der Wertung wie ein Turnierrechner, der alles annimmt.
final class Uebungsrechner {
    private let uebung: Uebung
    private var boegen: [String: Nachricht] = [:]
    private var beginn: [String: Double] = [:]   // Countdown der Musik, ab dem ersten Zeigen des Tanzes
    init(_ uebung: Uebung) { self.uebung = uebung }

    func antworte(_ pfad: String, _ koerper: Nachricht?, _ jetzt: Double) -> Antwort {
        let teile = pfad.components(separatedBy: "?")[0].components(separatedBy: "/")
        let was = teile.last ?? ""
        switch was {
        case "anmelden":
            return Antwort(status: 200, json: ["sitzung": "training", "wertungsrichter": ["id": 1, "kennung": "A", "name": "Erika Muster"] as Nachricht])
        case "auftrag": return Antwort(status: 200, json: auftrag(jetzt))
        case "entwurf", "absenden":
            guard teile.count > 1 else { return Antwort(status: 404) }
            var bogen = koerper ?? [:]
            bogen["abgesendet"] = was == "absenden"
            boegen[teile[1]] = bogen
            return Antwort(status: 200, json: ["revision": zahl(bogen["revision"]) ?? 0])
        case "paar": return Antwort(status: 422, json: ["fehler": "training_paar"])
        default: return Antwort(status: 200)
        }
    }

    private func auftrag(_ jetzt: Double) -> Nachricht {
        let offen = uebung.runden.first { !wahr(boegen[wort($0["freigabe"])]?["abgesendet"]) }
        let vorgabe = wort((offen ?? uebung.runden.last)?["freigabe"])
        let runden = uebung.runden.map { r -> Nachricht in
            var r = r
            let f = wort(r["freigabe"])
            r["rundeFertig"] = offen == nil
            r["bogen"] = boegen[f]
            if let dauer = zahl(r["countdown"]), f == vorgabe, offen != nil {
                let ab = beginn[f] ?? jetzt
                beginn[f] = ab
                r["uhr"] = ["restMs": dauer * 1000 - Int((jetzt - ab) * 1000)] as Nachricht
            }
            return r
        }
        return ["version": schnittstelle, "veranstaltung": "Training", "veranstaltungskennung": "training", "vorgabe": vorgabe, "runden": runden]
    }
}

/// Speicher einer Übung: endet mit ihr.
final class Uebungsablage: Ablage {
    private var alle: [String: Nachricht] = [:]
    func lies(_ name: String) -> Nachricht? { alle[name] }
    func schreib(_ name: String, _ n: Nachricht) -> Bool { alle[name] = n; return true }
    func weg(_ name: String) { alle[name] = nil }
    func namen(_ praefix: String) -> [String] { alle.keys.filter { $0.hasPrefix(praefix) }.sorted() }
}
