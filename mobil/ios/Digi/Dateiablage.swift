import Foundation

/// Eine Datei je Eintrag, atomar geschrieben und auf den Speicher gezwungen: Absturz oder leerer Akku kosten höchstens den letzten Tipp.
final class Dateiablage: Ablage {
    private static let ende = ".json"
    private static let monat = 30 * 86_400.0
    private static let erlaubt = CharacterSet(charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")
    private let wurzel: URL
    private let f = FileManager.default

    init(_ wurzel: URL) { self.wurzel = wurzel }

    // „_“ davor: Leere Namen und „..“ bleiben so gewöhnliche Dateinamen.
    private func pfad(_ name: String) -> URL {
        name.components(separatedBy: "/").reduce(wurzel) { $0.appendingPathComponent("_" + ($1.addingPercentEncoding(withAllowedCharacters: Self.erlaubt) ?? "")) }
    }
    private func datei(_ name: String) -> URL { let p = pfad(name); return p.deletingLastPathComponent().appendingPathComponent(p.lastPathComponent + Self.ende) }
    private func inhalt(_ u: URL) -> Nachricht? { (try? Data(contentsOf: u)).flatMap { try? JSONSerialization.jsonObject(with: $0) } as? Nachricht }

    func lies(_ name: String) -> Nachricht? { inhalt(datei(name)) }

    func schreib(_ name: String, _ n: Nachricht) -> Bool {
        let ziel = datei(name), neu = ziel.appendingPathExtension("neu")
        guard let daten = jsonDaten(n) else { return false }
        do {
            try f.createDirectory(at: ziel.deletingLastPathComponent(), withIntermediateDirectories: true)
            // Schreiben, auf die Platte zwingen, dann umbenennen: Es gibt immer eine vollständige Fassung. Nach dem ersten
            // Entsperren lesbar, sonst ginge die Wertung bei gesperrtem Bildschirm verloren.
            #if os(iOS)
            try daten.write(to: neu, options: .completeFileProtectionUntilFirstUserAuthentication)
            #else
            try daten.write(to: neu)
            #endif
            let h = try FileHandle(forUpdating: neu)
            try h.synchronize()
            try h.close()
            return rename(neu.path, ziel.path) == 0
        } catch { return false }
    }

    func weg(_ name: String) { try? f.removeItem(at: datei(name)) }

    func namen(_ praefix: String) -> [String] {
        let ordner = pfad(praefix.hasSuffix("/") ? String(praefix.dropLast()) : praefix)
        return ((try? f.contentsOfDirectory(atPath: ordner.path)) ?? []).filter { $0.hasSuffix(Self.ende) }.sorted()
            .map { praefix + (String($0.dropLast(Self.ende.count).dropFirst()).removingPercentEncoding ?? "") }
    }

    /// Bögen, die der Turnierrechner längst hat, verschwinden nach einem Monat. Ungesendetes bleibt.
    func raeumeAuf(_ jetzt: Date) {
        guard let alle = f.enumerator(at: wurzel, includingPropertiesForKeys: [.contentModificationDateKey]) else { return }
        for case let u as URL in alle where u.lastPathComponent.hasSuffix(Self.ende) && u.deletingLastPathComponent().deletingLastPathComponent().lastPathComponent == "_bogen" {
            guard let am = try? u.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate, jetzt.timeIntervalSince(am) > Self.monat,
                  let n = inhalt(u), !Bogen(n).offen else { continue }
            try? f.removeItem(at: u)
        }
    }
}
