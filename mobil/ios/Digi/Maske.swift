import UIKit

/// Oberfläche der Wertung. Sie entscheidet nichts: Was zu sehen ist, sagt `Wertung.ansicht`, jeder Tipp geht an die Wertung.
/// Aufgebaut wird nur neu, wenn sich der Aufbau ändert; sonst bringt `immer` die vorhandenen Teile auf den Stand.
/// Gegenstück: mobil/android/…/Maske.kt.
final class Maske: UIView {
    private typealias Art = Knopf.Art
    private struct Dialogknopf { let text: String; let art: Art; var tu: () -> Void = {} }
    private struct Zaehler { let text: String; let farbe: UIColor; var klein = "" }
    private static let dialogsperre = 0.5

    private let w: Wertung
    private let texte: Texte
    private let e: Einstellungen
    private let saal: Buehne
    var erbitteKamera: (@escaping (Bool) -> Void) -> Void
    var neueKamera: (@escaping (String) -> Void, @escaping () -> Void) -> UIView = { Kamera($0, $1) } // beides im Test ersetzbar: Der Simulator hat keine Kamera
    private var glas: Glas?                            // Tafel im Saal, wenn es nichts einzugeben gibt
    private var s = Stil(dunkel: false, em: 18)
    private let ebene = UIView()
    private var kopfleiste = UIView()
    private var kopf = UIView()
    private var inhalt = Spalte()
    private var rolle: Rolle?
    private var flaeche: UIView?                       // absolute Wertung: füllt den Platz zwischen Inhalt und Fuß
    private var fussleiste = UIView()
    private var fuss = Spalte()
    private var bau: String?
    private var stelle = ""                            // was gerade gewertet wird: Nur dann bleibt die Rollposition
    private var ansagen: [String] = []
    private var immer: [() -> Void] = []               // nach jeder Änderung
    private var zeiten: [() -> Void] = []              // mehrmals je Sekunde
    private var grund = UIColor.white
    private var verschoben = false                     // ein Zeittext hat sich geändert
    private var zeigen: UIView?                        // nach dem Anordnen in den sichtbaren Bereich rollen
    private var dialog: Dialogflaeche?
    private var dialogbau: (() -> Void)?               // baut den offenen Dialog neu, etwa nach dem Drehen
    private var dialogAb = 0.0
    private var ticker: Timer?

    init(_ w: Wertung, _ texte: Texte, _ e: Einstellungen, _ saal: Buehne, _ erbitteKamera: @escaping (@escaping (Bool) -> Void) -> Void) {
        self.saal = saal
        self.erbitteKamera = erbitteKamera
        self.w = w
        self.texte = texte
        self.e = e
        super.init(frame: .zero)
        addSubview(ebene)
        addGestureRecognizer(finger)
        finger.los = { [weak self] in if let self, self.nachholen { self.zeichne() } }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private func t(_ x: Satz) -> String { texte.text(w.sprache, x) }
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
    let finger = Fingerwache()
    private var nachholen = false // so lange aufgeschobener Umbau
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
    /// R2-WT-1: Die Maske ist eben gerückt: Der Tipp, der schon unterwegs war, trifft nichts.
    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
        let ziel = super.hitTest(point, with: event)
        return ziel != nil && w.tippGesperrt ? self : ziel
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
        schliesseSeite()
        ebene.subviews.forEach { $0.removeFromSuperview() }
        dialog?.removeFromSuperview()
        dialog = nil
    }

    // MARK: Aufbau

    func zeichne() {
        if breit <= 0 || hoch <= 0 { return }
        if let seite, seiteBleibt() { seite.frame = bounds; seite.setNeedsLayout(); return } // darunter wird erst wieder gebaut, wenn sie zu ist
        let r = w.gezeigteRunde
        let neu = bauplan(r)
        // Unter dem Finger nicht umbauen, sonst geht der Tipp verloren; ist inzwischen etwas anderes dran, gilt er nicht mehr.
        if neu != bau && finger.liegt && ort(r) == stelle { nachholen = true; return }
        nachholen = false
        if neu != bau { bau = neu; baue(r) }
        immer.forEach { $0() }
        zeiten.forEach { $0() }
        ordneAn()
    }
    /// Alles, was den Aufbau bestimmt, als Text.
    private func bauplan(_ r: Runde?) -> String {
        let b = r.flatMap { $0.passt && $0.bekannt ? w.bogen($0) : nil }
        var x: [Any?] = [w.ansicht, r?.freigabe, w.tanz, w.heat, w.sprache, platz, dunkel, e.schrift, schriftmass, w.warnung.map(t), w.wr?.kennung, w.wr?.name, w.veranstaltung]
        x += [r.flatMap { w.hinweis($0) }.map(t), r?.kreuzvorgabe, r?.startnummern, r?.turnier, r?.name, r?.unterschrift, r?.merkpunkte, r?.merkKreuze, r?.paarMelden, b?.fest, b?.abgesendet, b?.kurz, b?.wdsf]
        x += [w.restBisRueckkehr != nil, w.hatNaechste, w.kannZurueck, w.kannFilmZeigen, w.kannFilmHolen, w.meldung.map(t), w.pin.isEmpty]
        x += [r?.gebiete.map { "\($0.kuerzel) \($0.name) \($0.nullErlaubt)" }, r?.punkteMax, r?.folge, r?.kreuzzahlFest, r?.mehrereLetzte, r?.lift, w.liftAn]
        if r?.istPlaetze == true { x.append(b?.lifts) }
        if let r, let b, r.ajs?.skating == true {
            x += [w.geoeffnet, w.gleichSenden, Regeln.ajsAusreisser(r, b), Regeln.ajsUnklar(r, b).map { "\($0) \(w.grenzwahl($0))" }, w.ansicht == .uebersicht ? b.werte + b.werte2 : nil]
        }
        let taenze = r?.taenze.map { "\($0.name)|\($0.nameEn)|\($0.gruppen)|\($0.ausgefallen.sorted())|\($0.stand ?? -1)" } ?? []
        return (x.map { $0.map { "\($0)" } ?? "-" } + taenze).joined(separator: "\n")
    }
    /// Hier gibt es nichts einzugeben: Glastafel im Saal statt Kopf, Inhalt und Fuß.
    var aufBuehne: Bool { w.ansicht == .verbindet || w.ansicht == .warten || w.ansicht == .abgesendet }
    private var seitlich: Bool { breit > hoch && breit >= 560 }
    var dunkel: Bool { e.schema == "auto" ? traitCollection.userInterfaceStyle == .dark : e.schema == "dunkel" }

