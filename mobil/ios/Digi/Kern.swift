// Alles ohne UIKit: Adresse, PIN, Geste. Gegenstück: mobil/android/…/Kern.kt, gleiche Regeln, gleiche Testfälle.
import Foundation

/// Turnierrechner im Hallennetz. `marke` ist das Einmal-Token der PIN-Karte und wird nie gespeichert.
struct Adresse: Equatable {
    let ursprung: String
    var marke: String?

    init(ursprung: String, marke: String? = nil) {
        self.ursprung = ursprung
        self.marke = marke
    }

    /// `lauf` macht die Adresse einmalig: sonst wäre ein neues #t=… nur ein Sprung in der offenen Seite.
    func seite(_ lauf: Int64) -> String { "\(ursprung)/digi?app=\(lauf)" + (marke.map { "#t=\($0)" } ?? "") }
    var anzeige: String { ursprung.components(separatedBy: "://").last ?? ursprung }
    func gehoertDazu(_ url: String) -> Bool { url == ursprung || url.hasPrefix(ursprung + "/") }

    /// QR-Inhalt oder von Hand getippt; nil, wenn es kein Turnierrechner sein kann.
    static func lies(_ eingabe: String) -> Adresse? {
        let roh = eingabe.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !roh.isEmpty, let u = URLComponents(string: roh.contains("://") ? roh : "http://" + roh),
              let schema = u.scheme?.lowercased(), schema == "http" || schema == "https",
              u.user == nil, u.password == nil, let host = u.host?.lowercased(),
              // Nur Hallennetz: IPv4-Adresse, einfacher Rechnername oder .local, keine Internetnamen.
              istIPv4(host) || istName(host),
              u.port.map({ (1...65535).contains($0) }) ?? true,
              ["", "/", "/digi", "/digi/"].contains(u.path) else { return nil }
        let marke = (u.fragment ?? "").components(separatedBy: "&").first { $0.hasPrefix("t=") }.map { String($0.dropFirst(2)) }
        let gueltig = marke.flatMap { m in !m.isEmpty && m.allSatisfy { $0.isASCII && ($0.isLetter || $0.isNumber) } ? m : nil }
        return Adresse(ursprung: "\(schema)://\(host)" + (u.port.map { ":\($0)" } ?? ""), marke: gueltig)
    }

    private static func istIPv4(_ host: String) -> Bool {
        let teile = host.components(separatedBy: ".")
        return teile.count == 4 && teile.allSatisfy { (1...3).contains($0.count) && $0.allSatisfy(istZiffer) && Int($0)! <= 255 }
    }

    private static func istName(_ host: String) -> Bool {
        host.range(of: "^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\\.local)?$", options: .regularExpression) != nil && host.contains { $0.isLetter }
    }
}

private func istZiffer(_ z: Character) -> Bool { ("0"..."9").contains(z) && z.isASCII }

/// Fest für alle Geräte (Entscheidung vom 2026-12-25). Ändern: hier und in Kern.kt, dann beide Apps neu verteilen.
let freigabePin = "123698"

/// Nach fünf falschen PINs 30 Sekunden Pause, danach bei jedem weiteren Fehler wieder. Zeiten in Sekunden.
struct Versuchsbremse {
    private var fehler = 0
    private var freiAb = 0.0
    func wartezeit(_ jetzt: Double) -> Int { jetzt >= freiAb ? 0 : Int((freiAb - jetzt).rounded(.up)) }
    mutating func falsch(_ jetzt: Double) {
        fehler += 1
        if fehler >= 5 { freiAb = jetzt + 30 }
    }
    mutating func richtig() { fehler = 0; freiAb = 0 }
}

/// Fünfmal kurz in die Ecke oben links, ein Tipp daneben fängt von vorn an.
struct Eckgeste {
    static let ecke = 88.0
    private var zaehler = 0
    private var erster = 0.0
    mutating func tipp(inEcke: Bool, _ jetzt: Double) -> Bool {
        if !inEcke { zaehler = 0; return false }
        if zaehler == 0 || jetzt - erster > 3 { zaehler = 0; erster = jetzt }
        zaehler += 1
        if zaehler < 5 { return false }
        zaehler = 0
        return true
    }
}
