// macOS: Seitenleiste in SwiftUI, Werkzeugleiste als NSToolbar.
// Schnittstelle zu C++ nur über die @_cdecl-Funktionen unten (rahmen_mac.cpp).
import AppKit
import SwiftUI

public typealias Rueckruf = @convention(c) (UnsafeMutableRawPointer?, UnsafePointer<CChar>, UnsafePointer<CChar>) -> Void

struct Eintrag: Decodable, Identifiable, Hashable {
    let id: String
    let titel: String
    let symbol: String
    let zusatz: String
    let zustand: String
}

struct Abschnitt: Decodable, Identifiable {
    let id: String
    let titel: String
    let eintraege: [Eintrag]
}

struct Stand: Decodable {
    let titel: String
    let auswahl: String
    let abschnitte: [Abschnitt]
}

final class Rahmen: NSObject, ObservableObject, NSToolbarDelegate, NSSearchFieldDelegate {
    @Published var stand = Stand(titel: "", auswahl: "", abschnitte: [])
    let rueckruf: Rueckruf
    let kontext: UnsafeMutableRawPointer?
    var ansicht: NSView!

    init(rueckruf: @escaping Rueckruf, kontext: UnsafeMutableRawPointer?) {
        self.rueckruf = rueckruf
        self.kontext = kontext
    }

    func melde(_ art: String, _ wert: String) {
        // Erst nach dem laufenden SwiftUI-Durchgang: Qt baut die Navigation sofort neu.
        DispatchQueue.main.async { [self] in
            art.withCString { a in wert.withCString { w in rueckruf(kontext, a, w) } }
        }
    }

    // MARK: Werkzeugleiste

    static let neu = NSToolbarItem.Identifier("neu")
    static let checkin = NSToolbarItem.Identifier("checkin")
    static let drucken = NSToolbarItem.Identifier("drucken")
    static let suche = NSToolbarItem.Identifier("suche")

    func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.flexibleSpace, Self.neu, Self.checkin, Self.drucken, Self.suche]
    }

    func toolbarAllowedItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        toolbarDefaultItemIdentifiers(toolbar) + [.space]
    }

    func toolbar(_ toolbar: NSToolbar, itemForItemIdentifier id: NSToolbarItem.Identifier,
                 willBeInsertedIntoToolbar flag: Bool) -> NSToolbarItem? {
        if id == Self.suche {
            let s = NSSearchToolbarItem(itemIdentifier: id)
            s.searchField.placeholderString = "Turniere suchen"
            s.searchField.delegate = self
            return s
        }
        let teile: (String, String)
        switch id {
        case Self.neu: teile = ("Neues Turnier", "plus")
        case Self.checkin: teile = ("Check-in", "person.badge.clock")
        case Self.drucken: teile = ("Drucken", "printer")
        default: return nil
        }
        let i = NSToolbarItem(itemIdentifier: id)
        i.label = teile.0
        i.toolTip = teile.0
        i.image = NSImage(systemSymbolName: teile.1, accessibilityDescription: teile.0)
        i.isBordered = true
        i.target = self
        i.action = #selector(gedrueckt(_:))
        return i
    }

    @objc func gedrueckt(_ s: NSToolbarItem) { melde("aktion", s.itemIdentifier.rawValue) }

    func controlTextDidChange(_ n: Notification) {
        if let f = n.object as? NSSearchField { melde("suche", f.stringValue) }
    }
}

struct Seitenleiste: View {
    @ObservedObject var rahmen: Rahmen

    private func farbe(_ zustand: String) -> Color {
        switch zustand {
        case "laeuft": return .accentColor
        case "erledigt": return .green
        case "ausgefallen": return .orange
        default: return .secondary
        }
    }

