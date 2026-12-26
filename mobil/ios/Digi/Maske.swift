import UIKit

/// Oberfläche der Wertung. Sie entscheidet nichts: Was zu sehen ist, sagt `Wertung.ansicht`, jeder Tipp geht an die Wertung.
/// Aufgebaut wird nur neu, wenn sich der Aufbau ändert; sonst bringt `immer` die vorhandenen Teile auf den Stand.
/// Gegenstück: mobil/android/…/Maske.kt.
final class Maske: UIView {
    private enum Art { case haupt, normal, gefahr }
    private struct Dialogknopf { let text: String; let art: Art; var tu: () -> Void = {} }
    private struct Zaehler { let text: String; let farbe: UIColor; var klein = "" }
    private static let dialogsperre = 0.5

    private let w: Wertung
    private let texte: Texte
    private let e: Einstellungen
    private var s = Stil(dunkel: false, em: 18)
    private let buehne = UIView()
    private var kopfleiste = UIView()
    private var kopf = UIView()
    private var inhalt = Spalte()
    private var rolle: Rolle?
    private var fussleiste = UIView()
    private var fuss = Spalte()
    private var bau: String?
    private var stelle = ""                            // was gerade gewertet wird: Nur dann bleibt die Rollposition
    private var ansagen: [String] = []
    private var immer: [() -> Void] = []               // nach jeder Änderung
    private var zeiten: [() -> Void] = []              // mehrmals je Sekunde
    private var verschoben = false                     // ein Zeittext hat sich geändert
    private var zeigen: UIView?                        // nach dem Anordnen in den sichtbaren Bereich rollen
    private var dialog: Dialogflaeche?
    private var dialogbau: (() -> Void)?               // baut den offenen Dialog neu, etwa nach dem Drehen
    private var dialogAb = 0.0
    private var ticker: Timer?

