// QR-Film: Ungesendetes geht als Folge kleiner QR-Codes auf ein anderes Digi (docs/architektur/digi-kommunikation.md 6.6a).
// Nur Format und Sammler, ohne Oberfläche und Kamera. Öffnen kann ihn allein der Turnierrechner (src/server/digifilm.cpp).
// Gegenstück: mobil/android/…/Film.kt, gemeinsame Testfälle: tests/digi-film.json.
import CryptoKit
import Foundation

enum Film {
    private static let teil = 180 // Zeichen je Bild: dafür reicht QR-Version 10
    private static let fassung: UInt8 = 1

    private static func hash(_ x: Data) -> Data { Data(SHA256.hash(data: x)) }
    static func base64(_ x: Data) -> String {
        x.base64EncodedString().replacingOccurrences(of: "+", with: "-").replacingOccurrences(of: "/", with: "_").replacingOccurrences(of: "=", with: "")
    }
    /// nil = kein Base64url.
    static func ausBase64(_ x: String) -> Data? {
        let t = x.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
        return Data(base64Encoded: t + String(repeating: "=", count: (4 - t.count % 4) % 4))
    }

    /// Merkpunkte bleiben auf dem Gerät.
    static func inhalt(_ veranstaltung: String, _ wr: Int, _ boegen: [(String, Bogen)]) -> Nachricht {
        ["v": veranstaltung, "wr": wr, "boegen": boegen.map { freigabe, b -> Nachricht in
            var n: Nachricht = [
                "freigabe": freigabe, "werte": b.werte, "werte2": b.werte2, "revision": b.revision, "gesendet": b.gesendet, "ausstehend": b.ausstehend,
                "bestaetigt": b.bestaetigt, "verworfen": b.verworfen, "fest": b.fest, "striche": b.unterschrift.map(differenzen),
            ]
            if !b.gebiete.isEmpty { n["gebiete"] = b.gebiete; n["punkte"] = b.punkte }
            if !b.lifts.isEmpty { n["lifts"] = b.lifts }
            return n
        }]
    }
    /// Ein Bogen aus dem Inhalt, wie ihn der Turnierrechner zurückgibt.
    static func bogen(_ n: Nachricht) -> Bogen {
        var x = n
        x["unterschrift"] = tafel(n["striche"]).map(punkte)
        return Bogen(x)
    }

    /// Ein Strich als erster Punkt und danach die Schritte von Punkt zu Punkt: packt sich viel kleiner.
    static func differenzen(_ strich: [Int]) -> [Int] { strich.enumerated().map { i, x in i < 2 ? x : x - strich[i - 2] } }
    static func punkte(_ differenzen: [Int]) -> [Int] {
        var p = differenzen
        for i in p.indices.dropFirst(2) { p[i] = p[i] &+ p[i - 2] }
        return p
    }

    /// zlib mit Kopf und Adler32; iOS liefert nur den nackten Strom dazwischen.
    static func packe(_ daten: Data) -> Data? {
        guard let strom = try? (daten as NSData).compressed(using: .zlib) as Data else { return nil }
        var a: UInt32 = 1, b: UInt32 = 0
        for x in daten { a = (a + UInt32(x)) % 65521; b = (b + a) % 65521 }
        return Data([0x78, 0x9c]) + strom + withUnsafeBytes(of: (b << 16 | a).bigEndian) { Data($0) }
    }

    static func nonce() -> Data { Data(AES.GCM.Nonce()) }
    static func verschluessle(_ gepackt: Data, _ sitzung: String, _ nonce: Data) -> Data? {
        let kopf = Data([fassung]) + hash(Data("tz-film-kennung|\(sitzung)".utf8)).prefix(8)
        let schluessel = SymmetricKey(data: hash(Data("tz-film-schluessel|\(sitzung)".utf8)))
        guard let n = try? AES.GCM.Nonce(data: nonce), let zu = try? AES.GCM.seal(gepackt, using: schluessel, nonce: n, authenticating: kopf) else { return nil }
        return kopf + nonce + zu.ciphertext + zu.tag
    }

    static func kennung(_ film: Data) -> String { base64(hash(film).prefix(3)) }
    static func bilder(_ film: Data) -> [String] {
        let t = Array(base64(film)), k = kennung(film), anfaenge = Array(stride(from: 0, to: t.count, by: teil))
        return anfaenge.enumerated().map { i, ab in "TZF1:\(k):\(i + 1):\(anfaenge.count):\(String(t[ab..<min(t.count, ab + teil)]))" }
    }
}

/// Setzt den Film aus den gelesenen Bildern zusammen, in jeder Reihenfolge.
final class Filmsammler {
    private var kennung = ""
    private var teile: [Int: String] = [:]
    private(set) var gesamt = 0
    var gelesen: Int { teile.count }

    /// Der fertige Film als Base64url, sobald das letzte Bild da ist. Fremde Texte zählen nicht, ein anderer Film beginnt von vorn.
    func nimm(_ text: String) -> String? {
        guard text.range(of: #"\ATZF1:[A-Za-z0-9_-]{4}:[0-9]{1,3}:[0-9]{1,3}:[A-Za-z0-9_-]{1,180}\z"#, options: .regularExpression) != nil else { return nil }
        let x = text.components(separatedBy: ":")
        guard let nr = Int(x[2]), let zahl = Int(x[3]), nr >= 1, nr <= zahl else { return nil }
        if x[1] != kennung || zahl != gesamt { teile = [:]; kennung = x[1]; gesamt = zahl }
        teile[nr] = x[4]
        if teile.count < gesamt { return nil }
        let film = (1...gesamt).compactMap { teile[$0] }.joined()
        if Film.ausBase64(film).map(Film.kennung) == kennung { return film }
        teile = [:] // verlesen: noch einmal von vorn
        return nil
    }
}
