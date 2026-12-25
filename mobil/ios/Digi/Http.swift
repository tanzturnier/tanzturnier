import Foundation

/// Anfrage und Antwort nach HTTP/1.1, so viel wie /api/digi/v1 braucht. Selbst geschrieben, weil URLSession bei selbst
/// ausgestellten Zertifikaten an IP-Adressen von App Transport Security abhängt; die Verbindung ist dieselbe wie beim WebSocket (Netz.swift).
enum Http {
    static func anfrage(_ methode: String, _ pfad: String, _ r: Rechner, _ koerper: Nachricht?, _ sitzung: String?) -> Data {
        let inhalt = methode == "GET" ? Data() : jsonDaten(koerper ?? [:]) ?? Data("{}".utf8)
        var kopf = "\(methode) /api/digi/v\(schnittstelle)/\(pfad) HTTP/1.1\r\nHost: \(r.adresse):\(r.p)\r\nAccept: application/json\r\n"
        if let sitzung { kopf += "Authorization: Bearer \(sitzung.filter { $0 > " " && $0 < "\u{7f}" })\r\n" }
        if methode != "GET" { kopf += "Content-Type: application/json\r\nContent-Length: \(inhalt.count)\r\n" }
        return Data((kopf + "\r\n").utf8) + inhalt
    }

    struct Ergebnis { let antwort: Antwort; let bleibtOffen: Bool }

    /// nil = noch nicht vollständig. `zuEnde`: Die Gegenseite hat geschlossen, mehr kommt nicht.
    static func lies(_ d: Data, zuEnde: Bool) -> Ergebnis? {
        guard let grenze = d.range(of: Data("\r\n\r\n".utf8)) else { return zuEnde || d.count > 65_536 ? kaputt : nil }
        let zeilen = String(decoding: d[..<grenze.lowerBound], as: UTF8.self).components(separatedBy: "\r\n")
        let erste = zeilen[0].components(separatedBy: " ")
        guard erste.count >= 2, erste[0].hasPrefix("HTTP/1."), let status = Int(erste[1]), (200...599).contains(status) else { return kaputt }
        var felder: [String: String] = [:]
        for z in zeilen.dropFirst() {
            guard let i = z.firstIndex(of: ":") else { continue }
            felder[z[..<i].lowercased()] = z[z.index(after: i)...].trimmingCharacters(in: .whitespaces).lowercased()
        }
        let da = d[grenze.upperBound...]
        let laenge = felder["content-length"].flatMap { Int($0) } ?? (status == 204 ? 0 : nil)
        if felder["transfer-encoding"] != nil || (laenge ?? 0) < 0 || max(da.count, laenge ?? 0) > 4 << 20 { return kaputt } // schickt der Turnierrechner nicht
        if let laenge { if da.count < laenge { return zuEnde ? kaputt : nil } } else if !zuEnde { return nil }
        let inhalt = (try? JSONSerialization.jsonObject(with: Data(da.prefix(laenge ?? da.count)))) as? Nachricht ?? [:]
        return Ergebnis(antwort: Antwort(status: status, json: inhalt), bleibtOffen: laenge == da.count && !zuEnde && felder["connection"] != "close")
    }
    private static let kaputt = Ergebnis(antwort: Antwort(status: 0), bleibtOffen: false)
}
