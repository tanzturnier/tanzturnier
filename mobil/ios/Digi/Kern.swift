// Alles ohne UIKit: Adresse, Kennung, PIN, Geste. Gegenstück: mobil/android/…/Kern.kt, gleiche Regeln, gleiche Testfälle.
import CryptoKit
import Foundation

/// Ein gefundener Turnierrechner (docs/digitale-wertung.md, „Digi-App: Suche und Verbindung“).
/// `k` = SHA-256-Fingerabdruck seines Zertifikats, `p` = HTTPS-Port; die WebSocket-Verbindung liegt auf `p` + 1.
struct Rechner: Hashable {
    let k: String
    let p: Int
    let adresse: String

    private init(_ k: String, _ p: Int, _ adresse: String) { self.k = k; self.p = p; self.adresse = adresse }

    static func lies(_ k: String, _ p: Int, _ adresse: String) -> Rechner? {
        k.range(of: "^[0-9a-f]{64}$", options: .regularExpression) != nil && (1...65534).contains(p) && Adresse.istIPv4(adresse)
            ? Rechner(k, p, adresse) : nil
    }

    static func ausText(_ text: String?) -> Rechner? {
        let t = (text ?? "").components(separatedBy: " ")
        return t.count == 3 ? lies(t[0], Int(t[1]) ?? 0, t[2]) : nil
    }

    /// Eine Zeile für die Einstellungen.
    var alsText: String { "\(k) \(p) \(adresse)" }
    /// Derselbe Rechner unter mehreren Adressen (Kabel und WLAN) bleibt einer.
    var schluessel: String { "\(k):\(p)" }
    var ursprung: String { "https://\(adresse):\(p)" }
    /// `lauf` macht die Adresse einmalig: sonst wäre ein neuer Schein nur ein Sprung in der offenen Seite.
    func seite(_ lauf: Int64, _ schein: String?) -> String { "\(ursprung)/digi?app=\(lauf)" + (schein.map { "#s=\($0)" } ?? "") }
    func gehoertDazu(_ url: String) -> Bool { url == ursprung || url.hasPrefix(ursprung + "/") }
}

/// Notlösung im Menü der Turnierleitung, falls das Netz die Suche nicht durchlässt: nur IPv4-Adressen des Hallennetzes.
struct Adresse: Equatable {
    static let standardPort = 8190
    let host: String
    let port: Int

    static func lies(_ eingabe: String) -> Adresse? {
        let roh = eingabe.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !roh.isEmpty, let u = URLComponents(string: roh.contains("://") ? roh : "https://" + roh),
              u.scheme?.lowercased() == "https", u.user == nil, u.password == nil, let host = u.host, istIPv4(host),
              u.port.map({ (1...65534).contains($0) }) ?? true,
              ["", "/", "/digi", "/digi/"].contains(u.path) else { return nil }
        return Adresse(host: host, port: u.port ?? standardPort)
    }

    static func istIPv4(_ host: String) -> Bool {
        let teile = host.components(separatedBy: ".")
        return teile.count == 4 && teile.allSatisfy { (1...3).contains($0.count) && $0.allSatisfy(istZiffer) && Int($0)! <= 255 }
    }
}

private func istZiffer(_ z: Character) -> Bool { ("0"..."9").contains(z) && z.isASCII }

func sha256(_ daten: Data) -> String { SHA256.hash(data: daten).map { String(format: "%02x", $0) }.joined() }

/// Die geheime Gerätekennung für einen Rechner (`k`: Fingerabdruck seines Zertifikats). Jeder bekommt eine
/// andere: Was ein falscher Turnierrechner im Netz erfährt, gilt beim richtigen nicht.
func kennungFuer(_ geheimnis: String, _ k: String) -> String { sha256(Data("tzdigi-rechner|\(k)|\(geheimnis)".utf8)) }

private let zeichen = Array("ABCDEFGHJKLMNPQRTUVWXY346789") // ohne 0/O, 1/I, 2/Z, 5/S

/// Vier gut lesbare Zeichen aus der geheimen Gerätekennung, etwa „K7M4“.
func digiId(_ geheimnis: String) -> String {
    String(SHA256.hash(data: Data("tzdigi-kurz|\(geheimnis)".utf8)).prefix(4).map { zeichen[Int($0) % zeichen.count] })
}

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
