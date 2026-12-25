import UIKit

/// Hält die App fest.
/// Vereinsgerät (betreut, Profil „autonomer Einzel-App-Modus“): Die App sperrt und löst selbst.
/// Sonst lehnt iOS ab, dann bleibt nur der Geführte Zugriff, den ein Mensch per Dreifachklick startet und beendet.
@MainActor
enum Sperre {
    static var aktiv: Bool { UIAccessibility.isGuidedAccessEnabled }

    static func setze(_ an: Bool, danach: @escaping @MainActor (Bool) -> Void) {
        if aktiv == an { danach(true); return }
        UIAccessibility.requestGuidedAccessSession(enabled: an) { gelungen in
            DispatchQueue.main.async { danach(gelungen) }
        }
    }
}