    init(_ w: Wertung, _ texte: Texte, _ e: Einstellungen) {
        self.w = w
        self.texte = texte
        self.e = e
        super.init(frame: .zero)
        addSubview(buehne)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    /// Pfeile als Schriftzeichen: iOS nähme sonst die bunten Bilder.
    private func t(_ x: Satz) -> String {
        texte.text(w.sprache, x).replacingOccurrences(of: "▶", with: "▶\u{FE0E}").replacingOccurrences(of: "◀", with: "◀\u{FE0E}")
    }
    private func t(_ k: String) -> String { t(Satz(k)) }
    private func t(_ k: String, _ zahlen: Int...) -> String {
        switch zahlen.count { case 1: return t(Satz(k, zahlen[0])); case 2: return t(Satz(k, zahlen[0], zahlen[1])); default: return t(Satz(k)) }
    }
    private func name(_ x: Tanz) -> String { texte.name(w.sprache, x.name, x.nameEn) }

    private var platz: CGRect { bounds.inset(by: safeAreaInsets) }
    private var breit: CGFloat { platz.width }
    private var hoch: CGFloat { platz.height }
    private var quer: Bool { hoch <= 560 && breit >= 560 } // Handy quer: wenig Höhe
    private var weit: Bool { breit >= 700 }
    private var enger: Bool { breit < 480 }
    private var schriftmass: CGFloat { min(1.3, max(1, UIFontMetrics.default.scaledValue(for: 100, compatibleWith: traitCollection) / 100)) }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        ticker?.invalidate()
        ticker = nil
        guard window != nil else { return }
        let neu = Timer(timeInterval: 0.2, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.schlage() } }
        RunLoop.main.add(neu, forMode: .common) // auch beim Rollen
        ticker = neu
    }
    private func schlage() {
        if bau == nil { return }
        verschoben = false
        zeiten.forEach { $0() }
        if verschoben { ordneAn() }
    }
    override func layoutSubviews() { super.layoutSubviews(); zeichne() }
    override func safeAreaInsetsDidChange() { super.safeAreaInsetsDidChange(); setNeedsLayout() }
    override func traitCollectionDidChange(_ vorher: UITraitCollection?) { super.traitCollectionDidChange(vorher); setNeedsLayout() }

    /// Vor dem Entfernen: Die Aktualisierungen halten sonst Maske und Wertung im Speicher.
    func beende() {
        ticker?.invalidate()
        immer = []
        zeiten = []
        dialogbau = nil
        bau = nil
        buehne.subviews.forEach { $0.removeFromSuperview() }
        dialog?.removeFromSuperview()
        dialog = nil
    }

    // MARK: Aufbau

    func zeichne() {
        if breit <= 0 || hoch <= 0 { return }
        let r = w.gezeigteRunde
        let neu = bauplan(r)
        if neu != bau { bau = neu; baue(r) }
        immer.forEach { $0() }
        zeiten.forEach { $0() }
        ordneAn()
    }
    /// Alles, was den Aufbau bestimmt, als Text.
    private func bauplan(_ r: Runde?) -> String {
        let b = r.flatMap { $0.passt && $0.bekannt ? w.bogen($0) : nil }
        var x: [Any?] = [w.ansicht, r?.freigabe, w.tanz, w.heat, w.sprache, platz, dunkel, e.schrift, schriftmass, w.warnung.map(t), w.wr?.kennung, w.wr?.name, w.veranstaltung]
        x += [r.flatMap { w.hinweis($0) }.map(t), r?.kreuzvorgabe, r?.startnummern, r?.turnier, r?.name, r?.unterschrift, r?.merkpunkte, r?.paarMelden, b?.fest, b?.abgesendet, b?.kurz, b?.wdsf]
        x += [w.restBisRueckkehr != nil, w.andereRunden, w.meldung.map(t), w.pin.isEmpty, r == nil ? w.runden.map { "\($0.freigabe) \($0.passt) \($0.name)" } : nil]
        x += [r?.gebiete.map { "\($0.kuerzel) \($0.name) \($0.nullErlaubt)" }, r?.punkteMax, r?.folge]
        let taenze = r?.taenze.map { "\($0.name)|\($0.nameEn)|\($0.gruppen)|\($0.ausgefallen.sorted())|\($0.stand ?? -1)" } ?? []
        return (x.map { $0.map { "\($0)" } ?? "-" } + taenze).joined(separator: "\n")
    }
    var dunkel: Bool { e.schema == "auto" ? traitCollection.userInterfaceStyle == .dark : e.schema == "dunkel" }

    private func baue(_ r: Runde?) {
        let ort = "\(w.ansicht) \(r?.freigabe ?? "") \(w.tanz) \(w.heat)"
        let bleibt = ort == stelle
        let y = bleibt ? rolle?.contentOffset.y ?? 0 : 0
        stelle = ort
        immer = []
        zeiten = []
        zeigen = nil
        let em = [18, 21, 24][e.schrift - 1] * schriftmass
        // Handy quer, AJS und Punkte auf schmalen Handys: Noch größere Schrift ließe zwischen Kopf und Tasten keinen Platz für die Paare.
        s = Stil(dunkel: dunkel, em: quer ? min(em, max(18, hoch / 18)) : w.ansicht == .ajs || w.ansicht == .punkte ? min(em, max(18, breit / 16)) : em)
        overrideUserInterfaceStyle = e.schema == "auto" ? .unspecified : dunkel ? .dark : .light // Rollbalken
        buehne.subviews.forEach { $0.removeFromSuperview() }
        backgroundColor = s.papier
        kopfleiste = UIView()
        kopfleiste.backgroundColor = s.flaeche
        kopf = baueKopf(r)
        kopfleiste.addSubview(kopf)
        inhalt = Spalte()
        inhalt.rand = UIEdgeInsets(top: s.e(0.6), left: s.e(enger ? 0.5 : 0.8), bottom: s.e(1.2), right: s.e(enger ? 0.5 : 0.8))
        fussleiste = UIView()
        fussleiste.backgroundColor = s.flaeche
        fuss = Spalte()
        fuss.rand = UIEdgeInsets(top: s.e(0.5), left: s.e(0.8), bottom: s.e(0.5), right: s.e(0.8))
        fussleiste.addSubview(fuss)
        let neu = Rolle(inhalt)
        neu.breitest = s.e(56)
        rolle = neu
        for v in [neu, kopfleiste, fussleiste] { buehne.addSubview(v) }

        let vorher = ansagen
        ansagen = []
        if let x = w.warnung { meldung(x, x.schluessel == "ohneVerbindung" ? "warn" : "fehler") }
        if let x = r.flatMap({ w.hinweis($0) }) { meldung(x, "warn") }
        switch w.ansicht {
        case .verbindet: erledigt { gross(t(w.meldung ?? Satz("verbinde"))) }
        case .anmeldung: anmeldung()
        case .verdraengt:
            meldung(Satz("verdraengt"), "warn")
            inhalt.dazu(knopf(t("neuAnmelden"), .haupt) { [w] in w.neuAnmelden() }, s.e(0.6))
        case .version: if let x = w.versionstext { meldung(x, "fehler") }
        case .warten: erledigt { gross(t("warten")); leise(t("wartenHinweis"), true) }
        case .auswahl: auswahl()
        case .geaendert: break // steht schon als Hinweis da
        case .unbekannt: meldung(Satz("rundeUnbekannt"), "fehler")
        case .punkte: if let r { punkte(r) }
        case .kreuze: if let r { reiter(r); punktzeile(r); kreuze(r) }
        case .plaetze: if let r { reiter(r); punktzeile(r); plaetze(r) }
        case .ajs: if let r { ajs(r) }
        case .uebersicht: if let r { zeigeUebersicht(r) }
        case .abgesendet: if let r { abgesendet(r) }
        }
        if y > 0 { ordneAn(); neu.contentOffset.y = min(y, max(0, neu.contentSize.height - neu.bounds.height)) }
        if !bleibt { UIAccessibility.post(notification: .screenChanged, argument: nil) }
        let frisch = ansagen.filter { !vorher.contains($0) }
        if !frisch.isEmpty { sage(frisch.joined(separator: " ")) }
        window?.rootViewController?.setNeedsStatusBarAppearanceUpdate()
        dialogbau?()
    }

    private func ordneAn() {
        let p = platz
        buehne.frame = bounds
        // Die Leisten reichen unter Kamera und Startbalken bis an den Rand, ihr Inhalt nicht.
        let innen = p.width - s.e(1.6)
        let hk = kopf.hoehe(bei: innen) + s.e(0.9)
        kopfleiste.frame = CGRect(x: 0, y: 0, width: bounds.width, height: p.minY + hk)
        kopf.frame = CGRect(x: p.minX + s.e(0.8), y: p.minY + s.e(0.45), width: innen, height: hk - s.e(0.9))
        let bf = min(p.width, s.e(56))
        let hf = fuss.istLeer ? 0 : fuss.hoehe(bei: bf)
        fussleiste.isHidden = fuss.istLeer
        fussleiste.frame = CGRect(x: 0, y: p.maxY - hf, width: bounds.width, height: bounds.maxY - p.maxY + hf)
        fuss.frame = CGRect(x: p.minX + ((p.width - bf) / 2).rounded(.down), y: 0, width: bf, height: hf)
        let unten = fuss.istLeer ? bounds.maxY : p.maxY - hf - 1
        rolle?.frame = CGRect(x: p.minX, y: p.minY + hk + 1, width: p.width, height: max(0, unten - p.minY - hk - 1))
        buehne.backgroundColor = s.papier
        linie(unter: kopfleiste.frame.maxY, 0)
        linie(unter: unten, 1, fuss.istLeer)
        buehne.ordneNeu()
        buehne.layoutIfNeeded()
        if let z = zeigen, let rolle { // das gewählte Feld darf nicht verdeckt sein
            zeigen = nil
            rolle.scrollRectToVisible(z.convert(z.bounds, to: rolle).insetBy(dx: 0, dy: -s.e(0.5)), animated: !UIAccessibility.isReduceMotionEnabled)
        }
        if let d = dialog { d.frame = bounds; d.platz = p; d.ordneNeu(); d.layoutIfNeeded() }
    }
    private let striche = [UIView(), UIView()]
    private func linie(unter y: CGFloat, _ i: Int, _ weg: Bool = false) {
        if striche[i].superview !== buehne { buehne.addSubview(striche[i]) }
        striche[i].backgroundColor = s.linie
        striche[i].isHidden = weg
        striche[i].frame = CGRect(x: 0, y: y, width: bounds.width, height: 1)
    }
    private func sage(_ x: String) {
        UIAccessibility.post(notification: .announcement, argument: NSAttributedString(string: x, attributes: [.accessibilitySpeechQueueAnnouncement: true]))
    }

    private func baueKopf(_ r: Runde?) -> UIView {
        let wrText = w.wr.map { t(Satz("angemeldetAls", .wort($0.kennung), .wort($0.name))) } ?? ""
        let z1 = Kopfzeile(text("", 1.0, s.tinte, true), r.map { texte.name(w.sprache, $0.turnier, $0.turnierEn) } ?? wrText, r.map { texte.name(w.sprache, $0.name, $0.nameEn) } ?? "")
        let z2 = einzeilig(text(r != nil ? wrText : w.veranstaltung, 0.8, s.leise))
        let punkt = UIView()
        let stand = einzeilig(text("", 0.78, s.leise))
        zeiten.append { [unowned self] in
            let v = w.verbindung
            s.faerbe(punkt, v == .an ? s.gut : v == .aus ? s.fehler : s.leise, .clear, 0.4)
            stand.textColor = v == .aus ? s.fehler : s.leise
            schreibe(stand, t(w.verbindungstext))
        }
        let verbindung = Zeile([.init(v: punkt, breite: .fest(s.e(0.8)), hoch: s.e(0.8)), .init(v: stand, breite: .wunsch, links: s.e(0.35))])
        let aa = Taste(s, 0.6, 1.0, 2.6, "Aa") { [unowned self] in zeigeEinstellungen() }
        aa.hilfe = t("einstellungen")
        aa.faerbe(.clear, s.linie, s.tinte, dick: 1)
        let titel = breit < 640 ? Spalte([z1, Zeile([.init(v: z2, breite: .teil(1)), .init(v: verbindung, breite: .wunsch, links: s.e(0.6))])])
            : Zeile([.init(v: Spalte([z1, z2]), breite: .teil(1)), .init(v: verbindung, breite: .wunsch, links: s.e(0.6))])
        return Zeile([.init(v: titel, breite: .teil(1)), .init(v: aa, breite: .fest(s.e(2.8)), links: s.e(0.6))])
    }

    // MARK: Anmeldung, Auswahl, Quittung

    /// Nur wenn die Sitzung endet, während hier noch Ungesendetes liegt; sonst fragt die Startseite nach der PIN.
    private func anmeldung() {
        gross(t("pinTitel"))
        leise(t("pinHinweis"), true)
        meldung(Satz("pinOffen"), "warn")
        let stellen = (0..<6).map { _ in mitte(text("", 1.6, s.tinte, true)) }
        let reihe = Zeile(stellen.map { .init(v: $0, breite: .fest(s.e(2.6)), links: s.e(0.4), hoch: s.e(3.2)) })
        reihe.mittig = true
        inhalt.dazu(reihe, s.e(0.6))
        immer.append { [unowned self] in
            for (i, v) in stellen.enumerated() {
                let voll = i < w.pin.count
                v.text = voll ? "•" : ""
                v.layer.masksToBounds = true
                s.faerbe(v, s.flaeche, voll ? s.akzent : s.linie, 0.5)
            }
        }
        if let m = w.meldung { meldung(m, "fehler") }
        let tasten = Raster(3, luecke: s.e(0.55))
        func taste(_ x: String, _ hilfe: String? = nil, _ tu: @escaping () -> Void) {
            let k = Taste(s, 0.8, x.count > 1 ? 1.0 : 1.6, 3.6, x, tu)
            k.hilfe = hilfe
            k.faerbe(s.flaeche, s.linie, s.tinte, dick: 1)
            tasten.addSubview(k)
        }
        for z in 1...9 { taste("\(z)") { [w] in w.ziffer(z) } }
        taste(t("leeren")) { [w] in w.loescheZiffer(alle: true) }
        taste("0") { [w] in w.ziffer(0) }
        taste("⌫", t("loeschenHilfe")) { [w] in w.loescheZiffer(alle: false) }
        inhalt.dazu(tasten, s.e(0.6))
    }

    private func auswahl() {
        gross(t("rundeWaehlen"), false)
        for r in w.runden {
            let k = knopf("", .normal) { [w] in w.waehleRunde(r.freigabe) }
            k.frei(r.passt)
            immer.append { [unowned self] in
                let tanz = r.tanz == nil ? "" : " · " + (r.taenze.first.map(name) ?? "")
                let titel = "\(texte.name(w.sprache, r.turnier, r.turnierEn)) · \(texte.name(w.sprache, r.name, r.nameEn))\(tanz)"
                k.beschrifte(r.passt ? "\(titel)\n\(t(r.bekannt && w.bogen(r).abgesendet ? "abgesendet" : "offen"))" : t("rundeGeaendert"))
            }
            inhalt.dazu(k, s.e(0.6))
        }
    }

    private func abgesendet(_ r: Runde) {
        let b = w.bogen(r)
        erledigt {
            let haken = mitte(text(b.abgesendet ? "✓" : "…", 3.5, s.gut, true))
            haken.isAccessibilityElement = false
            inhalt.dazu(haken)
            if b.abgesendet { gross(t("gesendet")) } else {
                let warten = gross(t(w.wartetext))
                immer.append { [unowned self] in schreibe(warten, t(w.wartetext)) }
            }
            if let summe = w.summe(r) {
                leise(t("pruefsumme"), true)
                inhalt.dazu(mitte(fest(text("\(summe)", 2.6, s.tinte, true))))
                if let anders = b.wdsf, anders >= 0, anders != summe { meldung(Satz("pruefsummeAnders", anders), "fehler") }
            }
            if b.abgesendet && !b.kurz.isEmpty { inhalt.dazu(mitte(fest(text(t(Satz("vergleich", .wort(b.kurz))), 1.0, s.tinte, true))), s.e(0.4)) }
            if b.abgesendet { leise(t("gesendetHinweis"), true) }
            if w.restBisRueckkehr != nil {
                inhalt.dazu(knopf(t("fertig"), .haupt) { [w] in w.kehreZurueck() }, s.e(1))
                let rest = leise("", true)
                zeiten.append { [unowned self] in if let n = w.restBisRueckkehr { schreibe(rest, t("zurueckIn", n)) } }
            } else if w.andereRunden { inhalt.dazu(knopf(t("naechste"), .haupt) { [w] in w.naechsteRunde() }, s.e(1)) }
            else { leise(t("wartenHinweis"), true) }
        }
    }

    // MARK: Kreuze und Plätze

    private func reiter(_ r: Runde) {
        let b = w.bogen(r)
        var teile: [Zeile.Teil] = []
        var aktiv: UIView?
        for (i, tz) in r.taenze.enumerated() {
            let fest = Regeln.istFest(r, b, i)
            let k = Taste(s, 1.45, 1.0, 2.9) { [w] in w.waehleTanz(i) }
            k.polster = UIEdgeInsets(top: 0, left: s.e(0.9), bottom: 0, right: s.e(0.9))
            if fest { k.hilfe = "\(name(tz)), \(t("bestaetigt"))" }
            k.isEnabled = !fest
            immer.append { [unowned self] in
                k.beschrifte(name(tz) + (fest ? " ✓" : r.istKreuze && Regeln.kreuzStand(r, w.bogen(r), i).zuViele ? " !" : "")) // nur „zu viele“ markieren
                if fest { k.faerbe(s.flaeche, s.linie, s.gut) } else { k.waehle(i == w.tanz) }
            }
            if i == w.tanz { aktiv = k }
            teile.append(.init(v: k, breite: .wunsch, links: i == 0 ? 0 : s.e(0.4)))
        }
        let schieber = Rolle(Zeile(teile), quer: true)
        schieber.zuerst = aktiv // der gewählte Tanz muss zu sehen sein
        inhalt.dazu(schieber, s.e(0.4))
        tanzkopf(r, w.tanz, nil)
    }

    /// Tanz, daneben die Zahl der Paare und wie viele weiterkommen, bei AJS der Heat.
    private func tanzkopf(_ r: Runde, _ i: Int, _ heat: String?) {
        let n = r.startnummern.filter { !r.taenze[i].ausgefallen.contains($0) }.count
        let starter = r.starter.isEmpty ? t("paare", n) : t(Satz("starter", .zahl(n), .wort(texte.name(w.sprache, r.starter, r.starterEn))))
        let rechts = heat ?? starter + (r.taenze[i].solo ? " · " + t("soloTanz") : "") + (r.kreuzvorgabe > 0 ? " · " + t("weiterkommen", r.kreuzvorgabe) : "")
        let titel = ueberschrift(text(name(r.taenze[i]), heat == nil ? 1.35 : 1.2, s.tinte, true))
        let daneben = text(rechts, heat == nil ? 1.0 : 1.1, heat == nil ? s.leise : s.tinte, heat != nil)
        inhalt.dazu(breit < s.e(18) ? Spalte([titel, daneben]) : Zeile([.init(v: titel, breite: .teil(1)), .init(v: daneben, breite: .wunsch, links: s.e(0.6))]), s.e(0.3))
    }

    /// Formation: zurück zu den Punkten; darüber, wer punktgleich ist, solange Kreuze oder Plätze fehlen.
    private func punktzeile(_ r: Runde) {
        if r.gebiete.isEmpty { return }
        let gleich = text("", 1.0, s.tinte)
        let hinweis = kasten(gleich, fehler: false)
        hinweis.isHidden = true
        immer.append { [unowned self] in
            let b = w.bogen(r)
            let offen = Regeln.punktvorschlag(r, b).gleich
            let fertig = r.istPlaetze ? Regeln.platzStand(r, b, w.tanz).ok : Regeln.kreuzStand(r, b, w.tanz).ok
            let weg = offen.isEmpty || fertig
            let neu = t(Satz("punkteGleich", .wort(offen.map { "\($0)" }.joined(separator: ", "))))
            if !weg && (hinweis.isHidden || gleich.text != neu) { sage(neu) }
            schreibe(gleich, neu)
            hinweis.isHidden = weg
        }
        inhalt.dazu(hinweis, s.e(0.4))
        inhalt.dazu(Zeile([.init(v: knopf(t("punkteAendern"), .normal) { [w] in w.aenderePunkte() }, breite: .wunsch)]), s.e(0.5))
    }
    private func punktsumme(_ r: Runde, _ nr: Int) -> String {
        let summe = Regeln.punktsummen(r, w.bogen(r))[r.spalte(nr)]
        return summe < 0 ? "–" : "\(summe)"
    }

    /// Merkpunkte des gezeigten Tanzes als Punkte; leer = keine oder abgeschaltet.
    private func merk(_ r: Runde, _ nr: Int) -> String { String(repeating: "●", count: r.merkpunkte ? w.bogen(r).merkpunkte(w.tanz, nr) : 0) }
    /// Vorgelesen wird die Nummer mit der Summe, nicht die Merkpunkte.
    private func nummerntext(_ r: Runde, _ nr: Int) -> String {
        t("nr", nr) + (r.gebiete.isEmpty ? "" : ", " + t(Satz("punkteSumme", .wort(punktsumme(r, nr)))))
    }

    private func kreuze(_ r: Runde) {
        let i = w.tanz
        let alle = Regeln.heats(r, i)
        let aus = r.taenze[i].ausgefallen
        func an(_ nr: Int) -> Bool { w.bogen(r).werte[i][r.spalte(nr)] == 1 }
        if alle.count > 1 { // je Gruppe eine Seite; innerhalb des Tanzes frei hin und her
            let wahl = Raster(0, mindest: s.e(6.5), luecke: s.e(0.4))
            wahl.fuellend = true
            for (n, g) in alle.enumerated() {
                let k = Taste(s, 0.6, 1.0, 2.9) { [w] in w.waehleHeat(n) }
                immer.append { [unowned self] in
                    k.beschrifte("\(t("gruppe", n + 1)) ✕\(g.filter(an).count)")
                    if n == w.heat { k.faerbe(s.flaeche, s.akzent, s.akzent, an: true, dick: 4) } else { k.faerbe(s.flaeche, s.linie, s.tinte) }
                }
                wahl.addSubview(k)
            }
            inhalt.dazu(wahl, s.e(0.5))
        }
        let feld = Raster(0, mindest: s.e(weit ? 5.4 : 4.6), luecke: s.e(0.55))
        for nr in alle[w.heat] {
            let fehlt = aus.contains(nr)
            let k = Taste(s, 0.8, weit ? 2.0 : 1.7, weit ? 5.4 : 4.6, "\(nr)") { [w] in w.kreuz(nr) }
            k.eckzeichen = "✕"
            if fehlt { streiche(k.schrift); k.hilfe = "\(nr), \(t("ausgefallen"))" }
            if !fehlt && (!r.gebiete.isEmpty || r.merkpunkte) {
                immer.append { [unowned self] in
                    let klein = [r.gebiete.isEmpty ? "" : punktsumme(r, nr), merk(r, nr)].filter { !$0.isEmpty }
                    if klein.isEmpty { k.beschrifte("\(nr)") } else { k.beschrifte("\(nr)", klein: klein.joined(separator: "\n")) }
                    k.hilfe = nummerntext(r, nr)
                }
            }
            if !fehlt && r.merkpunkte { k.beiLangemDruck = { [w] in w.merke(nr) } }
            immer.append { [unowned self] in
                if fehlt && !an(nr) { k.faerbe(s.gesperrt, s.linie, s.leise) } else { k.waehle(an(nr)) }
                k.isEnabled = !fehlt || an(nr) // ein schon gesetztes Kreuz darf weg und neu vergeben werden
            }
            feld.addSubview(k)
        }
        inhalt.dazu(feld, s.e(0.5))
        if r.merkpunkte { leise(t("merkpunkte"), false) }
        if r.paarMelden { inhalt.dazu(Zeile([.init(v: knopf(t("paarFehlt"), .normal) { [w] in w.paarFehlt() }, breite: .wunsch)]), s.e(0.5)) }
        navigation(r, alle.count) { [unowned self] in
            let st = Regeln.kreuzStand(r, w.bogen(r), i)
            return Zaehler(text: st.v > 0 ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n), farbe: st.ok ? s.gut : st.zuViele ? s.warn : s.tinte,
                           klein: st.v == 0 || st.ok ? "" : st.zuViele ? t("kreuzeZuViel", st.n - st.v) : t("kreuzeZuWenig", st.v - st.n))
        }
    }

    private func plaetze(_ r: Runde) {
        let i = w.tanz
        let aus = r.taenze[i].ausgefallen
        func stand() -> Platzstand { Regeln.platzStand(r, w.bogen(r), i) }
        let n = stand().n
        let rand = UIEdgeInsets(top: s.e(0.3), left: s.e(0.3), bottom: s.e(0.3), right: s.e(0.3))
        for nr in r.startnummern.sorted() {
            let nummer = mitte(text("\(nr)", enger ? 1.35 : 1.5, s.tinte, true))
            var links: UIView = nummer
            var teile: [UIView] = [nummer]
            if r.merkpunkte && !aus.contains(nr) {
                let punkte = mitte(text("", 0.7, s.tinte))
                punkte.numberOfLines = 1
                punkte.adjustsFontSizeToFitWidth = true
                immer.append { [unowned self] in
                    schreibe(punkte, merk(r, nr))
                    punkte.isHidden = merk(r, nr).isEmpty
                }
                teile.append(punkte)
            }
            if !r.gebiete.isEmpty && !aus.contains(nr) {
                let summe = mitte(text("", 0.85, s.leise, true))
                immer.append { [unowned self] in
                    schreibe(summe, punktsumme(r, nr))
                    summe.accessibilityLabel = t(Satz("punkteSumme", .wort(punktsumme(r, nr))))
                }
                teile.append(summe)
            }
            if teile.count > 1 { links = Spalte(teile) }
            if r.merkpunkte && !aus.contains(nr) {
                let mittig = Zeile([.init(v: links, breite: .teil(1))])
                mittig.mindesthoehe = s.e(2.9)
                let tipp = Tippzeile(mittig, "") { [w] in w.merke(nr) }
                immer.append { [unowned self] in tipp.accessibilityLabel = nummerntext(r, nr) }
                links = tipp
            }
            let vorn = Zeile.Teil(v: links, breite: .fest(nummernbreite(r, nummer, enger ? 2.3 : 2.9)))
            if aus.contains(nr) {
                nummer.textColor = s.leise
                streiche(nummer)
                let zeile = Zeile([vorn, .init(v: text(t("ausgefallen"), 1.0, s.leise), breite: .teil(1))])
                zeile.rand = rand
                zeile.mindesthoehe = s.e(2.9)
                s.faerbe(zeile, s.flaeche, s.linie, 0.8)
                inhalt.dazu(zeile, s.e(0.4))
                continue
            }
            // Bis 7 Plätze in einer Zeile, sonst zwei gleich lange Zeilen.
            let knoepfe = Raster(n <= 7 ? max(1, n) : (n + 1) / 2, luecke: s.e(0.25))
            func eigener() -> Int { w.bogen(r).werte[i][r.spalte(nr)] }
            for p in stride(from: 1, through: n, by: 1) {
                let k = Taste(s, 0.55, 1.15, 2.9, "\(p)") { [w] in w.platz(nr, p) }
                k.hilfe = t("nrPlatz", nr, p)
                immer.append { [unowned self] in
                    if eigener() == p && stand().doppelt.contains(p) { k.faerbe(s.fehler, s.fehler, s.fehlerFlaeche, an: true) } else { k.waehle(eigener() == p, s.papier) }
                }
                knoepfe.addSubview(k)
            }
            let zeile = Zeile([vorn, .init(v: knoepfe, breite: .teil(1))])
            zeile.rand = rand
            immer.append { [unowned self] in
                let doppelt = stand().doppelt.contains(eigener())
                s.faerbe(zeile, doppelt ? s.fehlerFlaeche : s.flaeche, doppelt ? s.fehler : s.linie, 0.8)
            }
            inhalt.dazu(zeile, s.e(0.4))
        }
        if r.merkpunkte { leise(t("merkpunkteNr"), false) }
        navigation(r, 1) { [unowned self] in
            let st = stand()
            return Zaehler(text: st.ok ? t("plaetzeVoll") : t("plaetzeOffen", st.vergeben, st.n), farbe: st.ok ? s.gut : st.doppelt.isEmpty ? s.tinte : s.fehler,
                           klein: (st.doppelt.map { t("platzDoppelt", $0) } + (st.vergeben > 0 ? st.fehlt.map { t("platzFehlt", $0) } : [])).joined(separator: " · "))
        }
    }

    /// So breit wie die längste Startnummer der Runde: Nummern brechen nie um und stehen untereinander.
    private func nummernbreite(_ r: Runde, _ v: UILabel, _ mindest: Double) -> CGFloat {
        v.numberOfLines = 1
        let laengste = r.startnummern.map { NSAttributedString(string: "\($0)", attributes: [.font: v.font as Any]).size().width }.max() ?? 0
        return max(s.e(mindest), laengste.rounded(.up) + s.e(0.5))
    }

    private func zaehler(_ stand: @escaping () -> Zaehler) -> UIView {
        let gross = text("", 1.05, s.tinte, true)
        let klein = text("", 0.78, s.leise)
        gross.accessibilityTraits = .updatesFrequently
        immer.append { [unowned self] in
            let z = stand()
            if gross.text != z.text { if gross.text?.isEmpty == false { sage(z.text) }; gross.text = z.text }
            gross.textColor = z.farbe
            klein.text = z.klein
            klein.isHidden = z.klein.isEmpty
        }
        return Spalte([gross, klein])
    }

    /// Innerhalb des Tanzes geht es vor und zurück, aus ihm heraus nur über „Tanz bestätigen“.
    private func navigation(_ r: Runde, _ gruppen: Int, _ stand: @escaping () -> Zaehler) {
        var teile: [Zeile.Teil] = []
        if w.heat > 0 {
            let k = knopf(t("zurueck"), .normal) { [w] in w.waehleHeat(w.heat - 1) }
            k.hilfe = t("vorigeGruppe")
            teile.append(.init(v: k, breite: .wunsch))
        }
        let z = zaehler(stand)
        let eng = w.heat > 0 && breit < s.e(18) // schmales Handy mit großer Schrift: der Zähler bekommt eine eigene Zeile
        if eng { fuss.dazu(z) } else { teile.append(.init(v: z, breite: .teil(1), links: teile.isEmpty ? 0 : s.e(0.5))) }
        let k: Taste
        if w.heat < gruppen - 1 { k = knopf(t("weiter"), .haupt) { [w] in w.waehleHeat(w.heat + 1) } } else {
            k = knopf(t("tanzBestaetigen"), .haupt) { [w] in w.bestaetige() }
            immer.append { [w] in k.frei(w.kannBestaetigen) }
        }
        teile.append(.init(v: k, breite: eng ? .teil(1) : .wunsch, links: s.e(0.5)))
        fuss.dazu(Zeile(teile), eng ? s.e(0.4) : 0)
    }

    // MARK: Punkte je Wertungsgebiet (Formation)

    private func punkte(_ r: Runde) {
        let aus = r.taenze[0].ausgefallen
        let anzahl = r.gebiete.count
        tanzkopf(r, 0, nil)
        let namen = Raster(anzahl <= 2 || weit || quer ? anzahl : 2, luecke: s.e(0.5))
        for g in r.gebiete {
            var zeilen: [UIView] = [text(g.kuerzel, 1.25, s.aufAkzent, true), text(g.name, 0.78, s.aufAkzent)]
            if g.nullErlaubt { zeilen.append(text(t("punkteLift"), 0.85, s.aufAkzent, true)) }
            let feld = Spalte(zeilen)
            feld.rand = UIEdgeInsets(top: s.e(0.3), left: s.e(0.7), bottom: s.e(0.3), right: s.e(0.7))
            s.faerbe(feld, s.akzent, .clear, 0.6)
            namen.addSubview(feld)
        }
        inhalt.dazu(namen, s.e(0.4))

        let liste = Raster(quer && anzahl <= 2 ? 2 : 1, luecke: s.e(0.35))
        for nr in r.folge {
            let nummer = mitte(text("\(nr)", 1.6, s.tinte, true))
            var teile: [Zeile.Teil] = [.init(v: nummer, breite: .fest(nummernbreite(r, nummer, 2.6)))]
            if aus.contains(nr) {
                nummer.textColor = s.leise
                streiche(nummer)
                teile.append(.init(v: text(t("ausgefallen"), 1.0, s.leise), breite: .teil(1)))
            } else {
                for i in 0..<anzahl { teile.append(.init(v: punkttaste(r, Punktfeld(nr: nr, gebiet: i)), breite: .teil(1), links: s.e(0.4))) }
                let summe = einzeilig(text("", 1.5, s.tinte, true))
                summe.textAlignment = .right
                immer.append { [unowned self] in
                    schreibe(summe, punktsumme(r, nr))
                    summe.accessibilityLabel = t(Satz("punkteSumme", .wort(punktsumme(r, nr))))
                }
                teile.append(.init(v: summe, breite: .fest(s.e(2.6))))
            }
            let zeile = Zeile(teile)
            zeile.rand = UIEdgeInsets(top: 0, left: 0, bottom: 0, right: s.e(0.3))
            zeile.mindesthoehe = s.e(3.0)
            liste.addSubview(zeile)
        }
        inhalt.dazu(liste, s.e(0.3))

        let stand = zaehler { [unowned self] in
            let n = Regeln.punkteOffen(r, w.bogen(r)).count
            return n > 0 ? Zaehler(text: t("punkteFehlend", n), farbe: s.tinte) : Zaehler(text: "✓", farbe: s.gut)
        }
        let weiter = knopf(t(r.istPlaetze ? "punkteWeiterPlaetze" : "punkteWeiterKreuze"), .haupt) { [w] in w.punkteWeiter() }
        immer.append { [w] in weiter.frei(w.punkteFertig) }
        eingabefuss(punkttastatur(r), stand, weiter, untereinander: breit < s.e(21))
    }

    /// Ein Feld der Liste; die Punkttastatur schreibt in das gewählte.
    private func punkttaste(_ r: Runde, _ f: Punktfeld) -> Taste {
        let k = Taste(s, 0.6, 1.5, 3.0) { [w] in w.waehlePunktfeld(f) }
        var war = false
        immer.append { [unowned self] in
            let v = Regeln.punkteVon(r, w.bogen(r))[f.gebiet][r.spalte(f.nr)]
            let an = w.punktfeld == f
            let wert = v < 0 ? "–" : "\(v)"
            k.beschrifte(wert)
            k.hilfe = "\(t("nr", f.nr)), \(r.gebiete[f.gebiet].kuerzel): \(wert)"
            k.faerbe(s.flaeche, an ? s.akzent : s.linie, v < 0 ? s.leise : s.tinte, an: an, dick: an ? 4 : 2)
            if an && !war { zeigen = k }
            war = an
        }
        return k
    }

    /// Ein Tipp je Wert; die 0 (Lift) gibt es nur, wo sie erlaubt ist.
    private func punkttastatur(_ r: Runde) -> UIView {
        let von = r.gebiete.contains { $0.nullErlaubt } ? 0 : 1
        let tasten = r.punkteMax - von + 1
        let tastatur = Raster(weit || quer ? tasten : (tasten + 1) / 2, luecke: s.e(0.35))
        for x in stride(from: von, through: r.punkteMax, by: 1) {
            let k = Taste(s, 0.8, quer && breit < 720 ? 1.05 : 1.35, quer ? 2.5 : 3.0, "\(x)") { [w] in w.punkte(x) }
            k.schrift.numberOfLines = 1
            k.polster = .zero
            k.hilfe = t("punkteTaste", x)
            immer.append { [unowned self] in
                guard let f = w.punktfeld else { k.frei(false); k.waehle(false); return }
                k.frei(x > 0 || r.gebiete[f.gebiet].nullErlaubt)
                k.waehle(Regeln.punkteVon(r, w.bogen(r))[f.gebiet][r.spalte(f.nr)] == x)
            }
            tastatur.addSubview(k)
        }
        return tastatur
    }

    /// Tastatur und darunter Zähler und Knopf; Handy quer: beides rechts daneben; `untereinander`: für beides nebeneinander ist es zu schmal.
    private func eingabefuss(_ tastatur: UIView, _ stand: UIView, _ ok: UIView, untereinander: Bool = false) {
        if quer { fuss.dazu(Zeile([.init(v: tastatur, breite: .teil(1)), .init(v: Spalte([stand, ok]), breite: .fest(s.e(11)), links: s.e(0.7))])) } else {
            fuss.dazu(tastatur)
            fuss.dazu(untereinander ? Spalte([stand, ok]) : Zeile([.init(v: stand, breite: .teil(1)), .init(v: ok, breite: .wunsch)]), s.e(0.55))
        }
    }

    // MARK: Absolute Wertung

    private func ziffern(_ v: Int) -> String { v < 0 ? "–" : "\(v / 100)\(t("komma"))\(v % 100 < 10 ? "0" : "")\(v % 100)" }
    private func komponente(_ a: AjsVorgabe, _ i: Int) -> String {
        let k = i < a.komponenten.count ? a.komponenten[i].map(\.kuerzel).joined(separator: " + ") : ""
        return k.isEmpty ? t("ajsWert") : k
    }

    private func ajs(_ r: Runde) {
        guard let a = r.ajs else { return }
        let alle = Regeln.heats(r, 0)
        let heat = alle[w.heat]
        let aus = r.taenze[0].ausgefallen
        tanzkopf(r, 0, alle.count > 1 ? t("heatVon", w.heat + 1, alle.count) : nil)

        let uhrText = text("", 1.0, s.tinte, true)
        let uhrZeit = text("", quer ? 1.4 : 1.7, s.tinte, true)
        uhrZeit.font = .monospacedDigitSystemFont(ofSize: s.e(quer ? 1.4 : 1.7), weight: .bold)
        let uhr = Zeile([.init(v: uhrText, breite: .teil(1)), .init(v: uhrZeit, breite: .wunsch)])
        uhr.rand = UIEdgeInsets(top: s.e(0.15), left: s.e(0.8), bottom: s.e(0.15), right: s.e(0.8))
        zeiten.append { [unowned self] in
            let u = w.uhr
            if uhr.isHidden != (u == nil) { uhr.isHidden = u == nil; verschoben = true }
            guard let u else { return }
            s.faerbe(uhr, u.rot ? s.alarm : s.flaeche, u.rot ? s.alarm : s.linie, 0.6)
            for x in [uhrText, uhrZeit] { x.textColor = u.rot ? .white : s.tinte }
            schreibe(uhrText, t(u.bestaetigen ? "jetztBestaetigen" : "restzeit"))
            schreibe(uhrZeit, u.text)
        }
        inhalt.dazu(uhr, s.e(0.3))

        // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
        let anzahl = a.solo ? 2 : 1
        let felder = Raster(anzahl, luecke: s.e(0.5))
        for i in 0..<anzahl {
            let namen = i < a.komponenten.count ? a.komponenten[i].map(\.name).filter { !$0.isEmpty }.joined(separator: " + ") : ""
            var zeilen: [UIView] = [text(komponente(a, i), 1.25, s.aufAkzent, true)]
            if !namen.isEmpty { zeilen.append(text(namen, 0.78, s.aufAkzent)) }
            if a.nurPraesentation && i == anzahl - 1 { zeilen.append(text(t("nurPraesentation"), 0.85, s.aufAkzent, true)) }
            let kasten = Spalte(zeilen)
            kasten.rand = UIEdgeInsets(top: s.e(0.3), left: s.e(0.7), bottom: s.e(0.3), right: s.e(0.7))
            s.faerbe(kasten, s.akzent, .clear, 0.6)
            felder.addSubview(kasten)
        }
        inhalt.dazu(felder, s.e(0.4))

        let gross = weit && hoch >= 850
        let liste = Raster(a.solo ? (quer ? 2 : 1) : quer ? 3 : 2, luecke: s.e(0.35))
        for nr in heat {
            let spalte = r.spalte(nr)
            let nummer = mitte(text("\(nr)", 1.6, s.tinte, true))
            var teile: [Zeile.Teil] = [.init(v: nummer, breite: .fest(nummernbreite(r, nummer, 2.6)))]
            if aus.contains(nr) {
                nummer.textColor = s.leise
                streiche(nummer)
                teile.append(.init(v: text(t("ausgefallen"), 1.0, s.leise), breite: .teil(1)))
            } else {
                for i in 0..<anzahl {
                    let f = AjsFeld(nr: nr, zweiter: i == 1)
                    let k = Taste(s, 0.6, 1.5, gross ? 3.8 : 3.0) { [w] in w.waehleFeld(f) }
                    var war = false
                    immer.append { [unowned self] in
                        let v = (i == 1 ? w.bogen(r).werte2 : w.bogen(r).werte)[0][spalte]
                        let an = w.feld == f
                        k.beschrifte(ziffern(v))
                        k.hilfe = "\(t("nr", nr)), \(komponente(a, i)): \(ziffern(v))"
                        k.faerbe(s.flaeche, an ? s.akzent : s.linie, v < 0 ? s.leise : s.tinte, an: an, dick: an ? 4 : 2)
                        if an && !war { zeigen = k }
                        war = an
                    }
                    teile.append(.init(v: k, breite: .teil(1), links: s.e(0.4)))
                }
            }
            let zeile = Zeile(teile)
            zeile.mindesthoehe = s.e(gross ? 3.8 : 3.0)
            liste.addSubview(zeile)
        }
        inhalt.dazu(liste, s.e(0.3))

        let tastatur = ajsTastatur(r, a, gross)
        let stand = zaehler { [unowned self] in
            let n = Regeln.ajsOffen(r, w.bogen(r), heat).count
            return n > 0 ? Zaehler(text: t("ajsFehlend", n), farbe: s.tinte) : Zaehler(text: "✓", farbe: s.gut)
        }
        // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
        let ok = knopf(t(w.letzterHeat && !r.unterschrift ? "bestaetigenAbsenden" : "heatBestaetigen"), .haupt) { [w] in w.bestaetige() }
        immer.append { [w] in ok.frei(w.kannBestaetigen) }
        eingabefuss(tastatur, stand, ok)
    }

    /// Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil; der springt zum nächsten offenen Feld.
    private func ajsTastatur(_ r: Runde, _ a: AjsVorgabe, _ gross: Bool) -> UIView {
        func wert() -> Int { w.feld.map { ($0.zweiter ? w.bogen(r).werte2 : w.bogen(r).werte)[0][r.spalte($0.nr)] } ?? -1 }
        let hoehe = quer ? 2.5 : gross ? 3.6 : 3.0
        func taste(_ x: String, _ tu: @escaping () -> Void) -> Taste {
            let k = Taste(s, 0.8, quer && breit < 720 ? 1.05 : 1.35, hoehe, x, tu)
            k.schrift.numberOfLines = 1
            k.polster = .zero
            return k
        }
        func stelle(_ k: Taste, _ ziel: Int, _ an: Bool, _ grund: UIColor) {
            k.hilfe = t(Satz("ajsTaste", .wort(ziffern(ziel))))
            k.frei(ziel >= a.min && ziel <= a.max)
            k.waehle(an, grund)
        }
        let teile = Regeln.ajsTeile(a)
        if teile.isEmpty { // ungewöhnliches Raster: jeden Wert einzeln
            let alle = Raster(0, mindest: s.e(4.2), luecke: s.e(0.35))
            for v in stride(from: a.min, through: a.max, by: max(1, a.schritt)) {
                let k = taste(ziffern(v)) { [w] in w.ajs(v, weiter: true) }
                immer.append { [unowned self] in stelle(k, v, v == wert(), s.flaeche) }
                alle.addSubview(k)
            }
            let rolle = Rolle(alle)
            rolle.hoechstens = (hoch * 0.4).rounded(.down)
            return rolle
        }
        let ganze = Raster(weit || quer ? 10 : 5, luecke: s.e(0.35))
        for z in stride(from: (a.min + 99) / 100, through: a.max / 100, by: 1) {
            let k = taste("\(z)") { [w] in w.ajs(z * 100, weiter: false) }
            immer.append { [unowned self] in stelle(k, z * 100, wert() >= 0 && wert() / 100 == z, s.flaeche) }
            ganze.addSubview(k)
        }
        let rest = Raster(teile.count, luecke: s.e(0.35))
        for teil in teile {
            let k = taste("\(t("komma"))\(teil < 10 ? "0" : "")\(teil)") { [w] in if wert() >= 0 { w.ajs(wert() / 100 * 100 + teil, weiter: true) } }
            immer.append { [unowned self] in
                stelle(k, max(0, wert()) / 100 * 100 + teil, wert() >= 0 && wert() % 100 == teil, s.papier)
                if wert() < 0 { k.frei(false) }
            }
            rest.addSubview(k)
        }
        return Spalte([ganze, rest], abstand: s.e(0.45))
    }

    // MARK: Übersicht und Unterschrift

    private func zeigeUebersicht(_ r: Runde) {
        let b = w.bogen(r)
        let alles = Regeln.allesBestaetigt(r, b)
        gross(t("uebersicht"), false)
        if !r.istAjs { leise(t("uebersichtHinweis"), false) }
        let tafel = Spalte()
        s.faerbe(tafel, s.flaeche)
        for (i, tz) in r.taenze.enumerated() {
            let fest = r.istAjs ? alles : Regeln.istFest(r, b, i)
            let (stand, farbe) = uebersichtszeile(r, b, i)
            let aussage = stand.isEmpty ? t("bestaetigt") : stand
            let rechts = text((fest ? "✓ " : "") + aussage + (fest ? "" : "  ›"), 1.0, farbe, true)
            rechts.textAlignment = .right
            let zeile = Zeile([.init(v: text(name(tz), 1.0, s.tinte), breite: .teil(1)), .init(v: rechts, breite: .wunsch, links: s.e(0.5))])
            zeile.rand = UIEdgeInsets(top: s.e(0.7), left: s.e(0.9), bottom: s.e(0.7), right: s.e(0.9))
            if i > 0 {
                let l = UIView()
                l.backgroundColor = s.linie
                tafel.dazu(Zeile([.init(v: l, breite: .teil(1), hoch: 1)]))
            }
            tafel.dazu(fest ? zeile : Tippzeile(zeile, "\(name(tz)), \(aussage)") { [w] in w.waehleTanz(i) })
        }
        inhalt.dazu(tafel, s.e(0.5))
        if alles && r.unterschrift {
            let neu = Taste(s, 0.7, 0.9, 2.6, t("unterschriftNeu")) { [w] in w.unterschreibe([]) }
            neu.polster = UIEdgeInsets(top: 0, left: s.e(0.8), bottom: 0, right: s.e(0.8))
            neu.faerbe(s.flaeche, s.akzent, s.akzent)
            inhalt.dazu(Zeile([
                .init(v: ueberschrift(text(t("unterschrift") + (w.wr.map { " – \($0.name)" } ?? ""), 1.1, s.tinte, true)), breite: .teil(1)),
                .init(v: neu, breite: .wunsch, links: s.e(0.5)),
            ]), s.e(0.9))
            let feld = Unterschriftsfeld(s, w.striche, hoechstens: (hoch * 0.45).rounded(.down)) { [w] in w.unterschreibe($0) }
            feld.accessibilityLabel = t("unterschrift")
            immer.append { [w] in feld.setze(w.striche) }
            let reihe = Zeile([.init(v: feld, breite: .wunsch)])
            reihe.mittig = true
            inhalt.dazu(reihe, s.e(0.4))
            leise(t("unterschriftHinweis"), false)
        }
        let senden = knopf(t("absenden"), .haupt) { [w] in w.frageAbsenden() }
        immer.append { [unowned self] in
            senden.frei(w.kannAbsenden)
            senden.beschrifte(t(alles && w.unterschriftFehlt ? "unterschriftFehlt" : "absenden"))
        }
        var teile: [Zeile.Teil] = []
        if !alles { teile.append(.init(v: knopf(t("zurWertung"), .normal) { [w] in w.zeigeWertung() }, breite: .teil(1))) }
        teile.append(.init(v: senden, breite: .teil(1), links: teile.isEmpty ? 0 : s.e(0.5)))
        fuss.dazu(Zeile(teile))
    }
    private func uebersichtszeile(_ r: Runde, _ b: Bogen, _ i: Int) -> (String, UIColor) {
        if r.istAjs { return Regeln.maengel(r, b).first.map { (t($0), s.fehler) } ?? ("", s.gut) }
        if r.istPlaetze {
            let st = Regeln.platzStand(r, b, i)
            return st.ok ? ("", s.gut) : ((st.doppelt.map { t("platzDoppelt", $0) } + st.fehlt.map { t("platzFehlt", $0) }).joined(separator: ", "), s.fehler)
        }
        let st = Regeln.kreuzStand(r, b, i)
        return (t(Regeln.kreuzsatz(st)), st.ok ? s.gut : s.warn)
    }

    // MARK: Dialoge

    func frage(_ f: Rueckfrage) {
        dialogbau = { [unowned self] in
            let zeilen: [UIView] = f.zeilen.map { text(t($0), 1.0, s.tinte) }
            let tasten = f.nummer.map { [ziffern($0)] } ?? []
            let flach = hoch <= 480 && breit >= 560 // Handy quer: Ziffern über dem Text, damit alle zu sehen sind
            zeigeDialog(t(f.titel), flach ? tasten + zeilen : zeilen + tasten, f.knoepfe.map { k in
                Dialogknopf(text: t(k.text), art: k.art == .haupt ? .haupt : k.art == .gefahr ? .gefahr : .normal, tu: k.tu)
            })
        }
        dialogAb = ProcessInfo.processInfo.systemUptime + Self.dialogsperre
        if bau != nil { dialogbau?() }
    }

    /// Eigene Ziffern statt der Bildschirmtastatur: Sie verschiebt nichts und verdeckt keinen Knopf.
    private func ziffern(_ n: Nummernfeld) -> UIView {
        let anzeige = mitte(text(n.text, 1.6, s.tinte, true))
        anzeige.layer.masksToBounds = true
        s.faerbe(anzeige, s.flaeche, s.akzent, 0.5)
        func taste(_ x: String, _ tu: @escaping () -> Void) -> Taste {
            let k = Taste(s, 0.8, 1.35, 2.9, x) { [unowned self] in
                if ProcessInfo.processInfo.systemUptime < dialogAb { return }
                tu()
                anzeige.text = n.text
                sage(n.text)
            }
            k.faerbe(s.flaeche, s.linie, s.tinte, dick: 1)
            return k
        }
        let tasten = Raster(5, luecke: s.e(0.35))
        for z in [1, 2, 3, 4, 5, 6, 7, 8, 9, 0] { tasten.addSubview(taste("\(z)") { n.ziffer(z) }) }
        let weg = taste("⌫") { n.loesche() }
        weg.hilfe = t("loeschenHilfe")
        return Spalte([Zeile([.init(v: anzeige, breite: .teil(1), hoch: s.e(2.9)), .init(v: weg, breite: .fest(s.e(3.2)), links: s.e(0.35))]), tasten], abstand: s.e(0.35))
    }

    private func zeigeDialog(_ titel: String, _ teile: [UIView], _ knoepfe: [Dialogknopf]) {
        let neu = dialog == nil
        dialog?.removeFromSuperview()
        let leiste = Spalte(knoepfe.map { k in
            knopf(k.text, k.art) { [unowned self] in
                // Ein Doppeltipp auf den Knopf, der den Dialog öffnet, darf dort nichts auslösen.
                if ProcessInfo.processInfo.systemUptime < dialogAb { return }
                schliesse()
                k.tu()
            }
        }, abstand: s.e(0.5))
        let d = Dialogflaeche(s, ueberschrift(text(titel, 1.1, s.tinte, true)), Rolle(Spalte(teile, abstand: s.e(0.4))), leiste)
        dialog = d
        buehne.accessibilityElementsHidden = true
        addSubview(d)
        ordneAn()
        if neu { UIAccessibility.post(notification: .screenChanged, argument: d.titel) }
    }
    private func schliesse() {
        dialogbau = nil
        dialog?.removeFromSuperview()
        dialog = nil
        buehne.accessibilityElementsHidden = false
        UIAccessibility.post(notification: .screenChanged, argument: nil)
    }

    private func wahl<T: Equatable>(_ titel: String, _ jetzt: T, _ moeglich: [(T, String)], _ setze: @escaping (T) -> Void) -> [UIView] {
        let reihe = Raster(moeglich.count, luecke: s.e(0.4))
        for (x, name) in moeglich {
            let k = Taste(s, 0.6, 1.0, 2.8, name) { [unowned self] in
                let vorher = bau
                setze(x)
                zeichne()
                if bau == vorher { dialogbau?() } // sonst schon mit dem Neuaufbau erledigt
            }
            k.waehle(x == jetzt, s.papier)
            reihe.addSubview(k)
        }
        return [text(titel, 1.0, s.leise), reihe]
    }
    private func zeigeEinstellungen() {
        dialogbau = { [unowned self] in
            var teile: [UIView] = []
            teile += wahl(t("sprache"), w.sprache, [("de", "Deutsch"), ("en", "English")]) { [w] in w.sprache = $0 }
            teile += wahl(t("schrift"), e.schrift, [(1, "A"), (2, "A+"), (3, "A++")]) { [e] in e.schrift = $0 }
            teile += wahl(t("farben"), e.schema, [("auto", t("auto")), ("hell", t("hell")), ("dunkel", t("dunkel"))]) { [e] in e.schema = $0 }
            let summen = w.summen
            if !summen.isEmpty { teile.append(text(t("pruefsummen"), 1.0, s.leise)) }
            for x in summen {
                teile.append(Zeile([
                    .init(v: text("\(texte.name(w.sprache, x.turnier, x.turnierEn)) · \(texte.name(w.sprache, x.name, x.nameEn))", 1.0, s.tinte), breite: .teil(1)),
                    .init(v: text("\(x.zahl)", 1.0, s.tinte, true), breite: .wunsch, links: s.e(0.6)),
                ]))
            }
            var knoepfe = [Dialogknopf(text: t("schliessen"), art: .haupt)]
            if w.kannAbmelden {
                knoepfe.append(Dialogknopf(text: t("abmelden"), art: .gefahr) { [unowned self] in
                    frage(Rueckfrage(Satz("abmelden"), [Satz("abmeldenFrage")], [
                        .init(Satz("abmelden"), .gefahr) { [w] in w.abmelden() }, .init(Satz("abbrechen"), .haupt),
                    ]))
                })
            }
            zeigeDialog(t("einstellungen"), teile, knoepfe)
        }
        dialogAb = ProcessInfo.processInfo.systemUptime + Self.dialogsperre
        dialogbau?()
    }

    // MARK: Bausteine

    private func text(_ x: String, _ groesse: Double, _ farbe: UIColor, _ fett: Bool = false) -> UILabel {
        let l = UILabel()
        l.text = x
        l.font = fett ? .boldSystemFont(ofSize: s.e(groesse)) : .systemFont(ofSize: s.e(groesse))
        l.textColor = farbe
        l.numberOfLines = 0
        l.accessibilityLanguage = w.sprache
        return l
    }
    /// Zeittext: Nur wenn er sich ändert, wird neu angeordnet.
    private func schreibe(_ l: UILabel, _ x: String) { if l.text != x { l.text = x; verschoben = true } }
    private func einzeilig(_ l: UILabel) -> UILabel { l.numberOfLines = 1; l.lineBreakMode = .byTruncatingTail; return l }
    private func mitte(_ l: UILabel) -> UILabel { l.textAlignment = .center; return l }
    private func fest(_ l: UILabel) -> UILabel { l.font = .monospacedSystemFont(ofSize: l.font.pointSize, weight: .bold); return l }
    private func ueberschrift(_ l: UILabel) -> UILabel { l.accessibilityTraits = .header; return l }
    private func streiche(_ l: UILabel) {
        l.attributedText = NSAttributedString(string: l.text ?? "", attributes: [.strikethroughStyle: NSUnderlineStyle.single.rawValue, .font: l.font as Any, .foregroundColor: l.textColor as Any])
        l.textAlignment = .center
    }
    private func knopf(_ x: String, _ art: Art, _ tu: @escaping () -> Void) -> Taste {
        let k = Taste(s, 0.7, 1.0, 3.1, x, tu)
        k.polster = UIEdgeInsets(top: s.e(0.4), left: s.e(0.9), bottom: s.e(0.4), right: s.e(0.9))
        switch art {
        case .haupt: k.faerbe(s.akzent, s.akzent, s.aufAkzent)
        case .gefahr: k.faerbe(s.flaeche, s.fehler, s.fehler)
        case .normal: k.faerbe(s.flaeche, s.akzent, s.akzent)
        }
        return k
    }
    @discardableResult
    private func gross(_ x: String, _ mittig: Bool = true) -> UILabel {
        let l = ueberschrift(text(x, 1.35, s.tinte, true))
        if mittig { l.textAlignment = .center }
        inhalt.dazu(l, s.e(0.4))
        return l
    }
    @discardableResult
    private func leise(_ x: String, _ mittig: Bool) -> UILabel {
        let l = text(x, 1.0, s.leise)
        if mittig { l.textAlignment = .center }
        inhalt.dazu(l, s.e(0.4))
        return l
    }
    private func erledigt(_ tu: () -> Void) { inhalt.dazu(Spalte(), s.e(1.2)); tu() }
    private func meldung(_ x: Satz, _ art: String) {
        let fehler = art == "fehler"
        inhalt.dazu(kasten(text(t(x), 1.0, fehler ? s.fehler : s.tinte, fehler), fehler: fehler), s.e(0.4))
        ansagen.append(t(x))
    }
    private func kasten(_ l: UILabel, fehler: Bool) -> Spalte {
        let k = Spalte([l])
        k.rand = UIEdgeInsets(top: s.e(0.6), left: s.e(0.9), bottom: s.e(0.6), right: s.e(0.9))
        s.faerbe(k, fehler ? s.fehlerFlaeche : s.warnFlaeche, fehler ? s.fehler : s.warn, 0.6, 1)
        return k
    }
}

