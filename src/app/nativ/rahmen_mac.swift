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
    let hinweis: String
    let zustand: String
}

struct Abschnitt: Decodable, Identifiable {
    let id: String
    let titel: String
    let symbol: String
    let klappbar: Bool
    let offen: Bool
    let fuss: Bool
    let eintraege: [Eintrag]
}

struct Filter: Decodable, Identifiable {
    let id: String
    let titel: String
    let wahl: Int
    let optionen: [String]
}

struct Stand: Decodable {
    let titel: String
    let auswahl: String
    let filter: [Filter]
    let abschnitte: [Abschnitt]
}

final class Rahmen: NSObject, ObservableObject, NSToolbarDelegate, NSSearchFieldDelegate {
    @Published var stand = Stand(titel: "", auswahl: "", filter: [], abschnitte: [])
    let rueckruf: Rueckruf
    let kontext: UnsafeMutableRawPointer?
    var ansicht: NSView!
    weak var leiste: NSToolbar?
    var aktionen: [NSToolbarItem.Identifier] = [] // sichtbar, in dieser Reihenfolge

    init(rueckruf: @escaping Rueckruf, kontext: UnsafeMutableRawPointer?) {
        self.rueckruf = rueckruf
        self.kontext = kontext
    }

    func melde(_ art: String, _ wert: String) {
        art.withCString { a in wert.withCString { w in rueckruf(kontext, a, w) } } // Qt reiht nur ein
    }

    // MARK: Werkzeugleiste

    static let neu = NSToolbarItem.Identifier("neu")
    static let checkin = NSToolbarItem.Identifier("checkin")
    static let drucken = NSToolbarItem.Identifier("drucken")
    static let suche = NSToolbarItem.Identifier("suche")

