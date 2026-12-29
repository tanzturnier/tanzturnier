// macOS: ein Menüpunkt, der auch bei offenem Dialog geht. Qt sperrt dann die ganze Menüleiste:
// Es prüft jeden Eintrag über die eigene Ansicht. Mit eigenem Ziel fragt AppKit stattdessen hier.
// Aufruf aus diagnoseanbindung.cpp.
import AppKit

public typealias Menueruf = @convention(c) () -> Void

private final class Menueziel: NSObject {
    var ruf: Menueruf?

    @objc func ausgeloest(_ sender: Any?) { ruf?() }

    @objc(validateMenuItem:) func pruefe(_ eintrag: NSMenuItem) -> Bool {
        // Über einer Meldung oder Dateiauswahl des Systems ließe sich ein Qt-Dialog nicht bedienen.
        if let w = NSApp.modalWindow, !vonQt(w) { return false }
        return !NSApp.windows.contains { $0.isVisible && $0.isSheet && !vonQt($0) }
    }

    @objc func worksWhenModal() -> Bool { true }

    private func vonQt(_ w: NSWindow) -> Bool { NSStringFromClass(type(of: w)).contains("QNS") }
}

private let ziel = Menueziel()

/// Vor jedem Öffnen des Menüs aufrufen: Qt setzt das Ziel beim Abgleichen zurück.
@_cdecl("tz_menue_immer_frei")
public func tzMenueImmerFrei(_ menue: UnsafeMutableRawPointer, _ titel: UnsafePointer<CChar>, _ ruf: @escaping Menueruf) {
    let m = Unmanaged<NSMenu>.fromOpaque(menue).takeUnretainedValue()
    guard let eintrag = m.item(withTitle: String(cString: titel)) else {
        NSLog("Menüpunkt nicht gefunden: \(String(cString: titel))")
        return
    }
    ziel.ruf = ruf
    eintrag.target = ziel
    eintrag.action = #selector(Menueziel.ausgeloest(_:))
    m.update()
}
