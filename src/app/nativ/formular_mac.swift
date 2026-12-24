// macOS: Formularseite in SwiftUI (nativformular.h).
import AppKit
import SwiftUI

struct Wahl: Decodable, Hashable {
    let wert: String
    let titel: String
}

struct Feld: Decodable, Identifiable {
    let id: String
    let art: String
    let titel: String
    let wert: String
    let aktiv: Bool
    let platzhalter: String
    let optionen: [Wahl]
}

struct Gruppe: Decodable, Identifiable {
    let id: String
    let titel: String
    let fuss: String
    let felder: [Feld]
}

struct Inhalt: Decodable {
    let ueberschrift: String
    let gruppen: [Gruppe]
}

final class Formular: ObservableObject {
    @Published var gruppen: [Gruppe] = []
    @Published var ueberschrift = ""
    @Published var werte: [String: String] = [:]
    private var offen: [String: Int] = [:] // Eingaben, die Qt noch nicht verarbeitet hat
    let rueckruf: Rueckruf
    let kontext: UnsafeMutableRawPointer?
    var ansicht: NSView!

    init(rueckruf: @escaping Rueckruf, kontext: UnsafeMutableRawPointer?) {
        self.rueckruf = rueckruf
        self.kontext = kontext
    }

    func setze(_ inhalt: Inhalt) {
        gruppen = inhalt.gruppen
        ueberschrift = inhalt.ueberschrift
        for f in inhalt.gruppen.flatMap(\.felder) where offen[f.id, default: 0] == 0 && werte[f.id] != f.wert {
            werte[f.id] = f.wert
        }
    }

    func melde(_ art: String, _ id: String, _ wert: String) {
        // art und Feld in einem Text; der Rückruf hat zwei Werte. Qt reiht nur ein.
        if art == "geaendert" { offen[id, default: 0] += 1 }
        "\(art):\(id)".withCString { a in wert.withCString { w in rueckruf(kontext, a, w) } }
    }

    func verarbeitet(_ id: String) { offen[id] = max(0, offen[id, default: 0] - 1) }

    func bindung(_ id: String) -> Binding<String> {
        Binding(get: { self.werte[id] ?? "" },
                set: { neu in
                    guard neu != self.werte[id] else { return }
                    self.werte[id] = neu
                    self.melde("geaendert", id, neu)
                })
    }

    private static func form(_ muster: String) -> DateFormatter {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.calendar = Calendar(identifier: .gregorian)
        f.dateFormat = muster
        return f
    }
    static let tag = form("yyyy-MM-dd")
    static let uhr = form("HH:mm")

    func zeitpunkt(_ id: String, _ form: DateFormatter) -> Binding<Date> {
        let text = bindung(id)
        return Binding(get: { form.date(from: text.wrappedValue) ?? Date() },
                       set: { text.wrappedValue = form.string(from: $0) })
    }
}

struct FormularAnsicht: View {
    @ObservedObject var formular: Formular
    @FocusState private var fokus: String?
    @State private var zuletzt: String?

    private func festlegen(_ f: Feld, _ vorgabe: String) -> some View {
        LabeledContent(f.titel) { Button("Festlegen") { formular.bindung(f.id).wrappedValue = vorgabe } }
    }

    @ViewBuilder private func zeile(_ f: Feld) -> some View {
        switch f.art {
        case "text":
            TextField(f.titel, text: formular.bindung(f.id), prompt: Text(f.platzhalter)).focused($fokus, equals: f.id)
        case "datum":
            if (formular.werte[f.id] ?? "").isEmpty {
                festlegen(f, Formular.tag.string(from: Date()))
            } else if let ab = Formular.tag.date(from: f.platzhalter) {
                DatePicker(f.titel, selection: formular.zeitpunkt(f.id, Formular.tag), in: ab..., displayedComponents: .date)
            } else {
                DatePicker(f.titel, selection: formular.zeitpunkt(f.id, Formular.tag), displayedComponents: .date)
            }
        case "zeit":
            if (formular.werte[f.id] ?? "").isEmpty {
                festlegen(f, "10:00")
            } else {
                DatePicker(f.titel, selection: formular.zeitpunkt(f.id, Formular.uhr), displayedComponents: .hourAndMinute)
            }
        case "schalter":
            Toggle(f.titel, isOn: Binding(get: { formular.werte[f.id] == "1" },
                                          set: { formular.bindung(f.id).wrappedValue = $0 ? "1" : "0" }))
        case "wahl":
            Picker(f.titel, selection: formular.bindung(f.id)) {
                ForEach(f.optionen, id: \.self) { Text($0.titel).tag($0.wert) }
            }
        case "knopf":
            LabeledContent(f.titel) { Button(f.wert) { formular.melde("gedrueckt", f.id, "") } }
        case "warnung":
            Label(f.wert, systemImage: "exclamationmark.triangle.fill").foregroundStyle(.orange).font(.callout)
        default:
            Text(f.wert).foregroundStyle(.secondary).font(.callout)
        }
    }

