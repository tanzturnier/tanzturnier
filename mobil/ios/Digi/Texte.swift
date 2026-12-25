import Foundation

/// Texte der Wertungsmaske aus mobil/gemeinsam/wertung.json: Sprache je Wertungsrichter, unabhängig vom Gerät.
struct Texte {
    private let alle: [String: [String: String]]
    init(_ daten: Data) { alle = (try? JSONSerialization.jsonObject(with: daten)) as? [String: [String: String]] ?? [:] }

    func text(_ sprache: String, _ s: Satz) -> String {
        // Meldungen, die die App nicht kennt, kommen fertig vom Turnierrechner.
        var t = alle[sprache]?[s.schluessel] ?? (s.schluessel == "roh" || s.schluessel.hasPrefix("f_") ? "{0}" : alle["de"]?[s.schluessel] ?? s.schluessel)
        var fertig = ""
        while let auf = t.range(of: #"\{\d\}"#, options: .regularExpression) { // von links, damit Eingesetztes unberührt bleibt
            let i = Int(t[auf].dropFirst().dropLast()) ?? 0
            fertig += t[..<auf.lowerBound]
            if i < s.werte.count {
                switch s.werte[i] {
                case .zahl(let z): fertig += "\(z)"
                case .wort(let w): fertig += w
                case .satz(let x): fertig += text(sprache, x)
                }
            }
            t = String(t[auf.upperBound...])
        }
        fertig += t
        return s.tanz.map { "\(name(sprache, $0.name, $0.nameEn)): \(fertig)" } ?? fertig
    }
    /// Namen vom Turnierrechner gibt es deutsch und englisch.
    func name(_ sprache: String, _ de: String, _ en: String) -> String { sprache == "de" || en.isEmpty ? de : en }
}
