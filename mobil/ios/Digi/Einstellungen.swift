import Foundation
import Security

/// Dauerhafte Einstellungen. Wertungen liegen nicht hier, sondern wie im Browser im Speicher der Webseite.
struct Einstellungen {
    private let d = UserDefaults.standard

    /// Vorgabe an; die Turnierleitung schaltet sie im Menü für dieses Gerät ab.
    var sperren: Bool {
        get { d.object(forKey: "sperren") as? Bool ?? true }
        nonmutating set { d.set(newValue, forKey: "sperren") }
    }

    /// Hatte schon einmal Verbindung; vorher sperrt sich kein Gerät. „ursprung“ stammt aus Fassungen mit QR-Code.
    var eingerichtet: Bool {
        get { d.bool(forKey: "eingerichtet") || d.object(forKey: "ursprung") != nil }
        nonmutating set { d.set(newValue, forKey: "eingerichtet") }
    }

    var name: String {
        get { d.string(forKey: "name") ?? "" }
        nonmutating set { d.set(newValue, forKey: "name") }
    }

    /// Notlösung: von Hand eingetragener Rechner samt Fingerabdruck.
    var vonHand: Rechner? {
        get { Rechner.ausText(d.string(forKey: "vonHand")) }
        nonmutating set { d.set(newValue?.alsText, forKey: "vonHand") }
    }

    /// Laufende Wertung: Nach einem Absturz geht es auf derselben Seite weiter.
    var wertung: Rechner? {
        get { Rechner.ausText(d.string(forKey: "wertung")) }
        nonmutating set { d.set(newValue?.alsText, forKey: "wertung") }
    }

    var besitzer: Besitzer? {
        get { Rechner.ausText(d.string(forKey: "besitzer")).map { Besitzer(rechner: $0, name: d.string(forKey: "besitzerName") ?? "") } }
        nonmutating set { d.set(newValue?.rechner.alsText, forKey: "besitzer"); d.set(newValue?.name, forKey: "besitzerName") }
    }

    var geloest: Set<String> {
        get { Set(d.stringArray(forKey: "geloest") ?? []) }
        nonmutating set { d.set(Array(newValue), forKey: "geloest") }
    }

    /// Geheime Gerätekennung. Der Schlüsselbund übersteht das Löschen der App.
    static func geheimnis() -> String {
        let suche: [CFString: Any] = [kSecClass: kSecClassGenericPassword, kSecAttrService: "de.tanzturnier.digi", kSecAttrAccount: "geraet"]
        var fund: CFTypeRef?
        let lesen = suche.merging([kSecReturnData: true]) { a, _ in a } as CFDictionary
        if SecItemCopyMatching(lesen, &fund) == errSecSuccess, let t = (fund as? Data).flatMap({ String(data: $0, encoding: .utf8) }), t.count >= 16 { return t }
        let neu = UserDefaults.standard.string(forKey: "geheimnis") ?? UUID().uuidString.lowercased()
        let anlegen = suche.merging([kSecValueData: Data(neu.utf8), kSecAttrAccessible: kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly]) { a, _ in a }
        if SecItemAdd(anlegen as CFDictionary, nil) != errSecSuccess { UserDefaults.standard.set(neu, forKey: "geheimnis") } // etwa ohne Signatur
        return neu
    }
}
