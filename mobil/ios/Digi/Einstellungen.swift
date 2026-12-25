import Foundation

/// Dauerhafte Einstellungen. Wertungen liegen nicht hier, sondern wie im Browser im Speicher der Webseite.
struct Einstellungen {
    private let d = UserDefaults.standard

    var ursprung: String? {
        get { d.string(forKey: "ursprung") }
        nonmutating set { d.set(newValue, forKey: "ursprung") }
    }

    /// Vorgabe an; die Turnierleitung schaltet sie im Menü für dieses Gerät ab.
    var sperren: Bool {
        get { d.object(forKey: "sperren") as? Bool ?? true }
        nonmutating set { d.set(newValue, forKey: "sperren") }
    }
}