    private func ort(_ r: Runde?) -> String { "\(w.ansicht) \(r?.freigabe ?? "") \(w.tanz) \(w.heat)" }
    private func baue(_ r: Runde?) {
        let ort = self.ort(r)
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
        ebene.subviews.forEach { $0.removeFromSuperview() }
        grund = aufBuehne ? .clear : s.papier
        backgroundColor = grund
        kopfleiste = aufBuehne ? UIView() : Kopfband(s)
        kopf = baueKopf(r)
        kopfleiste.addSubview(kopf)
        inhalt = Spalte()
        if !aufBuehne { inhalt.rand = UIEdgeInsets(top: s.r(1), left: s.r(enger ? 1 : 2), bottom: s.r(3), right: s.r(enger ? 1 : 2)) }
        fussleiste = UIView()
        fussleiste.backgroundColor = s.leiste
        fuss = Spalte()
        fussleiste.addSubview(fuss)
        let neu = Rolle(inhalt)
        neu.breitest = s.e(56)
        rolle = neu
        flaeche = nil
        glas = nil
        if aufBuehne {
            let tafel = Glas(s)
            tafel.addSubview(neu)
            glas = tafel
            stelleSaal(r)
        } else { saal.leere() }
        for v in [glas ?? neu, kopfleiste, fussleiste] { ebene.addSubview(v) }

        let vorher = ansagen
        ansagen = []
        if let x = w.warnung { meldung(x, x.schluessel == "ohneVerbindung" ? "warn" : "fehler") }
        if let x = r.flatMap({ w.hinweis($0) }) { meldung(x, "warn") }
        switch w.ansicht {
        case .verbindet: gross(t(w.meldung ?? Satz("verbinde"))); inhalt.dazu(Laufstreifen(s), s.r(2))
        case .anmeldung: anmeldung()
        case .verdraengt:
            meldung(Satz("verdraengt"), "warn")
            inhalt.dazu(knopf(t("neuAnmelden"), .haupt) { [w] in w.neuAnmelden() }, s.e(0.6))
            filmknopf()
        case .version: if let x = w.versionstext { meldung(x, "fehler") }
        case .warten: gross(t("warten")); leise(t("wartenHinweis")); ausgang()
        case .geaendert: ausgang() // der Hinweis steht schon da
        case .unbekannt: meldung(Satz("rundeUnbekannt"), "fehler")
        case .start: if let r { start(r) }
        case .punkte: if let r { punkte(r) }
        case .kreuze: if let r { angaben(r, w.tanz); punktzeile(r); kreuze(r) }
        case .plaetze: if let r { angaben(r, w.tanz); punktzeile(r); plaetze(r) }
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

    private func stelleSaal(_ r: Runde?) {
        let figur: Figur = w.ansicht != .abgesendet ? .paar : r.map { w.bogen($0).abgesendet } == true ? .haken : .keine
        let quer = seitlich
        // Beim Senden sucht das Licht, bis der Turnierrechner den Empfang bestätigt.
        zeiten.append { [unowned self] in
            let wartet = figur == .keine || w.ansicht == .verbindet
            saal.zeige(s, w.verbindung == .aus && figur != .haken ? .aus : wartet ? .kalt : .warm, figur, quer: quer)
        }
    }
    /// Unten, quer rechts; was darüber zu sehen ist, malt die Bühne.
    private func ordneTafel(_ glas: Glas, _ p: CGRect, _ oben: CGFloat) {
        let polster = s.r(breit < 360 ? 2 : 3), rand: CGFloat = breit < 360 ? 8 : 16
        let links = seitlich ? p.midX : p.minX
        let b = min(480, p.maxX - links - 2 * rand)
        let raum = p.maxY - rand - oben
        let h = min(raum, inhalt.hoehe(bei: b - 2 * polster) + 2 * polster)
        glas.frame = CGRect(x: ((links + p.maxX - b) / 2).rounded(), y: (p.maxY - rand - (seitlich ? (raum + h) / 2 : h)).rounded(), width: b, height: h)
        rolle?.frame = glas.bounds.insetBy(dx: polster, dy: polster)
        saal.grenze = seitlich ? .greatestFiniteMagnitude : glas.frame.minY
    }

    private func ordneAn() {
        let p = platz
        ebene.frame = bounds
        // Die Leisten reichen unter Kamera und Startbalken bis an den Rand, ihr Inhalt nicht.
        let rk = s.r(2), hr = s.r(quer ? 0.5 : 1)
        let innen = p.width - 2 * rk
        let hk = kopf.hoehe(bei: innen) + 2 * hr
        kopfleiste.frame = CGRect(x: 0, y: 0, width: bounds.width, height: p.minY + hk)
        kopf.frame = CGRect(x: p.minX + rk, y: p.minY + hr, width: innen, height: hk - 2 * hr)
        let bf = min(p.width, s.e(56))
        let hf = fuss.istLeer ? 0 : fuss.hoehe(bei: bf)
        fussleiste.isHidden = fuss.istLeer
        fussleiste.frame = CGRect(x: 0, y: p.maxY - hf, width: bounds.width, height: bounds.maxY - p.maxY + hf)
        fuss.frame = CGRect(x: p.minX + ((p.width - bf) / 2).rounded(.down), y: 0, width: bf, height: hf)
        let unten = fuss.istLeer ? bounds.maxY : p.maxY - hf - 1
        let oben = p.minY + hk + 1
        if let glas { ordneTafel(glas, p, oben) } else if let flaeche { // Tablet quer: `flaeche` enthält alles
            let b = inhalt.superview === ebene ? min(p.width, s.e(56)) : p.width
            let x = p.minX + ((p.width - b) / 2).rounded(.down), hi = inhalt.superview === ebene ? inhalt.hoehe(bei: b) : s.e(0.5)
            if inhalt.superview === ebene { inhalt.frame = CGRect(x: x, y: oben, width: b, height: hi) }
            let rand = s.e(enger ? 0.5 : 0.8)
            flaeche.frame = CGRect(x: x + rand, y: oben + hi, width: b - 2 * rand, height: max(0, (fuss.istLeer ? p.maxY : unten) - oben - hi - s.e(0.4)))
        } else { rolle?.frame = CGRect(x: p.minX, y: oben, width: p.width, height: max(0, unten - oben)) }
        ebene.backgroundColor = grund
        strich.backgroundColor = s.haar
        strich.isHidden = fuss.istLeer
        strich.frame = CGRect(x: 0, y: unten, width: bounds.width, height: 1)
        if strich.superview !== ebene { ebene.addSubview(strich) }
        ebene.ordneNeu()
        ebene.layoutIfNeeded()
        if let z = zeigen { // das gewählte Feld darf nicht verdeckt sein
            zeigen = nil
            var v = z.superview
            while let x = v {
                if let rolle = x as? UIScrollView { rolle.scrollRectToVisible(z.convert(z.bounds, to: rolle), animated: !UIAccessibility.isReduceMotionEnabled) }
                v = x.superview
            }
        }
        if let d = dialog { d.frame = bounds; d.platz = p; d.ordneNeu(); d.layoutIfNeeded() }
    }
    private let strich = UIView() // über dem Fuß
    private func sage(_ x: String) {
        UIAccessibility.post(notification: .announcement, argument: NSAttributedString(string: x, attributes: [.accessibilitySpeechQueueAnnouncement: true]))
    }

    /// Turnier und Runde, darunter der Tanz, rechts groß der Buchstabe des Wertungsrichters: Er öffnet die Anzeige.
    private func baueKopf(_ r: Runde?) -> UIView {
        let turnier = einzeilig(text(r.map { texte.name(w.sprache, $0.turnier, $0.turnierEn) } ?? "", Grad.klein, s.aufKopf))
        let runde = einzeilig(text(r.map { texte.name(w.sprache, $0.name, $0.nameEn) } ?? "", Grad.klein, s.aufKopf))
        let titel = ueberschrift(einzeilig(text(kopftitel(r), quer ? 1.1 : Grad.gross, s.aufKopf, true)))
        titel.adjustsFontSizeToFitWidth = true
        titel.minimumScaleFactor = 0.7
        let wer = einzeilig(text(w.wr?.name ?? "", Grad.klein, s.aufKopfLeise))
        let stand = einzeilig(text("", Grad.klein, aufBuehne ? s.tinte : s.aufKopf))
        var zuletzt = ""
        zeiten.append { [unowned self] in
            let aus = w.verbindung == .aus
            stand.textColor = aufBuehne ? aus ? s.warn : s.tinte : aus ? s.aufKopfWarn : s.aufKopf
            let neu = t(w.verbindungstext)
            if neu != zuletzt {
                zuletzt = neu
                stand.attributedText = mitHaken(neu, stand)
                stand.accessibilityLabel = neu
                verschoben = true
            }
        }
        let kennung = w.wr?.kennung ?? ""
        let wr = Knopf(s, .normal, hoch: quer ? 2.4 : 3.2, kennung.isEmpty ? "Aa" : "") { [unowned self] in zeigeEinstellungen() }
        if !kennung.isEmpty { wr.beschrifte(kennung, klein: "Aa", groesse: quer ? 1.3 : Grad.gross) }
        wr.configuration?.baseForegroundColor = aufBuehne ? s.tinte : s.aufKopf
        wr.configuration?.background.strokeColor = aufBuehne ? s.glasrand : s.aufKopf.withAlphaComponent(0.45)
        if aufBuehne { wr.configuration?.background.backgroundColor = s.glas }
        wr.accessibilityLabel = [kennung, t("einstellungen")].filter { !$0.isEmpty }.joined(separator: ", ")
        // Üben darf jederzeit aufhören, werten nicht.
        var rechts: [Zeile.Teil] = []
        if w.training {
            let k = Knopf(s, .normal, hoch: quer ? 2.4 : 3.2, "✕") { [w] in w.trainingBeenden() }
            k.configuration?.baseForegroundColor = wr.configuration?.baseForegroundColor
            k.configuration?.background.strokeColor = wr.configuration?.background.strokeColor
            if aufBuehne { k.configuration?.background.backgroundColor = s.glas }
            k.accessibilityLabel = t("trainingBeenden")
            rechts.append(.init(v: k, breite: .fest(s.e(quer ? 3.2 : 3)), links: s.e(0.7)))
        }
        rechts.append(.init(v: wr, breite: .fest(s.e(quer ? 3.8 : 3.4)), links: s.e(0.7)))
        if aufBuehne { return Zeile([Zeile.Teil(v: stand, breite: .teil(1))] + rechts) }
        if quer {
            let links: [Zeile.Teil] = [.init(v: turnier, breite: .teil(1)), .init(v: runde, breite: .wunsch, links: s.e(0.7)), .init(v: titel, breite: .wunsch, links: s.e(1.2)),
                                       .init(v: wer, breite: .wunsch, links: s.e(1.2)), .init(v: stand, breite: .wunsch, links: s.e(0.7))]
            return Zeile(links + rechts)
        }
        // Zuerst die Breite der Runde und des Standes, Turnier und Name werden gekürzt.
        let oben = Zeile([.init(v: turnier, breite: .teil(1)), .init(v: runde, breite: .wunsch, links: s.e(0.7))])
        let unten = Zeile([.init(v: wer, breite: .teil(1)), .init(v: stand, breite: .wunsch, links: s.e(0.7))])
        return Zeile([Zeile.Teil(v: Spalte((r == nil ? [] : [oben]) + [titel, unten]), breite: .teil(1))] + rechts)
    }
    private func kopftitel(_ r: Runde?) -> String {
        if w.ansicht == .start { return t("zumStart") }
        if w.ansicht == .uebersicht { return t("abschluss") }
        guard let r, r.passt, r.bekannt else { return w.veranstaltung }
        if w.ansicht == .abgesendet && !r.istAjs { return " " }
        return name(r.taenze[r.istAjs ? 0 : w.tanz])
    }

    // MARK: Anmeldung, Quittung

    /// Nur wenn die Sitzung endet, während hier noch Ungesendetes liegt; sonst fragt die Startseite nach der PIN.
    private func anmeldung() {
        gross(t("pinTitel"))
        leise(t("pinHinweis"))
        meldung(Satz("pinOffen"), "warn")
        let stellen = (0..<6).map { _ in mitte(text("", Grad.gross, s.tinte, true)) }
        let reihe = Zeile(stellen.map { .init(v: $0, breite: .fest(s.e(2.6)), links: s.e(0.4), hoch: s.e(3.2)) })
        reihe.mittig = true
        inhalt.dazu(reihe, s.e(0.6))
        immer.append { [unowned self] in
            for (i, v) in stellen.enumerated() {
                let voll = i < w.pin.count
                v.text = voll ? "•" : ""
                v.layer.masksToBounds = true
                s.faerbe(v, s.papier, voll ? s.aktion : s.linie, 0.44, 2)
            }
        }
        if let m = w.meldung { meldung(m, "fehler") }
        let tasten = Raster(3, luecke: s.e(0.4))
        func taste(_ x: String, _ hilfe: String? = nil, _ tu: @escaping () -> Void) {
            let k = Taste(s, 0.44, 1.6, 3.4, x, tu)
            k.hilfe = hilfe
            k.faerbe(s.band, .clear, s.tinte)
            tasten.addSubview(k)
        }
        for z in 1...9 { taste("\(z)") { [w] in w.ziffer(z) } }
        tasten.addSubview(UIView())
        taste("0") { [w] in w.ziffer(0) }
        taste("⌫", t("loeschenHilfe")) { [w] in w.loescheZiffer(alle: false) }
        inhalt.dazu(tasten, s.e(0.6))
    }

    /// Liste mit Haarlinien.
    private func tafel() -> Tafel { Tafel(s) }
    private func listenzeile(_ links: UIView, _ rechts: UILabel, _ tu: (() -> Void)?) -> UIView {
        rechts.textAlignment = .right
        let pfeil = UIImageView(image: UIImage(systemName: "chevron.right", withConfiguration: UIImage.SymbolConfiguration(pointSize: s.e(0.8), weight: .semibold)))
        pfeil.tintColor = s.linie
        pfeil.contentMode = .right
        pfeil.isHidden = tu == nil
        let zeile = Zeile([.init(v: links, breite: .teil(1)), .init(v: rechts, breite: .wunsch, links: s.e(0.5)), .init(v: pfeil, breite: .fest(s.e(1)), links: s.e(0.2), hoch: s.e(1))])
        zeile.rand = UIEdgeInsets(top: s.e(0.55), left: 0, bottom: s.e(0.55), right: 0)
        zeile.mindesthoehe = s.e(2.8)
        return tu.map { Tippzeile(zeile, "", $0) } ?? zeile
    }

    private func abgesendet(_ r: Runde) {
        let b = w.bogen(r)
        let titel = gross(b.abgesendet ? t("gesendet") : " ")
        inhalt.dazu(text("\(texte.name(w.sprache, r.turnier, r.turnierEn)), \(texte.name(w.sprache, r.name, r.nameEn))", Grad.text, s.tinte, true), s.r(1))
        if let wr = w.wr { inhalt.dazu(text([wr.kennung, wr.name].filter { !$0.isEmpty }.joined(separator: ", "), Grad.text, s.leise)) }
        if !b.abgesendet {
            let hinweis = text("", Grad.text, s.tinte)
            inhalt.dazu(hinweis, s.r(1))
            inhalt.dazu(Laufstreifen(s), s.r(2))
            let film = filmknopf()
            // Kurz nach dem Tipp ist das normal; erst ohne Verbindung oder bei einem Fehler wird es zur Warnung.
            zeiten.append { [unowned self] in
                let fehler = w.wartetext.schluessel != "ausstehend"
                let aus = fehler || w.verbindung == .aus
                schreibe(titel, t(aus ? Satz("nochNichtUebertragen") : w.wartetext))
                titel.textColor = aus ? s.warn : s.tinte
                schreibe(hinweis, fehler ? t(w.wartetext) : aus ? t("nochNichtUebertragenHinweis") : "")
                hinweis.isHidden = hinweis.text?.isEmpty != false
                if let film, film.isHidden == aus { film.isHidden = !aus; verschoben = true }
            }
        }
        let summe = w.summe(r)
        if summe != nil || b.abgesendet {
            let daten = Angabenraster(s, eng: breit < 360)
            if let summe { daten.angabe(t("pruefsumme"), "\(summe)") }
            if b.abgesendet { daten.angabe(t("korrekturWann"), t("nurNachFreigabe")) }
            inhalt.dazu(daten, s.r(2))
        }
        if let summe, let anders = b.wdsf, anders >= 0, anders != summe { meldung(Satz("pruefsummeAnders", anders), "fehler") }
        if b.abgesendet && !b.kurz.isEmpty {
            let l = text(t(Satz("vergleich", .wort(b.kurz))), Grad.klein, s.tinte)
            l.font = .monospacedSystemFont(ofSize: l.font.pointSize, weight: .regular)
            inhalt.dazu(l, s.r(1))
        }
        if w.restBisRueckkehr != nil {
            inhalt.dazu(knopf(t("fertig"), .haupt) { [w] in w.kehreZurueck() }, s.r(2))
            let rest = text("", Grad.klein, s.leise)
            inhalt.dazu(rest, s.r(1))
            zeiten.append { [unowned self] in if let n = w.restBisRueckkehr { schreibe(rest, t(w.training ? "zurueckInTraining" : "zurueckIn", n)) } }
        } else if w.hatNaechste { inhalt.dazu(knopf(t("naechste"), .haupt) { [w] in w.naechsteRunde() }, s.r(2)) }
        else if b.abgesendet { leise(t("wartenHinweis")); ausgang() }
    }
    private func ausgang() {
        if w.kannZurueck { inhalt.dazu(knopf(t("zurStartseite"), .normal) { [w] in w.geheZurueck() }, s.r(2)) }
    }

    @discardableResult
    private func filmknopf() -> UIView? {
        if !w.kannFilmZeigen { return nil }
        let k = knopf(t("filmZeigen"), .normal) { [unowned self] in zeigeFilm() }
        inhalt.dazu(k, s.r(2))
        return k
    }

    // MARK: Startseite der Runde

    /// Was zu werten ist, für wen, und die Tänze mit ihrem Stand.
    private func start(_ r: Runde) {
        gross(texte.name(w.sprache, r.turnier, r.turnierEn))
        inhalt.dazu(text(texte.name(w.sprache, r.name, r.nameEn), Grad.text, s.tinte, true))
        let n = r.startnummern.count, gruppen = Regeln.heats(r, 0).count
        let paare = r.starter.isEmpty ? gruppen > 1 ? t("paareInGruppen", n, gruppen) : t("paare", n) : t(Satz("starter", .zahl(n), .wort(texte.name(w.sprache, r.starter, r.starterEn))))
        inhalt.dazu(text(paare, Grad.text, s.tinte), s.e(0.4))
        if r.istPlaetze { inhalt.dazu(text(t("plaetzeBis", Regeln.platzStand(r, w.bogen(r), 0).n), Grad.text, s.tinte)) }
        else if r.kreuzvorgabe > 0 { inhalt.dazu(text(t("kreuzeOhneVorgabe", r.kreuzvorgabe), Grad.text, s.tinte)) }
        if let wr = w.wr {
            let kennung = mitte(text(wr.kennung, 1.9, s.tinte, true))
            s.faerbe(kennung, s.papier, s.linie, 0.44)
            kennung.layer.masksToBounds = true
            inhalt.dazu(Zeile([.init(v: kennung, breite: .fest(s.e(3.4)), hoch: s.e(3)), .init(v: text(wr.name, Grad.text, s.tinte, true), breite: .teil(1), links: s.e(0.8))]), s.e(0.8))
        }
        inhalt.dazu(tanzliste(r), s.e(0.8))
        if r.taenze.count > 1 { leise(t("uebersichtHinweis")) }
        inhalt.dazu(auswahlleiste(w.sprache, [("de", "Deutsch"), ("en", "English")]) { [w] in w.sprache = $0 }, s.e(0.9))
        if w.kannFilmHolen { inhalt.dazu(knopf(t("filmHolen"), .schlicht) { [unowned self] in holeFilm() }, s.e(0.6)) }
        fussknoepfe(nil, knopf(name(r.taenze[w.tanz]), .haupt, "chevron.right") { [w] in w.waehleTanz(w.tanz) })
    }

    /// Die Tänze mit ihrem Stand; offene lassen sich antippen.
    private func tanzliste(_ r: Runde) -> UIView {
        let b = w.bogen(r)
        let liste = tafel()
        for (i, tz) in r.taenze.enumerated() {
            let fest = r.istAjs ? Regeln.allesBestaetigt(r, b) : Regeln.istFest(r, b, i)
            let (stand, farbe) = tanzstand(r, b, i, fest)
            let lifts = b.liftsIn(i).map(String.init).joined(separator: ", ")
            var aussage = stand.isEmpty ? t(fest ? "bestaetigt" : "plaetzeVoll") : stand
            if !lifts.isEmpty { aussage += "\n" + t(Satz("liftBei", .wort(lifts))) }
            let zeile = listenzeile(text(name(tz), Grad.text, s.tinte), text((fest && farbe == s.gut ? "✓ " : "") + aussage, Grad.text, farbe), fest ? nil : { [w] in w.waehleTanz(i) })
            if !fest { zeile.accessibilityLabel = "\(name(tz)), \(aussage)" }
            liste.dazu(zeile)
        }
        return liste
    }
    private func tanzstand(_ r: Runde, _ b: Bogen, _ i: Int, _ fest: Bool) -> (String, UIColor) {
        if r.istAjs { return Regeln.maengel(r, b).first.map { (t($0), s.fehler) } ?? ("", s.gut) }
        if r.istPlaetze {
            let st = Regeln.platzStand(r, b, i)
            if st.letzte > 0 && !fest { return (t(st.aussage), s.warn) }
            return st.ok ? ("", s.gut) : st.vergeben > 0 ? (t(st.aussage), s.fehler) : (t("offen"), s.leise)
        }
        let st = Regeln.kreuzStand(r, b, i)
        return (st.n == 0 && !fest ? t("offen") : t(Regeln.kreuzsatz(st)), st.ok ? s.gut : st.n > 0 ? s.warn : s.leise)
    }

    // MARK: Kreuze und Plätze

    /// Zahl der Paare und wie viele weiterkommen (WDSF 7.16), bei AJS davor der Heat.
    private func angabentext(_ r: Runde, _ i: Int, _ heat: String? = nil, _ gruppe: [Int]? = nil) -> UILabel {
        let n = (gruppe ?? r.startnummern).filter { !r.taenze[i].ausgefallen.contains($0) }.count
        var teile = heat.map { [$0] } ?? []
        teile.append(r.starter.isEmpty ? t("paare", n) : t(Satz("starter", .zahl(n), .wort(texte.name(w.sprache, r.starter, r.starterEn)))))
        if r.taenze[i].solo { teile.append(t("soloTanz")) }
        if r.kreuzvorgabe > 0 { teile.append(t("weiterkommen", r.kreuzvorgabe)) }
        return text(teile.joined(separator: ", "), Grad.text, s.leise)
    }
    private func angaben(_ r: Runde, _ i: Int, _ heat: String? = nil, _ gruppe: [Int]? = nil) { inhalt.dazu(angabentext(r, i, heat, gruppe)) }
    private func band(_ links: String, _ rechts: String) -> UIView {
        let z = Zeile([.init(v: ueberschrift(text(links, Grad.text, s.tinte, true)), breite: .teil(1)), .init(v: einzeilig(text(rechts, Grad.klein, s.leise)), breite: .wunsch, links: s.e(0.6))])
        z.rand = UIEdgeInsets(top: s.e(0.35), left: 0, bottom: s.e(0.35), right: 0)
        return z
    }
    /// Feld im Raster: eckig, mit dünner Linie, die es mit den Nachbarn teilt.
    private func feld(_ groesse: Double, _ hoehe: Double, _ x: String = "", _ tu: @escaping () -> Void) -> Taste {
        let k = Taste(s, 0, groesse, hoehe, x, tu)
        k.polster = UIEdgeInsets(top: 0, left: 2, bottom: 0, right: 2)
        return k
    }
    private func merktaste(_ r: Runde, _ nr: Int, _ hoehe: Double, _ rand: UIColor) -> Taste {
        let k = feld(1, hoehe) { [w] in w.merke(nr) }
        let kreise = Kreise(0, radius: (s.em * 0.34).rounded(), farbe: s.tinte)
        k.kreise = kreise
        k.faerbe(s.papier, rand, s.tinte)
        immer.append { [unowned self] in
            kreise.n = w.bogen(r).merkpunkte(w.tanz, nr)
            k.hilfe = t("merkpunktTaste", nr, kreise.n)
        }
        return k
    }

    /// Formation: zurück zu den Punkten; darüber, wer punktgleich ist, solange Kreuze oder Plätze fehlen.
    private func punktzeile(_ r: Runde) {
        if r.gebiete.isEmpty { return }
        let gleich = text("", Grad.text, s.tinte)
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

    private func nummerntext(_ r: Runde, _ nr: Int) -> String {
        t("nr", nr) + (r.gebiete.isEmpty ? "" : ", " + t(Satz("punkteSumme", .wort(punktsumme(r, nr)))))
    }

    /// Je Gruppe ein Band, darunter die Felder: oben die Nummer (Kreuz), unten die Merkpunkte. WDSF 7.9: je Heat eine eigene Seite.
    private func kreuze(_ r: Runde) {
        let i = w.tanz
        let alle = Regeln.heats(r, i), seiten = Regeln.seiten(r, i)
        let aus = r.taenze[i].ausgefallen
        let gross = weit && !quer
        func an(_ nr: Int) -> Bool { w.bogen(r).werte[i][r.spalte(nr)] == 1 }
        // Direkt zu jeder Gruppe, wenn jede ihre eigene Seite hat. Bei zweien genügen die Knöpfe im Fuß.
        if seiten > 2 {
            let leiste = Raster(0, mindest: s.e(2.8), luecke: s.e(0.3))
            for n in 0..<seiten {
                let k = Taste(s, 0.44, 1.05, 2.8, "\(n + 1)") { [w] in w.waehleHeat(n) }
                k.hilfe = t("gruppe", n + 1)
                k.waehle(n == w.heat)
                leiste.addSubview(k)
            }
            inhalt.dazu(leiste, s.e(0.5))
        }
        let warnung = text("", Grad.text, s.tinte)
        let hinweis = kasten(warnung, fehler: false)
        hinweis.isHidden = true
        immer.append { [unowned self] in
            let neu = Regeln.kreuzhinweise(r, w.bogen(r), i).map { t($0) }.joined(separator: "\n")
            if !neu.isEmpty && warnung.text != neu { sage(neu) }
            schreibe(warnung, neu)
            hinweis.isHidden = neu.isEmpty
        }
        inhalt.dazu(hinweis, s.e(0.4))
        for (n, gruppe) in alle.enumerated() where seiten == 1 || n == w.heat {
            if alle.count > 1 { inhalt.dazu(band(t("heatVon", n + 1, alle.count), t("paare", gruppe.filter { !aus.contains($0) }.count)), s.e(n > 0 && seiten == 1 ? 0.9 : 0.5)) }
            let raster = Raster(0, mindest: nummernbreite(r, text("", gross ? 2 : Grad.gross, s.tinte, true), gross ? 6 : r.startnummern.count <= 24 ? 4.4 : 3.4), luecke: -1) // große Felder, solange es nicht ums Rollen geht
            for nr in gruppe {
                let fehlt = aus.contains(nr)
                let k = feld(gross ? 2 : Grad.gross, gross ? 4.9 : 3.4, "\(nr)") { [w] in w.kreuz(nr) }
                k.eckzeichen = "✕"
                if fehlt { streiche(k.schrift); k.hilfe = "\(nr), \(t("ausgefallen"))" }
                immer.append { [unowned self] in
                    if !fehlt && !r.gebiete.isEmpty { k.hilfe = nummerntext(r, nr) }
                    if r.lift && !fehlt {
                        let lift = w.bogen(r).liftsIn(i).contains(nr)
                        k.beschrifte("\(nr)", klein: lift ? t("lift") : "")
                        k.hilfe = lift ? t("liftTaste", nr) : nil
                    }
                    k.waehle(an(nr))
                    k.frei(!fehlt || an(nr)) // ein schon gesetztes Kreuz darf weg und neu vergeben werden
                }
                let kachel = Spalte([k])
                kachel.streckt = true
                if !fehlt && !r.gebiete.isEmpty {
                    let summe = mitte(text("", Grad.text, s.tinte, true))
                    summe.isAccessibilityElement = false
                    s.faerbe(summe, s.papier, s.linie)
                    immer.append { [unowned self] in schreibe(summe, punktsumme(r, nr)) }
                    kachel.dazu(Zeile([.init(v: summe, breite: .teil(1), hoch: s.e(1.7))]), -1)
                }
                if !fehlt && r.merkpunkte { kachel.dazu(merktaste(r, nr, gross ? 3 : 2.5, s.linie), -1) }
                raster.addSubview(kachel)
            }
            inhalt.dazu(raster, alle.count > 1 ? 0 : s.e(0.5)) // ohne Band braucht das Raster Abstand nach oben
        }
        if r.merkpunkte { leise(t(r.merkKreuze ? "merkpunkteKreuze" : "merkpunkte")) }
        if r.paarMelden { inhalt.dazu(Zeile([.init(v: knopf(t("paarFehlt"), .normal) { [w] in w.paarFehlt() }, breite: .wunsch)]), s.e(0.6)) }
        navigation(r, zaehlleiste(r, i), seiten)
    }

    /// Groß, wie viele gesetzt sind, rechts was fehlt; darunter, wie viele vorgemerkt sind (noch ohne Kreuz). Mit `merkKreuze` kreuzt ein Tipp darauf sie an.
    private func zaehlleiste(_ r: Runde, _ i: Int) -> UIView {
        func stand() -> Kreuzstand { Regeln.kreuzStand(r, w.bogen(r), i) }
        let v = r.kreuzvorgabe
        let gesetzt = text("", Grad.text, s.tinte), fehlt = einzeilig(text("", Grad.text, s.tinte, true))
        let kopf = Zeile([.init(v: gesetzt, breite: .teil(1)), .init(v: fehlt, breite: .wunsch, links: s.r(1))])
        let leiste = Spalte([kopf])
        if r.merkpunkte {
            var teile: [Zeile.Teil] = []
            for m in 1...Bogen.merkMax {
                if r.merkKreuze {
                    let k = Taste(s, 0.44, 1.05, 2.5) { [w] in w.merkKreuze(m) }
                    k.kreise = Kreise(m, radius: (s.em * 0.25).rounded(), farbe: s.tinte)
                    k.polster = UIEdgeInsets(top: 0, left: s.e(Taste.kreisbreite), bottom: 0, right: s.e(0.4))
                    k.faerbe(s.papier, s.linie, s.tinte)
                    immer.append { [unowned self] in
                        let n = Regeln.vorgemerkt(r, w.bogen(r), i, m).count
                        k.beschrifte("\(n)")
                        k.hilfe = t("merkKreuzeTaste", m, n)
                        k.frei(n > 0)
                    }
                    teile.append(.init(v: k, breite: .teil(1), links: m == 1 ? 0 : s.r(1)))
                    continue
                }
                let zahl = text("", Grad.klein, s.tinte, true)
                immer.append { [unowned self] in
                    schreibe(zahl, "\(Regeln.vorgemerkt(r, w.bogen(r), i, m).count)")
                }
                teile.append(.init(v: Kreise(m, radius: (s.em * 0.25).rounded(), farbe: s.tinte), breite: .fest(s.e(2.1)), links: m == 1 ? 0 : s.r(2)))
                teile.append(.init(v: zahl, breite: .wunsch, links: s.r(0.5)))
            }
            leiste.dazu(Zeile(teile), r.merkKreuze ? s.r(0.5) : 0)
        }
        leiste.rand = UIEdgeInsets(top: s.r(1), left: s.r(2), bottom: 0, right: s.r(2))
        // Als Ganzes vorgelesen: „3 von 6 Kreuzen“. Sind darunter Tasten, müssen sie einzeln erreichbar bleiben.
        let vorgelesen = r.merkKreuze ? kopf : leiste
        vorgelesen.isAccessibilityElement = true
        vorgelesen.accessibilityTraits = .updatesFrequently
        immer.append { [unowned self] in
            let st = stand()
            let x = v > 0 ? t("kreuze", st.n, st.v) : t("kreuzeOhneVorgabe", st.n)
            if gesetzt.attributedText?.string != x { // die Zahlen groß, das Wort dahinter klein
                let bis = x.last?.isNumber == true ? x.endIndex : x.lastIndex(of: " ") ?? x.endIndex
                let neu = NSMutableAttributedString(string: x, attributes: [.font: UIFont.systemFont(ofSize: s.e(Grad.text)), .foregroundColor: s.tinte])
                neu.addAttribute(.font, value: UIFont.systemFont(ofSize: s.e(quer || breit < 17 * s.em ? 1.2 : Grad.gross), weight: .bold), range: NSRange(x.startIndex..<bis, in: x))
                gesetzt.attributedText = neu
                verschoben = true
            }
            schreibe(fehlt, v <= 0 ? "" : st.ok ? "✓" : "\(abs(st.v - st.n)) \(t(st.zuViele ? "zuViel" : "zuWenig"))")
            fehlt.textColor = st.ok ? s.gut : st.zuViele ? s.fehler : st.n > 0 ? s.warn : s.leise
            let neu = t(Regeln.kreuzsatz(st))
            if vorgelesen.accessibilityLabel != nil && vorgelesen.accessibilityLabel != neu { sage(neu) }
            vorgelesen.accessibilityLabel = neu
        }
        return leiste
    }

    /// Je Paar eine Zeile. Vergebene Plätze verschwinden bei den anderen, neben dem eigenen bleibt die Zeile leer; ein Tipp auf den gewählten gibt ihn frei.
    private func plaetze(_ r: Runde) {
        let i = w.tanz
        let aus = r.taenze[i].ausgefallen
        let lifts = w.bogen(r).liftsIn(i)
        func stand() -> Platzstand { Regeln.platzStand(r, w.bogen(r), i) }
        let auswahl = stand().auswahl, letzter = stand().letzter
        let gross = weit && !quer
        inhalt.dazu(trennlinie(), s.e(0.5))
        for nr in r.startnummern.sorted() {
            let nummer = mitte(text("\(nr)", gross ? 2 : Grad.gross, s.tinte, true))
            let breite = nummernbreite(r, nummer, gross ? 5 : 3.2)
            if aus.contains(nr) {
                nummer.textColor = s.leise
                streiche(nummer)
                let zeile = Zeile([.init(v: nummer, breite: .fest(breite)), .init(v: text(t("ausgefallen"), Grad.text, s.leise), breite: .teil(1))])
                zeile.mindesthoehe = s.e(3.5)
                inhalt.dazu(zeile)
                inhalt.dazu(trennlinie())
                continue
            }
            if w.liftAn {
                let k = feld(Grad.text, 3.6, t("lift")) { [w] in w.lift(nr) }
                k.hilfe = t("liftTaste", nr)
                k.waehle(lifts.contains(nr))
                inhalt.dazu(Zeile([.init(v: nummer, breite: .fest(breite)), .init(v: k, breite: .teil(1))]), -1)
                continue
            }
            if lifts.contains(nr) {
                let zeile = Zeile([.init(v: nummer, breite: .fest(breite)), .init(v: text(t("liftZeile"), Grad.text, s.tinte, true), breite: .teil(1))])
                zeile.mindesthoehe = s.e(3.5)
                inhalt.dazu(zeile)
                inhalt.dazu(trennlinie())
                continue
            }
            let links = Spalte([nummer])
            if !r.gebiete.isEmpty {
                let summe = mitte(text("", Grad.klein, s.leise, true))
                immer.append { [unowned self] in
                    schreibe(summe, punktsumme(r, nr))
                    summe.accessibilityLabel = t(Satz("punkteSumme", .wort(punktsumme(r, nr))))
                }
                links.dazu(summe)
            }
            if r.merkpunkte { links.dazu(merktaste(r, nr, 1.8, .clear)) }
            // Bis 8 Plätze in einer Zeile, sonst zwei gleich lange Zeilen.
            let knoepfe = Raster(auswahl.count <= 8 ? max(1, auswahl.count) : (auswahl.count + 1) / 2, luecke: -1)
            func eigener() -> Int { let p = w.bogen(r).werte[i][r.spalte(nr)]; return auswahl.contains(p) ? p : 0 } // den Platz gibt es seit einem Ausfall nicht mehr
            for p in auswahl {
                let k = feld(1.4, 3.6) { [w] in w.platz(nr, p) }
                k.hilfe = t("nrPlatz", nr, p)
                immer.append { [unowned self] in
                    let an = eigener() == p
                    // Den letzten Platz können sich mehrere teilen, wenn sie abgebrochen haben, auch mit einem Lift.
                    let vergeben = !(r.mehrereLetzte && p == letzter) && r.startnummern.contains { !aus.contains($0) && w.bogen(r).werte[i][r.spalte($0)] == p }
                    let frei = an || (eigener() == 0 && !vergeben)
                    k.beschrifte(frei ? "\(p)" : "")
                    if an && stand().doppelt.contains(p) { k.faerbe(s.fehler, s.linie, s.papier, an: true) } else { k.waehle(an) }
                    k.frei(frei)
                }
                knoepfe.addSubview(k)
            }
            immer.append { [unowned self] in nummer.textColor = stand().doppelt.contains(eigener()) ? s.fehler : s.tinte }
            let zeile = Zeile([.init(v: links, breite: .fest(breite)), .init(v: knoepfe, breite: .teil(1))])
            zeile.fuellend = true // die Nummernspalte ist mal höher, mal niedriger als die Plätze: Zeilen teilen sich trotzdem ihre Linie
            inhalt.dazu(zeile, -1)
        }
        inhalt.dazu(trennlinie(), -1)
        if r.merkpunkte { leise(t("merkpunkte")) }
        let zaehler = Zeile([.init(v: zaehler { [unowned self] in
            let st = stand()
            let fehlt = st.vergeben == st.n ? st.fehlt.map { t("platzFehlt", $0) } : [] // sonst „5 von 5“ und doch gesperrt
            return Zaehler(text: t(st.aussage), farbe: st.letzte > 0 ? s.warn : st.ok ? s.gut : st.doppelt.isEmpty ? s.tinte : s.fehler, klein: (st.doppelt.isEmpty ? fehlt : st.doppelt.map { t("platzDoppelt", $0) }).joined(separator: ", "))
        }, breite: .teil(1))])
        zaehler.rand = UIEdgeInsets(top: s.r(1), left: s.r(2), bottom: 0, right: s.r(2))
        navigation(r, zaehler, 1)
    }
    private func trennlinie() -> UIView {
        let l = UIView()
        l.backgroundColor = s.linie
        return Zeile([.init(v: l, breite: .teil(1), hoch: 1)])
    }

    /// So breit wie die längste Startnummer der Runde: Nummern brechen nie um und stehen untereinander.
    private func nummernbreite(_ r: Runde, _ v: UILabel, _ mindest: Double) -> CGFloat {
        v.numberOfLines = 1
        let laengste = r.startnummern.map { NSAttributedString(string: "\($0)", attributes: [.font: v.font as Any]).size().width }.max() ?? 0
        return max(s.e(mindest), laengste.rounded(.up) + s.e(0.5))
    }

    private func zaehler(_ stand: @escaping () -> Zaehler) -> UIView {
        let gross = text("", Grad.text, s.tinte, true)
        let klein = text("", Grad.klein, s.leise)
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

    /// Links zurück, rechts weiter: innerhalb des Tanzes frei, aus ihm heraus nur über „Tanz bestätigen“. Darunter steht, wohin es danach geht.
    private func navigation(_ r: Runde, _ leiste: UIView, _ seiten: Int) {
        let zurueck = w.heat > 0 && seiten > 1 ? knopf(t("gruppe", w.heat), .schlicht, "chevron.left") { [w] in w.waehleHeat(w.heat - 1) }
            : knopf(t("zumStart"), .schlicht, "chevron.left") { [w] in w.zeigeStart() }
        if w.heat < seiten - 1 { fussknoepfe(zurueck, knopf(t("gruppe", w.heat + 2), .haupt, "chevron.right") { [w] in w.waehleHeat(w.heat + 1) }, leiste); return }
        let b = w.bogen(r), n = r.taenze.count
        let ziel = (1..<max(1, n)).map { (w.tanz + $0) % n }.first { !Regeln.istFest(r, b, $0) }
        let k = knopf("", .haupt, "chevron.right") { [w] in w.bestaetige() }
        k.beschrifte(t("tanzBestaetigen"), klein: ziel.map { name(r.taenze[$0]) } ?? t("abschluss"))
        k.accessibilityLabel = t("tanzBestaetigen")
        immer.append { [w] in k.frei(w.kannBestaetigen) }
        guard r.lift else { fussknoepfe(zurueck, k, leiste); return }
        // „L“ bleibt in der Fußzeile, auch bei vielen Gruppen. Nach dem Tipp darauf wird das nächste angetippte Paar damit gewertet.
        let l = knopf("L", w.liftAn ? .haupt : .normal) { [w] in w.liftWerten() }
        l.accessibilityLabel = t("liftWerten")
        if w.liftAn { l.accessibilityTraits.insert(.selected) }
        if !w.liftAn { fussknoepfe(zurueck, k, leiste, l); return }
        let hinweis = Spalte([text(t("liftHinweis"), Grad.text, s.tinte, true)])
        hinweis.rand = UIEdgeInsets(top: s.r(1), left: s.r(2), bottom: 0, right: s.r(2))
        fussknoepfe(zurueck, k, hinweis, l)
    }

    /// Handy quer: `darueber` steht links neben den Knöpfen, sonst darüber.
    private func fussknoepfe(_ links: UIView?, _ rechts: Knopf, _ darueber: UIView? = nil, _ dazwischen: Knopf? = nil) {
        (links as? Knopf)?.mindestbreite = s.e(4)
        rechts.mindestbreite = s.e(weit && !quer ? 16 : 9)
        var vorn: [Zeile.Teil] = links.map { [Zeile.Teil(v: $0, breite: .wunsch)] } ?? []
        if let dazwischen { vorn.append(Zeile.Teil(v: dazwischen, breite: .fest(s.e(3.4)), links: s.e(0.2))) }
        let knoepfe = Zeile(vorn +
            // Neben einem Zähler nur so breit wie nötig, sonst füllt der Knopf die Zeile.
            (links == nil || links is Knopf ? [Zeile.Teil(v: rechts, breite: .teil(1), links: s.e(links == nil ? 0 : 0.4))]
                : [Zeile.Teil(v: UIView(), breite: .teil(1), hoch: 0), Zeile.Teil(v: rechts, breite: .wunsch, links: s.e(0.4))]))
        let hoch = s.r(quer ? 0.5 : 1)
        knoepfe.rand = UIEdgeInsets(top: hoch, left: s.r(links is Knopf ? 1 : 2), bottom: hoch, right: s.r(2))
        guard let darueber else { fuss.dazu(knoepfe); return }
        if quer { fuss.dazu(Zeile([.init(v: darueber, breite: .teil(1.1)), .init(v: knoepfe, breite: .teil(1))])) } else { fuss.dazu(darueber); fuss.dazu(knoepfe) }
    }

    // MARK: Punkte je Wertungsgebiet (Formation)

    /// Spalten sind die Startnummern in Startfolge, Zeilen die Wertungsgebiete, unten die Summe.
    private func punkte(_ r: Runde) {
        let aus = r.taenze[0].ausgefallen
        angaben(r, 0)
        let gross = weit && !quer
        let erste = s.e(2.6), hoehe = s.e(quer ? 2.8 : 3.5), rand = s.e(2.4)
        let raum = min(breit, s.e(56)) - inhalt.rand.left - inhalt.rand.right
        let breite = max(nummernbreite(r, text("", gross ? 1.3 : 0.95, s.tinte, true), 0) - s.e(0.3), ((raum - erste) / CGFloat(max(1, r.folge.count))).rounded(.down) + 1)
        func zelle(_ x: String, _ groesse: Double, _ grund: UIColor) -> UILabel {
            let l = mitte(einzeilig(text(x, groesse, s.tinte, true)))
            s.faerbe(l, grund, s.linie)
            return l
        }
        func reihe(_ kopf: UIView, _ hoch: CGFloat, _ zellen: [UIView]) -> UIView {
            Zeile([.init(v: kopf, breite: .fest(erste), hoch: hoch)] + zellen.map { .init(v: $0, breite: .fest(breite), links: -1, hoch: hoch) })
        }
        let tafel = Spalte([reihe(zelle("", 1, s.papier), rand, r.folge.map { nr in
            let l = zelle("\(nr)", gross ? 1.3 : 0.95, s.papier)
            if aus.contains(nr) { l.textColor = s.leise; streiche(l) } else {
                immer.append { [unowned self] in
                    let an = w.punktfeld?.nr == nr
                    l.backgroundColor = an ? s.marke : s.papier
                    l.textColor = an ? s.aufMarke : s.tinte
                }
            }
            return l
        })])
        for (i, g) in r.gebiete.enumerated() {
            tafel.dazu(reihe(zelle(g.kuerzel, 1, s.band), hoehe, r.folge.map { nr in aus.contains(nr) ? zelle("", 1, s.gesperrt) : punkttaste(r, Punktfeld(nr: nr, gebiet: i)) }), -1)
        }
        tafel.dazu(reihe(zelle("Σ", 1.1, s.band), rand, r.folge.map { nr in
            let l = zelle("", 1.1, s.band)
            if aus.contains(nr) { l.accessibilityLabel = t("ausgefallen") } else {
                immer.append { [unowned self] in
                    schreibe(l, punktsumme(r, nr))
                    l.accessibilityLabel = t(Satz("punkteSumme", .wort(punktsumme(r, nr))))
                }
            }
            return l
        }), -1)
        inhalt.dazu(Rolle(tafel, quer: true), s.e(0.4))
        for g in r.gebiete {
            inhalt.dazu(Zeile([.init(v: text(g.kuerzel, Grad.text, s.tinte, true), breite: .fest(erste)), .init(v: text(g.name, Grad.text, s.leise), breite: .wunsch),
                               .init(v: text(g.nullErlaubt ? t("punkteLift") : "", Grad.text, s.tinte, true), breite: .wunsch, links: s.e(0.8))]), s.e(0.35))
        }

        let wohin = text("", Grad.text, s.tinte, true)
        let offen = zaehler { [unowned self] in
            let n = Regeln.punkteOffen(r, w.bogen(r)).count
            return n > 0 ? Zaehler(text: t("punkteFehlend", n), farbe: s.tinte) : Zaehler(text: "✓", farbe: s.gut)
        }
        immer.append { [unowned self] in schreibe(wohin, w.punktfeld.map { "\(t("nr", $0.nr)), \(r.gebiete[$0.gebiet].kuerzel)" } ?? "") }
        let eingabe = Spalte([Zeile([.init(v: wohin, breite: .teil(1)), .init(v: offen, breite: .wunsch)]), punkttastatur(r)], abstand: s.e(0.25))
        eingabe.rand = UIEdgeInsets(top: s.e(0.35), left: s.e(0.7), bottom: s.e(0.1), right: s.e(0.7))
        let weiter = knopf(t(r.istPlaetze ? "punkteWeiterPlaetze" : "punkteWeiterKreuze"), .haupt) { [w] in w.punkteWeiter() }
        immer.append { [w] in weiter.frei(w.punkteFertig) }
        fussknoepfe(knopf(t("zumStart"), .schlicht, "chevron.left") { [w] in w.zeigeStart() }, weiter, eingabe)
    }

    /// Ein Feld der Tabelle; die Punkttastatur schreibt in das gewählte.
    private func punkttaste(_ r: Runde, _ f: Punktfeld) -> Taste {
        let k = feld(1.35, 0) { [w] in w.waehlePunktfeld(f) }
        var war = false
        immer.append { [unowned self] in
            let v = Regeln.punkteVon(r, w.bogen(r))[f.gebiet][r.spalte(f.nr)]
            let an = w.punktfeld == f
            k.beschrifte(v < 0 ? "" : "\(v)")
            k.hilfe = "\(t("nr", f.nr)), \(r.gebiete[f.gebiet].kuerzel): \(v < 0 ? "–" : "\(v)")"
            k.faerbe(an ? s.marke : s.papier, s.linie, an ? s.aufMarke : s.akzent, an: an)
            if an && !war { zeigen = k }
            war = an
        }
        return k
    }

    /// Ein Tipp je Wert; die 0 (Lift) gibt es nur, wo sie erlaubt ist.
    private func punkttastatur(_ r: Runde) -> UIView {
        let von = r.gebiete.contains { $0.nullErlaubt } ? 0 : 1
        let tasten = r.punkteMax - von + 1
        let tastatur = Raster(weit || quer ? tasten : (tasten + 1) / 2, luecke: -1)
        for x in stride(from: von, through: r.punkteMax, by: 1) {
            let k = feld(quer ? 1.1 : 1.3, quer ? 2.3 : 2.8, "\(x)") { [w] in w.punkte(x) }
            k.hilfe = t("punkteTaste", x)
            immer.append { [unowned self] in
                let f = w.punktfeld
                let an = f.map { Regeln.punkteVon(r, w.bogen(r))[$0.gebiet][r.spalte($0.nr)] == x } ?? false
                k.waehle(an)
                k.frei(f.map { x > 0 || r.gebiete[$0.gebiet].nullErlaubt } ?? false)
            }
            tastatur.addSubview(k)
        }
        return tastatur
    }

    // MARK: Absolute Wertung

    private func ziffern(_ v: Int) -> String { v < 0 ? "–" : w.gezeigteRunde?.ajs?.skating == true ? t(Regeln.zehntel(v)) : "\(v / 100)\(t("komma"))\(v % 100 < 10 ? "0" : "")\(v % 100)" }
    private func komponente(_ a: AjsVorgabe, _ i: Int) -> String {
        let k = i < a.komponenten.count ? a.komponenten[i].map(\.kuerzel).joined(separator: " + ") : ""
        return k.isEmpty ? t("ajsWert") : k
    }
    private func ajsWert(_ r: Runde, _ f: AjsFeld) -> Int { w.bogen(r).ajsWert(f.k, r.spalte(f.nr)) }

    /// „7,–“, solange nach der ganzen Zahl der Bruchteil fehlt.
    private func ajsText(_ r: Runde, _ f: AjsFeld) -> String {
        let v = ajsWert(r, f), z = w.ajsGanze(f)
        return v < 0 && z >= 0 ? "\(z)\(t("komma"))–" : ziffern(v)
    }

    /// Links die Felder, rechts die Säule für das gewählte. Quer auf dem Tablet und im Solotanz hat jedes Feld seine eigene Säule.
    private func ajs(_ r: Runde) {
        guard let a = r.ajs else { return }
        let alle = Regeln.heats(r, 0)
        let heat = alle[w.heat]
        let aus = r.taenze[0].ausgefallen
        let anzahl = a.spalten
        let felder = heat.filter { !aus.contains($0) }.flatMap { nr in (0..<anzahl).map { AjsFeld(nr: nr, k: $0) } }
        let nebeneinander = breit >= 900 && hoch >= 560 && CGFloat(felder.count) * (a.skating ? 104 : 76) + 300 <= breit // Zehntel brauchen zwei Tastenreihen je Feld

        // Was zu werten ist: Kürzel und voller Name, im Solotanz je Wert.
        let baender = Raster(nebeneinander ? 1 : anzahl, luecke: s.e(0.3))
        for i in 0..<anzahl {
            let namen = i < a.komponenten.count ? a.komponenten[i].map(\.name).filter { !$0.isEmpty }.joined(separator: " + ") : ""
            var zeilen: [UIView] = [text(komponente(a, i), Grad.text, s.tinte, true)]
            if !namen.isEmpty && anzahl <= 2 && (hoch >= 760 || nebeneinander) { zeilen.append(text(namen, Grad.klein, s.tinte)) }
            if a.nurPraesentation && i == anzahl - 1 { zeilen.append(text(t("nurPraesentation"), Grad.klein, s.tinte, true)) }
            let kasten = Spalte(zeilen)
            kasten.rand = UIEdgeInsets(top: s.e(0.3), left: s.e(0.6), bottom: s.e(0.3), right: s.e(0.6))
            kasten.backgroundColor = s.band
            baender.addSubview(kasten)
        }
        inhalt.dazu(baender)
        let zeile = a.solo ? text(t("soloVon", heat[0], w.heat + 1, alle.count), Grad.text, s.leise) : angabentext(r, 0, alle.count > 1 ? t("heatVon", w.heat + 1, alle.count) : nil, heat)
        // Quer teilen sich Angaben und Restzeit eine Zeile, die Höhe braucht die Säule.
        if quer {
            inhalt.dazu(Zeile([.init(v: zeile, breite: .teil(1)), .init(v: uhr(), breite: .teil(1))]))
        } else {
            inhalt.dazu(zeile)
            inhalt.dazu(uhr())
        }
        if a.skating {
            verlauf(r, a, alle)
            for f in Regeln.ajsAusreisser(r, w.bogen(r)) where heat.contains(f.nr) { meldung(Satz("ausreisser", .zahl(f.nr), .satz(Regeln.zehntel(ajsWert(r, f)))), "warn") }
        }

        let stand = zaehler { [unowned self] in
            let n = Regeln.ajsOffen(r, w.bogen(r), heat).count
            return n > 0 ? Zaehler(text: t("ajsFehlend", n), farbe: s.tinte) : Zaehler(text: "✓", farbe: s.gut)
        }
        // Bestätigen geht erst, wenn alle Paare des Heats gewertet sind; danach kein Zurück.
        let ok = knopf(w.geoeffnet ? t("uebernehmenWert") : w.gleichSenden ? t("bestaetigenAbsenden") : a.solo ? t("soloBestaetigen", heat[0]) : t("heatBestaetigen"), .haupt) { [w] in w.bestaetige() }
        immer.append { [w] in ok.frei(w.kannBestaetigen) }

        rolle?.removeFromSuperview()
        rolle = nil
        if nebeneinander {
            for nr in heat where aus.contains(nr) { leise("\(t("nr", nr)): \(t("ausgefallen"))") }
            inhalt.rand = .zero
            let seite = Seitenleiste(inhalt, Spalte([stand, ok], abstand: s.e(0.5)))
            let neu = Streifen([(v: seite, breite: s.e(14))] + felder.map { f in (v: saeule(r, a, eigene: true) { f }, breite: nil) }, luecke: s.e(0.4))
            flaeche = neu
            ebene.addSubview(neu)
            return
        }
        inhalt.rand = UIEdgeInsets(top: s.e(quer ? 0.25 : 0.5), left: inhalt.rand.left, bottom: s.e(0.3), right: inhalt.rand.right)
        ebene.addSubview(inhalt)
        if a.solo && ((anzahl <= 2 && !a.skating) || breit >= CGFloat(anzahl) * 150) { // einer nach dem anderen: beide Werte nebeneinander, ohne Auswahl
            let neu = Streifen(felder.map { f in (v: saeule(r, a, eigene: true) { f }, breite: nil) }, luecke: s.e(0.6))
            flaeche = neu
            ebene.addSubview(neu)
            fussknoepfe(stand, ok)
            return
        }
        let gross = weit && !quer
        let liste = Raster(anzahl > 2 ? 1 : 0, mindest: nummernbreite(r, text("", 1.5, s.tinte, true), (gross ? 6 : 4) * Double(anzahl)), luecke: -1)
        for nr in heat { liste.addSubview(ajsKachel(r, a, nr, anzahl, gross, aus.contains(nr))) }
        let links = Rolle(liste)
        rolle = links
        let neu = Streifen([(v: links, breite: nil), (v: saeule(r, a, eigene: false) { [w] in w.feld }, breite: s.e(quer ? 13 : gross ? 11 : 8.2))], luecke: s.e(0.6))
        flaeche = neu
        ebene.addSubview(neu)
        fussknoepfe(stand, ok)
    }

    private func ajsKachel(_ r: Runde, _ a: AjsVorgabe, _ nr: Int, _ anzahl: Int, _ gross: Bool, _ fehlt: Bool) -> UIView {
        let nummer = mitte(text("\(nr)", 1.5, s.tinte, true))
        nummer.isAccessibilityElement = fehlt
        s.faerbe(nummer, fehlt ? s.gesperrt : s.papier, s.linie)
        let oben = Zeile([.init(v: nummer, breite: .teil(1), hoch: s.e(2.1))])
        if fehlt {
            nummer.textColor = s.leise
            streiche(nummer)
            let hinweis = mitte(einzeilig(text(t("ausgefallen"), Grad.klein, s.leise)))
            s.faerbe(hinweis, s.gesperrt, s.linie)
            return Spalte([oben, Zeile([.init(v: hinweis, breite: .teil(1), hoch: s.e(gross ? 3.6 : 2.8))])], abstand: -1)
        }
        immer.append { [unowned self] in
            let an = w.feld?.nr == nr
            nummer.backgroundColor = an ? s.marke : s.papier
            nummer.textColor = an ? s.aufMarke : s.tinte
        }
        let werte = Raster(anzahl > 2 ? 1 : anzahl, luecke: -1) // vier Werte passen nur untereinander, dafür tanzt das Paar allein
        for i in 0..<anzahl {
            let f = AjsFeld(nr: nr, k: i)
            let k = feld(1.25, gross ? 3.6 : 2.8) { [w] in w.waehleFeld(f) }
            var war = false
            immer.append { [unowned self] in
                let v = ajsWert(r, f)
                let an = w.feld == f
                k.beschrifte(ajsText(r, f), klein: anzahl > 1 ? komponente(a, i) : "")
                k.hilfe = "\(t("nr", nr)), \(komponente(a, i)): \(ajsText(r, f))"
                k.faerbe(an ? s.marke : s.papier, s.linie, an ? s.aufMarke : v < 0 ? s.leise : s.akzent, an: an)
                if an && !war { zeigen = k }
                war = an
            }
            werte.addSubview(k)
        }
        let tipp = Tippzeile(oben, "") { [w] in w.waehleFeld(AjsFeld(nr: nr)) }
        tipp.isAccessibilityElement = false
        return Spalte([tipp, werte], abstand: -1)
    }

    /// AJS 24: die schon bestätigten Auftritte oder Heats, zum Ändern antippen.
    private func verlauf(_ r: Runde, _ a: AjsVorgabe, _ alle: [[Int]]) {
        let b = w.bogen(r), aus = r.taenze[0].ausgefallen
        let da = alle.indices.filter { h in h != w.heat && !Regeln.ajsHeatOffen(r, b, alle[h]) && alle[h].contains { !aus.contains($0) } }
        if da.isEmpty { return }
        let reihe = Raster(quer ? 6 : 3, luecke: s.e(0.3))
        for h in da {
            let k = Taste(s, 0.44, 1, quer ? 2.2 : 2.8) { [w] in w.oeffneHeat(h) }
            let nr = alle[h][0]
            if a.solo { k.beschrifte(t("nr", nr), klein: (0..<a.spalten).map { ziffern(ajsWert(r, AjsFeld(nr: nr, k: $0))) }.joined(separator: "  ")) } else { k.beschrifte(t("gruppe", h + 1)) }
            k.faerbe(s.papier, s.linie, s.tinte)
            reihe.addSubview(k)
        }
        inhalt.dazu(reihe, s.e(0.3))
    }

    private func uhr() -> UIView {
        let uhrText = text("", Grad.text, s.tinte)
        let uhrZeit = text("", quer ? 1.3 : 1.7, s.tinte)
        uhrZeit.font = .monospacedDigitSystemFont(ofSize: s.e(quer ? 1.3 : 1.7), weight: .semibold)
        let uhr = Zeile([.init(v: uhrText, breite: .teil(1)), .init(v: uhrZeit, breite: .wunsch)])
        uhr.rand = UIEdgeInsets(top: 0, left: s.e(0.6), bottom: 0, right: s.e(0.6))
        zeiten.append { [unowned self] in
            let u = w.uhr
            if uhr.isHidden != (u == nil) { uhr.isHidden = u == nil; verschoben = true }
            guard let u else { return }
            uhr.backgroundColor = u.rot ? s.alarm : .clear
            for x in [uhrText, uhrZeit] { x.textColor = u.rot ? .white : s.tinte }
            schreibe(uhrText, t(u.bestaetigen ? "jetztBestaetigen" : "restzeit"))
            schreibe(uhrZeit, u.text)
        }
        return uhr
    }

    /// Die Werte eines Felds, oben der höchste. Zwei Tipper je Wert: ganze Zahl, dann der Bruchteil; der springt zum nächsten offenen Feld.
    private func saeule(_ r: Runde, _ a: AjsVorgabe, eigene: Bool, _ ziel: @escaping () -> AjsFeld?) -> UIView {
        func wert() -> Int { ziel().map { ajsWert(r, $0) } ?? -1 }
        // Im Finale der AJS 24 gibt es jeden Wert nur einmal: Die Taste ist gesperrt und nennt, wer ihn hat.
        func belegt(_ v: Int) -> Int { ziel().map { Regeln.ajsBelegt(r, w.bogen(r), $0, v) } ?? 0 }
        func ganz() -> Int { ziel().map { w.ajsGanze($0) } ?? -1 }
        func setze(_ tu: (Wertung) -> Void) {
            guard let f = ziel() else { return }
            if eigene { w.waehleFeld(f) }
            tu(w)
        }
        func taste(_ x: String, rest: Bool = false, _ v: @escaping () -> Int, _ an: @escaping () -> Bool, _ geht: @escaping () -> Bool = { true }, vergeben: @escaping () -> Int = { 0 }, hoehe: Double = 0, _ tu: @escaping () -> Void) -> Taste {
            let k = feld(eigene ? 1.1 : 1.2, hoehe, x, tu)
            immer.append { [unowned self] in
                let wer = vergeben()
                k.hilfe = (eigene ? ziel().map { t("nr", $0.nr) + ", " } ?? "" : "") + t(wer > 0 ? Satz("wertVergeben", .wort(ziffern(v())), .zahl(wer)) : Satz("ajsTaste", .wort(ziffern(v()))))
                k.beschrifte(x, klein: wer > 0 ? t("nr", wer) : "")
                if an() { k.waehle(true) } else { k.faerbe(rest ? s.band : s.papier, s.linie, s.tinte) }
                k.frei(geht() && wer == 0 && v() >= a.min && v() <= a.max)
            }
            return k
        }
        var kopf: UILabel?
        let einzeilig = quer && eigene && a.skating // Solotanz auf dem Handy quer: sonst stünde nirgends, welche Säule was wertet
        if !quer || einzeilig {
            let l = mitte(text("", einzeilig ? 1.0 : eigene ? 1.2 : 1.35, s.tinte, true))
            l.layer.masksToBounds = true
            immer.append { [unowned self] in
                let f = ziel(), fertig = eigene && wert() >= 0
                let neu = f.map { "\($0.nr)" + (a.spalten > 1 ? (einzeilig ? "  " : "\n") + "\(komponente(a, $0.k))  \(ajsText(r, $0))" : "") } ?? ""
                schreibe(l, neu)
                s.faerbe(l, !eigene ? s.marke : fertig ? s.akzent : s.band, s.linie)
                l.textColor = !eigene ? s.aufMarke : fertig ? s.aufAkzent : s.tinte
            }
            kopf = l
        }
        let teile = Regeln.ajsTeile(a)
        if teile.isEmpty { // ungewöhnliches Raster: jeden Wert einzeln
            let alle = Raster(1, luecke: -1)
            for v in stride(from: a.min, through: a.max, by: max(1, a.schritt)).reversed() { alle.addSubview(taste(ziffern(v), { v }, { v == wert() }, hoehe: 2.6) { setze { $0.ajs(v) } }) }
            return Saeule(kopf, [(v: Rolle(alle), gewicht: 1)], gestapelt: true)
        }
        let ganze = stride(from: a.max / 100, through: (a.min + 99) / 100, by: -1).map { z in taste("\(z)", { z * 100 }, { ganz() == z }, vergeben: {
            let wer = teile.filter { z * 100 + $0 >= a.min && z * 100 + $0 <= a.max }.map { belegt(z * 100 + $0) }
            return wer.contains(0) ? 0 : wer.first ?? 0
        }) { setze { $0.ajsTippeGanze(z) } } }
        let rest = teile.reversed().map { teil in
            taste(t("komma") + (a.skating ? "\(teil / 10)" : "\(teil < 10 ? "0" : "")\(teil)"), rest: true, { max(0, ganz()) * 100 + teil }, { wert() >= 0 && wert() % 100 == teil }, { ganz() >= 0 }, vergeben: { ganz() < 0 ? 0 : belegt(ganz() * 100 + teil) }) { setze { $0.ajsTippeTeil(teil) } }
        }
        if eigene && !a.solo && !a.skating { return Saeule(kopf, [(v: Fuellraster(ganze, 1), gewicht: CGFloat(ganze.count)), (v: Fuellraster(rest, 1), gewicht: CGFloat(rest.count))], gestapelt: true) }
        let spalten = hoch < 700 ? 2 : 1 // sonst sind zehn Tasten übereinander zu flach
        return Saeule(kopf, [(v: Fuellraster(ganze, spalten), gewicht: CGFloat(spalten)), (v: Fuellraster(rest, a.skating ? spalten : 1), gewicht: a.skating ? CGFloat(spalten) : 1)], gestapelt: false)
    }

    // MARK: Übersicht und Unterschrift

    /// Alles ist bestätigt: nur noch unterschreiben und absenden.
    private func zeigeUebersicht(_ r: Runde) {
        gross(t("uebersicht"))
        inhalt.dazu(tanzliste(r), s.e(0.6))
        if let a = r.ajs, a.skating { ajsAbschluss(r, a) }
        if r.unterschrift {
            inhalt.dazu(Zeile([
                .init(v: ueberschrift(text(t("unterschrift") + (w.wr.map { ", \($0.name)" } ?? ""), Grad.text, s.tinte, true)), breite: .teil(1)),
                .init(v: knopf(t("unterschriftNeu"), .schlicht) { [w] in w.unterschreibe([]) }, breite: .wunsch, links: s.e(0.5)),
            ]), s.e(0.6))
            let feld = Unterschriftsfeld(s, w.striche, hoechstens: (hoch * 0.45).rounded(.down)) { [w] in w.unterschreibe($0) }
            feld.accessibilityLabel = t("unterschrift")
            immer.append { [w] in feld.setze(w.striche) }
            let reihe = Zeile([.init(v: feld, breite: .wunsch)])
            reihe.mittig = true
            inhalt.dazu(reihe, s.e(0.2))
            leise(t("unterschriftHinweis"))
        }
        let senden = knopf(t("absenden"), .haupt) { [w] in w.frageAbsenden() }
        immer.append { [unowned self] in
            senden.frei(w.kannAbsenden)
            senden.beschrifte(t(w.unterschriftFehlt ? "unterschriftFehlt" : "absenden"))
        }
        fussknoepfe(nil, senden)
    }

    /// AJS 24 vor dem Absenden: Gleichstände an der Grenze auflösen, dann die eigene Wertung zum Prüfen und Ändern.
    private func ajsAbschluss(_ r: Runde, _ a: AjsVorgabe) {
        let b = w.bogen(r)
        for x in Regeln.ajsUnklar(r, b) {
            meldung(Regeln.ajsUnklarSatz(r, x), "warn")
            if x.waehlen == 0 { continue }
            let gewaehlt = w.grenzwahl(x)
            inhalt.dazu(text(t("grenzeWahl", x.waehlen - gewaehlt.count), Grad.text, s.tinte, true))
            let reihe = Raster(0, mindest: s.e(4.5), luecke: s.e(0.5))
            for nr in x.nummern {
                let k = Taste(s, 0.44, 1.5, 3.4, "\(nr)") { [w] in w.waehleAnGrenze(x, nr) }
                k.hilfe = t("nr", nr)
                k.waehle(gewaehlt.contains(nr))
                reihe.addSubview(k)
            }
            inhalt.dazu(reihe, s.e(0.4))
            leise(t("grenzeHinweis"))
        }
        for k in 0..<a.spalten {
            guard let g = w.grenzrueck(k) else { continue }
            let was = (a.spalten > 1 ? komponente(a, k) + ": " : "") + t(Satz("grenzeGewaehlt", .wort(g.gewaehlt.map { "\($0)" }.joined(separator: ", "))))
            inhalt.dazu(Zeile([
                .init(v: text(was, Grad.text, s.tinte, true), breite: .teil(1)),
                .init(v: knopf(t("zuruecknehmen"), .schlicht) { [w] in w.nimmWahlZurueck(k) }, breite: .wunsch, links: s.e(0.5)),
            ]), s.e(0.4))
        }
        for f in Regeln.ajsAusreisser(r, b) { meldung(Satz("ausreisser", .zahl(f.nr), .satz(Regeln.zehntel(ajsWert(r, f)))), "warn") }
        let liste = tafel(), alle = Regeln.heats(r, 0)
        if a.spalten > 1 { liste.dazu(listenzeile(text("", Grad.text, s.tinte), text((0..<a.spalten).map { komponente(a, $0) }.joined(separator: "   "), Grad.klein, s.leise), nil)) }
        for nr in r.startnummern where !r.taenze[0].ausgefallen.contains(nr) {
            let werte = (0..<a.spalten).map { ziffern(ajsWert(r, AjsFeld(nr: nr, k: $0))) }.joined(separator: "   ")
            let zeile = listenzeile(text(t("nr", nr), Grad.text, s.tinte), text(werte, Grad.text, s.tinte, true)) { [w] in w.oeffneHeat(alle.firstIndex { $0.contains(nr) } ?? 0, nr) }
            zeile.accessibilityLabel = "\(t("nr", nr)), \(werte)"
            liste.dazu(zeile)
        }
        inhalt.dazu(liste, s.e(0.6))
        leise(t("aendernHinweis"))
    }

    // MARK: Dialoge

    func frage(_ f: Rueckfrage) {
        schliesseSeite()
        dialogbau = { [unowned self] in
            let zeilen: [UIView] = f.zeilen.map { text(t($0), Grad.text, s.tinte) }
            let tasten: [UIView] = f.nummer.map { [ziffern($0)] } ?? []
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
        let anzeige = mitte(text(n.text, Grad.gross, s.tinte, true))
        anzeige.layer.masksToBounds = true
        s.faerbe(anzeige, s.papier, s.aktion, 0.44, 2)
        func taste(_ x: String, _ tu: @escaping () -> Void) -> Taste {
            let k = Taste(s, 0.44, 1.35, 2.9, x) { [unowned self] in
                if ProcessInfo.processInfo.systemUptime < dialogAb { return }
                tu()
                anzeige.text = n.text
                sage(n.text)
            }
            k.faerbe(s.band, .clear, s.tinte)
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
        let d = Dialogflaeche(s, ueberschrift(text(titel, Grad.gross, s.tinte, true)), Rolle(Spalte(teile, abstand: s.e(0.4))), leiste)
        dialog = d
        ebene.accessibilityElementsHidden = true
        addSubview(d)
        ordneAn()
        if neu { UIAccessibility.post(notification: .screenChanged, argument: d.titel) }
    }
    private func schliesse() {
        dialogbau = nil
        dialog?.removeFromSuperview()
        dialog = nil
        ebene.accessibilityElementsHidden = false
        UIAccessibility.post(notification: .screenChanged, argument: nil)
    }

    /// Segmentleiste des Systems.
    private func auswahlleiste<T: Equatable>(_ jetzt: T, _ moeglich: [(T, String)], _ setze: @escaping (T) -> Void) -> UIView {
        let leiste = UISegmentedControl(items: moeglich.map { $0.1 })
        leiste.selectedSegmentIndex = moeglich.firstIndex { $0.0 == jetzt } ?? UISegmentedControl.noSegment
        leiste.setTitleTextAttributes([.font: UIFont.systemFont(ofSize: s.e(0.9), weight: .medium), .foregroundColor: s.tinte], for: .normal)
        leiste.setTitleTextAttributes([.font: UIFont.systemFont(ofSize: s.e(0.9), weight: .semibold), .foregroundColor: s.aufAkzent], for: .selected)
        leiste.selectedSegmentTintColor = s.akzent
        leiste.backgroundColor = s.band
        leiste.addAction(UIAction { [unowned leiste] _ in if moeglich.indices.contains(leiste.selectedSegmentIndex) { setze(moeglich[leiste.selectedSegmentIndex].0) } }, for: .valueChanged)
        return Zeile([.init(v: leiste, breite: .teil(1), hoch: max(44, s.e(2.4)))])
    }
    private func wahl<T: Equatable>(_ titel: String, _ jetzt: T, _ moeglich: [(T, String)], _ setze: @escaping (T) -> Void) -> [UIView] {
        [text(titel, Grad.klein, s.leise), auswahlleiste(jetzt, moeglich) { [unowned self] x in
            let vorher = bau
            setze(x)
            zeichne()
            if bau == vorher { dialogbau?() } // sonst schon mit dem Neuaufbau erledigt
        }]
    }
    private func zeigeEinstellungen() {
        dialogbau = { [unowned self] in
            var teile: [UIView] = []
            teile += wahl(t("sprache"), w.sprache, [("de", "Deutsch"), ("en", "English")]) { [w] in w.sprache = $0 }
            teile += wahl(t("schrift"), e.schrift, [(1, "A"), (2, "A+"), (3, "A++")]) { [e] in e.schrift = $0 }
            teile += wahl(t("farben"), e.schema, [("auto", t("auto")), ("hell", t("hell")), ("dunkel", t("dunkel"))]) { [e] in e.schema = $0 }
            let summen = w.summen
            if !summen.isEmpty { teile.append(text(t("pruefsummen"), Grad.text, s.leise)) }
            for x in summen {
                teile.append(Zeile([
                    .init(v: text("\(texte.name(w.sprache, x.turnier, x.turnierEn)), \(texte.name(w.sprache, x.name, x.nameEn))", Grad.text, s.tinte), breite: .teil(1)),
                    .init(v: text("\(x.zahl)", Grad.text, s.tinte, true), breite: .wunsch, links: s.e(0.6)),
                ]))
            }
            var knoepfe = [Dialogknopf(text: t("schliessen"), art: .haupt)]
            if w.kannFilmZeigen { knoepfe.append(Dialogknopf(text: t("filmZeigen"), art: .normal) { [unowned self] in zeigeFilm() }) }
            if w.kannFilmHolen { knoepfe.append(Dialogknopf(text: t("filmHolen"), art: .normal) { [unowned self] in holeFilm() }) }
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

    // MARK: QR-Film zeigen und scannen (Film.swift, Kamera.swift)

    private var seite: Vollseite?                          // ganzer Bildschirm über der Maske
    private var seiteBleibt: () -> Bool = { false }        // nach jeder Änderung; false = sie ist fertig und geht zu

    private func oeffneSeite(_ neu: Vollseite, _ bleibt: @escaping () -> Bool) {
        schliesseSeite()
        seite = neu
        seiteBleibt = { [unowned self] in
            if bleibt() { return true }
            schliesseSeite()
            return false
        }
        ebene.accessibilityElementsHidden = true
        neu.frame = bounds
        addSubview(neu)
        UIAccessibility.post(notification: .screenChanged, argument: neu.titel)
    }
    private func schliesseSeite() {
        guard let alt = seite else { return }
        seite = nil
        seiteBleibt = { false }
        alt.removeFromSuperview() // damit ruhen Kamera und Helligkeit
        ebene.accessibilityElementsHidden = false
        setNeedsLayout()
    }
    private func vollseite(_ titel: String, _ oben: String, _ haupt: UIView, _ unten: UILabel, _ rolle: Rolle? = nil) -> Vollseite {
        Vollseite(s, ueberschrift(text(t(titel), Grad.gross, s.tinte, true)), knopf(t("schliessen"), .normal) { [unowned self] in schliesseSeite() }, text(t(oben), Grad.text, s.tinte), haupt, unten, rolle)
    }

    private func zeigeFilm() {
        let bilder = w.film()
        if bilder.isEmpty { return }
        let zaehler = mitte(text(" ", Grad.text, s.tinte, true))
        zaehler.isHidden = bilder.count < 2
        let bild = Filmbild(bilder) { [unowned zaehler] in zaehler.text = "\($0) / \(bilder.count)" }
        bild.accessibilityLabel = t("filmTitel")
        let werte = Spalte([text(t("filmAbschreiben"), Grad.text, s.leise)])
        for (r, b) in w.filmboegen {
            werte.dazu(text("\(texte.name(w.sprache, r.turnier, r.turnierEn)), \(texte.name(w.sprache, r.name, r.nameEn))", Grad.text, s.tinte, true), s.e(0.4))
            for x in Regeln.klartext(r, b, t("komma")) { werte.dazu(text("\(name(x.tanz)): \(x.text)", Grad.text, s.tinte)) }
        }
        oeffneSeite(vollseite("filmTitel", "filmSo", bild, zaehler, Rolle(werte))) { [unowned self] in
            // Alles gesendet: fertig. Ein Teil gesendet: neu aufbauen.
            if w.kannFilmZeigen && w.film() != bilder { DispatchQueue.main.async { [weak self] in if self?.seite != nil { self?.zeigeFilm() } } }
            return w.kannFilmZeigen
        }
    }

    /// Erst dieser Tipp bittet um die Kamera.
    private func holeFilm() {
        erbitteKamera { [weak self] darf in
            guard let self, self.window != nil, self.w.kannFilmHolen else { return }
            if darf { self.scanne() } else { self.sageOhneKamera() }
        }
    }
    private func sageOhneKamera() { frage(Rueckfrage(Satz("filmHolen"), [Satz("filmKeineKamera")], [.init(Satz("zurWertung"), .haupt)])) }
    private func scanne() {
        let sammler = Filmsammler()
        var fertig = false
        let stand = mitte(text(" ", Grad.gross, s.tinte, true)), rahmen = UIView()
        stand.accessibilityTraits = .updatesFrequently
        let kamera = neueKamera({ [unowned self, unowned stand, unowned rahmen] x in
            if fertig { return }
            let film = sammler.nimm(x)
            if sammler.gesamt > 0 { stand.text = t("filmFortschritt", sammler.gelesen, sammler.gesamt) }
            guard let film else { return }
            fertig = true
            stand.text = t("filmPruefe")
            sage(t("filmPruefe"))
            rahmen.subviews.forEach { $0.removeFromSuperview() } // die Kamera wird nicht mehr gebraucht
            w.holeFilm(film)
        }, { [weak self] in self?.sageOhneKamera() })
        kamera.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        kamera.frame = rahmen.bounds
        rahmen.addSubview(kamera)
        oeffneSeite(vollseite("filmHolen", "filmScannen", rahmen, stand)) { [w] in w.kannFilmHolen }
    }

    // MARK: Bausteine

    private func text(_ x: String, _ groesse: Double, _ farbe: UIColor, _ fett: Bool = false) -> UILabel {
        let l = UILabel()
        l.text = x
        l.font = fett ? .systemFont(ofSize: s.e(groesse), weight: .semibold) : .systemFont(ofSize: s.e(groesse))
        l.textColor = farbe
        l.numberOfLines = 0
        l.accessibilityLanguage = w.sprache
        return l
    }
    /// Zeittext: Nur wenn er sich ändert, wird neu angeordnet.
    private func schreibe(_ l: UILabel, _ x: String) { if l.text != x { l.text = x; verschoben = true } }
    /// „✓“ am Anfang als Haken aus dem Logo; vorgelesen wird weiter der Text.
    private func mitHaken(_ x: String, _ l: UILabel) -> NSAttributedString {
        let art: [NSAttributedString.Key: Any] = [.font: l.font as Any, .foregroundColor: l.textColor as Any]
        guard x.hasPrefix("✓"), let bild = s.bild("Haken", aufDunkel: true) else { return NSAttributedString(string: x, attributes: art) }
        let anhang = NSTextAttachment(image: bild)
        anhang.bounds = CGRect(x: 0, y: 0, width: s.e(0.85), height: s.e(0.85) * bild.size.height / bild.size.width)
        let neu = NSMutableAttributedString(attachment: anhang)
        neu.append(NSAttributedString(string: String(x.dropFirst()), attributes: art))
        return neu
    }
    private func einzeilig(_ l: UILabel) -> UILabel { l.numberOfLines = 1; l.lineBreakMode = .byTruncatingTail; return l }
    private func mitte(_ l: UILabel) -> UILabel { l.textAlignment = .center; return l }
    private func ueberschrift(_ l: UILabel) -> UILabel { l.accessibilityTraits = .header; return l }
    private func streiche(_ l: UILabel) {
        l.attributedText = NSAttributedString(string: l.text ?? "", attributes: [.strikethroughStyle: NSUnderlineStyle.single.rawValue, .font: l.font as Any, .foregroundColor: l.textColor as Any])
        l.textAlignment = .center
    }
    private func knopf(_ x: String, _ art: Art, _ bild: String? = nil, _ tu: @escaping () -> Void) -> Knopf { Knopf(s, art, hoch: quer ? 2.7 : 3.1, x, bild: bild, tu) }
    @discardableResult
    private func gross(_ x: String) -> UILabel {
        let l = ueberschrift(text(x, Grad.gross, s.tinte, true))
        inhalt.dazu(l, aufBuehne ? 0 : s.r(1))
        return l
    }
    @discardableResult
    private func leise(_ x: String) -> UILabel {
        let l = text(x, Grad.text, s.leise)
        inhalt.dazu(l, s.r(1))
        return l
    }
    private func meldung(_ x: Satz, _ art: String) {
        let fehler = art == "fehler"
        inhalt.dazu(kasten(text(t(x), Grad.text, fehler ? s.fehler : s.tinte, fehler), fehler: fehler), s.e(0.4))
        let luft = Zeile([])
        luft.mindesthoehe = s.e(0.4)
        inhalt.dazu(luft)
        ansagen.append(t(x))
    }
    private func kasten(_ l: UILabel, fehler: Bool) -> Spalte {
        let k = Spalte([l])
        k.rand = UIEdgeInsets(top: s.e(0.6), left: s.e(0.9), bottom: s.e(0.6), right: s.e(0.9))
        s.faerbe(k, fehler ? s.fehlerFlaeche : s.warnFlaeche, .clear, 0.5)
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
        backgroundColor = UIColor(white: 0, alpha: 0.4)
        accessibilityViewIsModal = true
        s.faerbe(kasten, s.dunkel ? s.band : s.papier, .clear)
        kasten.layer.cornerRadius = Glas.radius
        kasten.layer.cornerCurve = .continuous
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

/// Ganzer Bildschirm über der Maske: oben Titel und „Schließen“, dann Erklärung, Code oder Kamerabild und der Stand dazu.
/// Der Code bekommt den meisten Platz; `rolle` steht darunter, quer mit der Erklärung daneben.
private final class Vollseite: UIView {
    let titel: UILabel
    private let s: Stil
    private let zu: Knopf
    private let oben: UILabel
    private let haupt: UIView
    private let unten: UILabel
    private let rolle: Rolle?

    init(_ s: Stil, _ titel: UILabel, _ zu: Knopf, _ oben: UILabel, _ haupt: UIView, _ unten: UILabel, _ rolle: Rolle?) {
        self.s = s
        self.titel = titel
        self.zu = zu
        self.oben = oben
        self.haupt = haupt
        self.unten = unten
        self.rolle = rolle
        super.init(frame: .zero)
        backgroundColor = s.papier
        accessibilityViewIsModal = true
        for v in [titel, zu, oben, haupt, unten, rolle].compactMap({ $0 }) { addSubview(v) }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    override func layoutSubviews() {
        super.layoutSubviews()
        let p = bounds.inset(by: safeAreaInsets).insetBy(dx: s.r(2), dy: s.r(1)), luft = s.r(1)
        let bz = zu.wunschbreite(bis: p.width / 2), bt = max(0, p.width - bz - luft), hk = max(titel.hoehe(bei: bt), zu.hoehe(bei: bz))
        titel.frame = CGRect(x: p.minX, y: p.minY, width: bt, height: hk)
        zu.frame = CGRect(x: p.maxX - bz, y: p.minY, width: bz, height: zu.hoehe(bei: bz))
        var y = p.minY + hk + luft
        let neben = rolle != nil && p.width > p.height
        let b = neben ? ((p.width - s.r(2)) * 0.58).rounded(.down) : p.width
        let bo = neben ? p.width - s.r(2) - b : p.width, ho = oben.hoehe(bei: bo)
        oben.frame = CGRect(x: p.maxX - bo, y: y, width: bo, height: ho)
        if neben { rolle?.frame = CGRect(x: p.maxX - bo, y: y + ho + luft, width: bo, height: max(0, p.maxY - y - ho - luft)) } else { y += ho + luft }
        let hu = unten.isHidden ? 0 : unten.hoehe(bei: b) + luft
        let raum = max(0, p.maxY - y - hu)
        // Hochkant reicht dem Code ein Quadrat, der Rest gehört den Werten; mindestens ein Viertel bleibt ihnen.
        let hh = rolle == nil || neben ? raum : min(b, (raum * 0.74).rounded(.down))
        haupt.frame = CGRect(x: p.minX, y: y, width: b, height: hh)
        unten.frame = CGRect(x: p.minX, y: y + hh + luft, width: b, height: max(0, hu - luft))
        if !neben { rolle?.frame = CGRect(x: p.minX, y: y + hh + hu + luft, width: b, height: max(0, raum - hh - luft)) }
    }
}

/// Zeilen mit Haarlinien darüber, dazwischen und darunter.
private final class Tafel: UIView {
    private let s: Stil
    private let zeilen = Spalte()
    init(_ s: Stil) {
        self.s = s
        super.init(frame: .zero)
        addSubview(zeilen)
        linie()
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    func dazu(_ v: UIView) {
        zeilen.dazu(v)
        linie()
    }
    private func linie() {
        let l = UIView()
        l.backgroundColor = s.haar
        zeilen.dazu(Zeile([.init(v: l, breite: .teil(1), hoch: 1)]))
    }
    override func sizeThatFits(_ size: CGSize) -> CGSize { zeilen.sizeThatFits(size) }
    override func layoutSubviews() { super.layoutSubviews(); zeilen.frame = bounds }
}

/// Tablet quer: was zu werten ist oben, Stand und Knopf unten.
private final class Seitenleiste: UIView {
    private let oben: UIView
    private let unten: UIView
    init(_ oben: UIView, _ unten: UIView) { self.oben = oben; self.unten = unten; super.init(frame: .zero); addSubview(oben); addSubview(unten) }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func layoutSubviews() {
        super.layoutSubviews()
        let h = unten.hoehe(bei: bounds.width)
        unten.frame = CGRect(x: 0, y: bounds.height - h, width: bounds.width, height: h)
        oben.frame = CGRect(x: 0, y: 0, width: bounds.width, height: min(bounds.height - h, oben.hoehe(bei: bounds.width)))
    }
}