    func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.flexibleSpace] + aktionen
    }

    func toolbarAllowedItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.flexibleSpace, .space, Self.neu, Self.checkin, Self.drucken, Self.suche]
    }

    // Die Leiste selbst bleibt immer stehen, damit sich die Höhe der Titelleiste nicht ändert.
    func zeige(_ neu: [NSToolbarItem.Identifier]) {
        guard neu != aktionen else { return }
        aktionen = neu
        guard let leiste else { return }
        for i in leiste.items.indices.reversed() where leiste.items[i].itemIdentifier != .flexibleSpace {
            leiste.removeItem(at: i)
        }
        for id in neu { leiste.insertItem(withItemIdentifier: id, at: leiste.items.count) }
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

    private func klapp(_ a: Abschnitt) -> Binding<Bool> {
        Binding(get: { a.offen }, set: { if $0 != a.offen { rahmen.melde("klapp", "\(a.id)=\($0 ? 1 : 0)") } })
    }

    @ViewBuilder private func symbol(_ e: Eintrag) -> some View {
        if e.zustand.isEmpty {
            Image(systemName: e.symbol)
        } else {
            Image(systemName: e.symbol).foregroundStyle(farbe(e.zustand))
        }
    }

    private func hilfe(_ e: Eintrag) -> String { e.hinweis.isEmpty ? e.titel : "\(e.titel): \(e.hinweis)" }

    @ViewBuilder private func zeilen(_ a: Abschnitt) -> some View {
        ForEach(a.eintraege) { e in
            Label {
                Text(e.titel).lineLimit(1).truncationMode(.tail)
            } icon: {
                symbol(e)
            }
            .badge(e.zusatz.isEmpty ? nil : Text(e.zusatz))
            .help(hilfe(e))
            .tag(e.id)
            .simultaneousGesture(TapGesture(count: 2).onEnded { rahmen.melde("geoeffnet", e.id) })
        }
    }

    // Kopf eines klappbaren Abschnitts: Auch ein Klick auf den Namen klappt.
    private func klappkopf(_ a: Abschnitt) -> some View {
        Button { klapp(a).wrappedValue.toggle() } label: {
            Label(a.titel, systemImage: a.symbol)
                .lineLimit(1)
                .frame(maxWidth: .infinity, alignment: .leading)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }

    private var filterzeile: some View {
        HStack(spacing: 6) {
            ForEach(rahmen.stand.filter) { f in
                Picker(f.titel, selection: Binding(
                    get: { f.wahl },
                    set: { if $0 != f.wahl { rahmen.melde("filter", "\(f.id)=\($0)") } })) {
                    ForEach(Array(f.optionen.enumerated()), id: \.offset) { i, text in
                        Text(text).tag(i)
                    }
                }
                .pickerStyle(.menu)
                .labelsHidden()
                .controlSize(.small)
                .frame(maxWidth: .infinity, alignment: .leading)
                .help(f.titel)
            }
        }
    }

    // Fester Bereich unten: Übersicht, Starter, Stammdaten.
    private func fusszeile(_ e: Eintrag, eingerueckt: Bool) -> some View {
        let gewaehlt = e.id == rahmen.stand.auswahl
        return Button { rahmen.melde("gewaehlt", e.id) } label: {
            Label {
                Text(e.titel).lineLimit(1)
            } icon: {
                Image(systemName: e.symbol).foregroundStyle(Color.accentColor).frame(width: 18)
            }
            .padding(.leading, eingerueckt ? 22 : 8)
            .padding(.vertical, 4)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(gewaehlt ? Color.primary.opacity(0.14) : Color.clear,
                        in: RoundedRectangle(cornerRadius: 5))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .help(hilfe(e))
        .accessibilityAddTraits(gewaehlt ? .isSelected : [])
    }

    @ViewBuilder private func fuss(_ a: Abschnitt) -> some View {
        if a.klappbar {
            Button { klapp(a).wrappedValue.toggle() } label: {
                HStack(spacing: 6) {
                    Label {
                        Text(a.titel)
                    } icon: {
                        Image(systemName: a.symbol).foregroundStyle(Color.accentColor).frame(width: 18)
                    }
                    Spacer()
                    Image(systemName: a.offen ? "chevron.down" : "chevron.right")
                        .font(.caption.weight(.semibold))
                        .foregroundStyle(.secondary)
                }
                .padding(.horizontal, 8)
                .padding(.vertical, 4)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityValue(a.offen ? "aufgeklappt" : "zugeklappt")
        }
        if !a.klappbar || a.offen {
            ForEach(a.eintraege) { fusszeile($0, eingerueckt: a.klappbar) }
        }
    }

    var body: some View {
        // Nur Einträge sind wählbar, keine Gruppenköpfe.
        let auswahl = Binding<String?>(
            get: { rahmen.stand.auswahl.isEmpty ? nil : rahmen.stand.auswahl },
            set: { neu in
                if let id = neu, id != rahmen.stand.auswahl,
                   rahmen.stand.abschnitte.contains(where: { a in a.eintraege.contains { $0.id == id } }) {
                    rahmen.melde("gewaehlt", id)
                }
            })
        VStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 8) {
                if !rahmen.stand.titel.isEmpty {
                    Text(rahmen.stand.titel).font(.headline).lineLimit(2)
                        .frame(maxWidth: .infinity, alignment: .leading)
                }
                if !rahmen.stand.filter.isEmpty { filterzeile }
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 6)
            List(selection: auswahl) {
                ForEach(rahmen.stand.abschnitte.filter { !$0.fuss }) { a in
                    if a.klappbar {
                        DisclosureGroup(isExpanded: klapp(a)) { zeilen(a) } label: { klappkopf(a) }
                    } else {
                        Section(a.titel) { zeilen(a) }
                    }
                }
            }
            .listStyle(.sidebar)
            .scrollContentBackground(.hidden)
            Divider()
            VStack(spacing: 1) {
                ForEach(rahmen.stand.abschnitte.filter(\.fuss)) { fuss($0) }
            }
            .padding(8)
        }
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

@_cdecl("tz_rahmen_aktionen")
public func tzRahmenAktionen(_ p: UnsafeMutableRawPointer, _ namen: UnsafePointer<CChar>) {
    let r = Unmanaged<Rahmen>.fromOpaque(p).takeUnretainedValue()
    r.zeige(String(cString: namen).split(separator: ",").map { NSToolbarItem.Identifier(String($0)) })
}

@_cdecl("tz_rahmen_fenster")
public func tzRahmenFenster(_ p: UnsafeMutableRawPointer, _ qtAnsicht: UnsafeMutableRawPointer) {
    let r = Unmanaged<Rahmen>.fromOpaque(p).takeUnretainedValue()
    guard let w = Unmanaged<NSView>.fromOpaque(qtAnsicht).takeUnretainedValue().window else { return }
    let t = NSToolbar(identifier: "hauptfenster")
    t.delegate = r
    t.displayMode = .iconOnly
    w.toolbar = t
    r.leiste = t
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