    var body: some View {
        let auswahl = Binding<String?>(
            get: { rahmen.stand.auswahl.isEmpty ? nil : rahmen.stand.auswahl },
            set: { if let id = $0, id != rahmen.stand.auswahl { rahmen.melde("gewaehlt", id) } })
        List(selection: auswahl) {
            if !rahmen.stand.titel.isEmpty {
                Text(rahmen.stand.titel).font(.headline).lineLimit(2).selectionDisabled()
            }
            ForEach(rahmen.stand.abschnitte) { a in
                Section(a.titel) {
                    ForEach(a.eintraege) { e in
                        Label {
                            Text(e.titel).lineLimit(1).truncationMode(.tail)
                        } icon: {
                            if e.zustand.isEmpty {
                                Image(systemName: e.symbol)
                            } else {
                                Image(systemName: e.symbol).foregroundStyle(farbe(e.zustand))
                            }
                        }
                        .badge(e.zusatz.isEmpty ? nil : Text(e.zusatz))
                        .help(e.titel)
                        .tag(e.id)
                        .simultaneousGesture(TapGesture(count: 2).onEnded { rahmen.melde("geoeffnet", e.id) })
                    }
                }
            }
        }
        .listStyle(.sidebar)
        .scrollContentBackground(.hidden)
    }
}

/// Material der Seitenleiste; reicht bis unter die Titelleiste.
final class Leistenansicht: NSVisualEffectView {
    override var mouseDownCanMoveWindow: Bool { false }
}

@_cdecl("tz_rahmen_erzeuge")
public func tzRahmenErzeuge(_ rueckruf: @escaping Rueckruf, _ kontext: UnsafeMutableRawPointer?) -> UnsafeMutableRawPointer {
    let r = Rahmen(rueckruf: rueckruf, kontext: kontext)
    let hintergrund = Leistenansicht(frame: NSRect(x: 0, y: 0, width: 250, height: 600))
    hintergrund.material = .sidebar
    hintergrund.blendingMode = .behindWindow
    hintergrund.state = .followsWindowActiveState
    let liste = NSHostingView(rootView: Seitenleiste(rahmen: r))
    liste.frame = hintergrund.bounds
    liste.autoresizingMask = [.width, .height]
    hintergrund.addSubview(liste)
    r.ansicht = hintergrund
    return Unmanaged.passRetained(r).toOpaque()
}

@_cdecl("tz_rahmen_ansicht")
public func tzRahmenAnsicht(_ p: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer {
    Unmanaged.passUnretained(Unmanaged<Rahmen>.fromOpaque(p).takeUnretainedValue().ansicht).toOpaque()
}

@_cdecl("tz_rahmen_stand")
public func tzRahmenStand(_ p: UnsafeMutableRawPointer, _ json: UnsafePointer<CChar>) {
    let r = Unmanaged<Rahmen>.fromOpaque(p).takeUnretainedValue()
    do {
        r.stand = try JSONDecoder().decode(Stand.self, from: Data(String(cString: json).utf8))
    } catch {
        NSLog("Seitenleiste: Stand nicht lesbar: \(error)")
    }
}

@_cdecl("tz_rahmen_fenster")
public func tzRahmenFenster(_ p: UnsafeMutableRawPointer, _ qtAnsicht: UnsafeMutableRawPointer) {
    let r = Unmanaged<Rahmen>.fromOpaque(p).takeUnretainedValue()
    guard let w = Unmanaged<NSView>.fromOpaque(qtAnsicht).takeUnretainedValue().window else { return }
    let t = NSToolbar(identifier: "hauptfenster")
    t.delegate = r
    t.displayMode = .iconOnly
    w.toolbar = t
    w.toolbarStyle = .unified
    // Der Titel stünde sonst über der Seitenleiste; der Name steht dort oben,
    // die Seite trägt ihre eigene Überschrift. Im Menü „Fenster“ bleibt er.
    w.titleVisibility = .hidden
}

/// Höhe von Titel- und Werkzeugleiste über dem Inhalt.
@_cdecl("tz_rahmen_rand")
public func tzRahmenRand(_ qtAnsicht: UnsafeMutableRawPointer) -> Double {
    guard let w = Unmanaged<NSView>.fromOpaque(qtAnsicht).takeUnretainedValue().window,
          let inhalt = w.contentView else { return 0 }
    return max(0, inhalt.frame.height - w.contentLayoutRect.maxY)
}

@_cdecl("tz_rahmen_frei")
public func tzRahmenFrei(_ p: UnsafeMutableRawPointer) {
    Unmanaged<Rahmen>.fromOpaque(p).release()
}