/// Dialog über der Maske; darunter geht nichts. Nie höher als der Schirm: Der Text rollt, die Knöpfe bleiben stehen.
private final class Dialogflaeche: UIView {
    let titel: UILabel
    var platz = CGRect.zero
    private let s: Stil
    private let text: Rolle
    private let leiste: Spalte
    private let kasten = UIView()

    init(_ s: Stil, _ titel: UILabel, _ text: Rolle, _ leiste: Spalte) {
        self.s = s
        self.titel = titel
        self.text = text
        self.leiste = leiste
        super.init(frame: .zero)
        backgroundColor = UIColor(red: 10 / 255, green: 14 / 255, blue: 20 / 255, alpha: 0.55)
        accessibilityViewIsModal = true
        s.faerbe(kasten, s.flaeche, .clear, 1)
        addSubview(kasten)
        for v in [titel, text, leiste] { kasten.addSubview(v) }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    override func layoutSubviews() {
        super.layoutSubviews()
        let p = platz.insetBy(dx: s.e(0.8), dy: s.e(0.8))
        let quer = platz.height <= 480 && platz.width >= 560 // Handy quer: Knöpfe rechts daneben, aber gestapelt
        let rx = s.e(1.1), ry = s.e(quer ? 0.8 : 1.1)
        let b = min(p.width, s.e(quer ? 44 : 30)), innen = b - 2 * rx
        let links = quer ? ((innen - s.e(1)) / 1.72).rounded(.down) : innen
        let rechts = quer ? innen - s.e(1) - links : innen
        let ht = titel.hoehe(bei: links) + s.e(0.5), hl = leiste.hoehe(bei: rechts)
        let darunter = quer ? 0 : s.e(1) + hl
        let hx = max(0, min(text.hoehe(bei: links), p.height - 2 * ry - ht - darunter))
        let h = min(p.height, 2 * ry + max(quer ? hl : 0, ht + hx + darunter))
        // Mittig nur bei genug Höhe: sonst läge „Trotzdem absenden“ über der Fußleiste.
        let y = platz.width >= 700 && platz.height >= 700 ? p.midY - h / 2 : p.maxY - h
        kasten.frame = CGRect(x: (p.midX - b / 2).rounded(.down), y: y.rounded(.down), width: b, height: h)
        let oben = quer ? h - ry - ht - hx : ry
        titel.frame = CGRect(x: rx, y: oben, width: links, height: ht - s.e(0.5))
        text.frame = CGRect(x: rx, y: oben + ht, width: links, height: hx)
        leiste.frame = CGRect(x: quer ? rx + links + s.e(1) : rx, y: h - ry - hl, width: rechts, height: hl)
    }
}
