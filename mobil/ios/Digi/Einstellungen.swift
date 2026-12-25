import CommonCrypto
import Foundation

/// Dauerhafte Einstellungen. Wertungen liegen nicht hier, sondern wie im Browser im Speicher der Webseite.
/// Bewusst nicht im Schlüsselbund: Der überlebt das Löschen der App, eine vergessene PIN bliebe dann für immer.
struct Einstellungen {
    private let d = UserDefaults.standard

    var ursprung: String? {
        get { d.string(forKey: "ursprung") }
        nonmutating set { d.set(newValue, forKey: "ursprung") }
    }

    /// Einmal ausdrücklich „Ohne Sperre“ gewählt: nicht bei jeder Verbindung wieder fragen.
    var ohneSperre: Bool {
        get { d.bool(forKey: "ohneSperre") }
        nonmutating set { d.set(newValue, forKey: "ohneSperre") }
    }

    var hatPin: Bool { d.data(forKey: "pin") != nil }

    func setzePin(_ pin: String) {
        let salz = Data((0..<16).map { _ in UInt8.random(in: .min ... .max) })
        d.set(salz, forKey: "salz")
        d.set(Self.streuwert(pin, salz), forKey: "pin")
        ohneSperre = false
    }

    func loeschePin() {
        d.removeObject(forKey: "pin")
        d.removeObject(forKey: "salz")
        ohneSperre = true
    }

    func stimmtPin(_ pin: String) -> Bool {
        guard let salz = d.data(forKey: "salz"), let soll = d.data(forKey: "pin") else { return false }
        return Self.streuwert(pin, salz) == soll
    }

    private static func streuwert(_ pin: String, _ salz: Data) -> Data {
        var aus = [UInt8](repeating: 0, count: 32)
        let s = [UInt8](salz)
        let ergebnis = CCKeyDerivationPBKDF(CCPBKDFAlgorithm(kCCPBKDF2), pin, pin.utf8.count, s, s.count,
                                            CCPseudoRandomAlgorithm(kCCPRFHmacAlgSHA256), 60_000, &aus, aus.count)
        precondition(ergebnis == kCCSuccess)
        return Data(aus)
    }
}
