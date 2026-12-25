import Foundation

/// Bis Fassung 1 zeigte die App die Webseite des Turnierrechners; Wertungen lagen in deren Speicher.
/// Was dort noch nicht übertragen war, zieht beim ersten Öffnen desselben Rechners einmal um (Altspeicher.swift liest es aus).
/// Gegenstück: mobil/android/…/Altbestand.kt.
enum Altbestand {
    static func marke(_ rechner: String) -> String { "\(rechner)/altbestand" }

    /// Nur Ungesendetes; was die Dateiablage schon kennt, bleibt. Dazu die Sitzung, damit keine neue PIN nötig ist.
    @discardableResult
    static func uebernimm(_ alt: [String: String], _ ablage: Ablage, _ rechner: String) -> Int {
        func json(_ t: String?) -> Any? { t.flatMap { try? JSONSerialization.jsonObject(with: Data($0.utf8), options: .fragmentsAllowed) } }
        var n = 0
        for (k, text) in alt {
            let teile = k.components(separatedBy: ":")
            guard teile.count == 3, teile[0] == "tz-digi-bogen", let b = karte(json(text)), let zu = karte(b["runde"]),
                  let kennung = zu["veranstaltung"] as? String, // ohne Veranstaltung nicht zuzuordnen: Startnummern beginnen überall bei 1
                  let turnierId = zahl(zu["turnierId"]), let runde = zahl(zu["runde"]), let abdruck = abdruck(json(wort(zu["abdruck"]))) else { continue }
            let bogen = Bogen(b)
            guard bogen.offen else { continue }
            bogen.turnierId = turnierId
            bogen.runde = runde
            bogen.tanz = zahl(zu["tanz"])
            bogen.abdruck = abdruck
            let ort = "\(rechner)/\(teile[1])/bogen/\(kennung)/\(teile[2])"
            if ablage.lies(ort) == nil && ablage.schreib(ort, bogen.alsJson) { n += 1 }
        }
        if let wr = karte(json(alt["tz-digi-wr"])), let sitzung = json(alt["tz-digi-sitzung"]) as? String, ablage.lies("\(rechner)/sitzung") == nil {
            _ = ablage.schreib("\(rechner)/sitzung", ["sitzung": sitzung, "wr": wr, "aktiv": json(alt["tz-digi-aktiv"]) as? String ?? ""])
        }
        return n
    }
    /// Die Webseite beschrieb die Runde als JSON-Feld [art, startnummern, tänze].
    private static func abdruck(_ x: Any?) -> String? {
        let f = liste(x)
        guard f.count == 3 else { return nil }
        return "\(wort(f[0]))|\(zahlen(f[1]).map(String.init).joined(separator: ","))|\(liste(f[2]).map { wort($0) }.joined(separator: ","))"
    }
}