    var body: some View {
        Form {
            // Im Formular, damit sie mit den Karten fluchtet: Der Stil begrenzt deren Breite und mittet sie.
            if !formular.ueberschrift.isEmpty {
                Section {} header: { Text(formular.ueberschrift).font(.title2.bold()).foregroundStyle(.primary) }
            }
            ForEach(formular.gruppen) { g in
                Section {
                    ForEach(g.felder) { f in zeile(f).disabled(!f.aktiv) }
                } header: {
                    if !g.titel.isEmpty { Text(g.titel) }
                } footer: {
                    if !g.fuss.isEmpty { Text(g.fuss).foregroundStyle(.secondary) }
                }
            }
        }
        .formStyle(.grouped)
        .environment(\.locale, Locale(identifier: "de_DE"))
        .onChange(of: fokus) { _, neu in
            if let alt = zuletzt, alt != neu { formular.melde("verlassen", alt, "") }
            if let neu { formular.melde("betreten", neu, "") }
            zuletzt = neu
        }
        .onSubmit { if let f = fokus { formular.melde("verlassen", f, "") } }
    }
}

@_cdecl("tz_formular_erzeuge")
public func tzFormularErzeuge(_ rueckruf: @escaping Rueckruf, _ kontext: UnsafeMutableRawPointer?) -> UnsafeMutableRawPointer {
    let f = Formular(rueckruf: rueckruf, kontext: kontext)
    let v = NSHostingView(rootView: FormularAnsicht(formular: f))
    v.sizingOptions = [] // Größe gibt Qt vor
    v.clipsToBounds = true
    f.ansicht = v
    return Unmanaged.passRetained(f).toOpaque()
}

@_cdecl("tz_formular_ansicht")
public func tzFormularAnsicht(_ p: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer {
    Unmanaged.passUnretained(Unmanaged<Formular>.fromOpaque(p).takeUnretainedValue().ansicht).toOpaque()
}

@_cdecl("tz_formular_inhalt")
public func tzFormularInhalt(_ p: UnsafeMutableRawPointer, _ json: UnsafePointer<CChar>) {
    do {
        let i = try JSONDecoder().decode(Inhalt.self, from: Data(String(cString: json).utf8))
        Unmanaged<Formular>.fromOpaque(p).takeUnretainedValue().setze(i)
    } catch {
        NSLog("Formular: Inhalt nicht lesbar: \(error)")
    }
}

// Sichtprüfung: erstes Textfeld wie ein Klick betreten und über das Textsystem schreiben.
@_cdecl("tz_formular_probe")
public func tzFormularProbe(_ p: UnsafeMutableRawPointer, _ text: UnsafePointer<CChar>) -> Bool {
    func feld(_ v: NSView) -> NSTextField? {
        if let t = v as? NSTextField, t.isEditable { return t }
        for u in v.subviews { if let t = feld(u) { return t } }
        return nil
    }
    let f = Unmanaged<Formular>.fromOpaque(p).takeUnretainedValue()
    guard let t = feld(f.ansicht), let w = t.window, w.makeFirstResponder(t),
          let e = t.currentEditor() as? NSTextView else { return false }
    e.selectAll(nil)
    e.insertText(String(cString: text), replacementRange: NSRange(location: NSNotFound, length: 0))
    return true
}

@_cdecl("tz_formular_verarbeitet")
public func tzFormularVerarbeitet(_ p: UnsafeMutableRawPointer, _ id: UnsafePointer<CChar>) {
    Unmanaged<Formular>.fromOpaque(p).takeUnretainedValue().verarbeitet(String(cString: id))
}

@_cdecl("tz_formular_frei")
public func tzFormularFrei(_ p: UnsafeMutableRawPointer) {
    Unmanaged<Formular>.fromOpaque(p).release()
}
