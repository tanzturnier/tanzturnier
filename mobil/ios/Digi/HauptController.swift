import AVFoundation
import CoreLocation
import UIKit

func text(_ schluessel: String, _ werte: CVarArg...) -> String {
    String(format: NSLocalizedString(schluessel, comment: ""), arguments: werte)
}

/// Startseite und Hülle um die Wertung: verbinden, festhalten, wach halten. Gewertet wird in der Maske (Maske.swift, Wertung.swift).
final class HauptController: UIViewController, UIGestureRecognizerDelegate, Umgebung {
    private let einstellungen = Einstellungen()
    private let ablage = Dateiablage(FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("wertung"))
    private let texte = Texte(Bundle.main.url(forResource: "wertung", withExtension: "json").flatMap { try? Data(contentsOf: $0) } ?? Data())
    private let uebungen = Uebung.lies(Bundle.main.url(forResource: "training", withExtension: "json").flatMap { try? Data(contentsOf: $0) } ?? Data())
    private var training = false       // statt der Startseite die Übersicht der Übungen
    private var schonFrei: [Turnier] = [] // beim Öffnen des Trainings freigegeben und seither ohne Pause: schließt es nicht
    private var uebt: Bool { wertung != nil && zentrale.wertung == nil }
    private(set) var wertung: Wertung?
    private var wirt: Wirt?
    private(set) var maske: Maske?
    private var decke: UIView?         // Startseite
    private let saal = Buehne()        // hinter allem
    private let netz = Netz()
    private(set) var zentrale: Zentrale!
    private struct Anzeige: Equatable { let b: Startbild, ip: String, vergeblich: Bool, training: Bool, dunkel: Bool, em: CGFloat, flaeche: CGSize }
    private var gezeigt: Anzeige?      // steht gerade auf der Startseite
    private var ohneRechnerAb: Double? // seit wann kein Turnierrechner verbunden ist
    var geduld = 3.0                   // Sekunden, dann heißt es „Kein Turnierrechner gefunden“
    private var tastaturFaellig = false // das PIN-Feld ist neu da, die Tastatur noch nicht
    private var meldungstext = ""
    private var meldungFehler = false
    private var pinfeld = UITextField() // bleibt beim Neuzeichnen erhalten: Es wird gerade getippt
    private var hinweis = UILabel()
    private var puls: Timer?
    private var sucheAb = 0.0
    private let standort = CLLocationManager()
    private var freigegeben = false    // Turnierleitung hat die PIN eingegeben, bis „Zurück zur Wertung“
    private var hinweisGezeigt = false // Geführter Zugriff: einmal je Start erklären
    private var bremse = Versuchsbremse()
    private var geste = Eckgeste()
    private var takt: Timer?
    private let fassung = Bundle.main.object(forInfoDictionaryKey: "DigiFassung") as? String ?? "0" // wie das Hauptprogramm: JJ.MMTT.HHMM
    private var jetzt: Double { ProcessInfo.processInfo.systemUptime }

    // MARK: Eigenes Protokoll (docs/diagnose.md)

    private static let protokolldatei = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("protokoll.txt")
    private static let vorn = "vorn" // gesetzt, solange die App vorn ist: Steht es beim Start noch da, endete sie unerwartet
    private var protokollStand = 0
    private var letzteAntwort = 200  // denselben Fehler nicht bei jedem Versuch vermerken
    private lazy var protokoll: Geraeteprotokoll = {
        let alt = (try? String(contentsOf: Self.protokolldatei, encoding: .utf8))?.split(separator: "\n").map(String.init) ?? []
        let form = DateFormatter()
        form.locale = Locale(identifier: "en_US_POSIX")
        form.dateFormat = "yyyy-MM-dd HH:mm:ss"
        let p = Geraeteprotokoll(Int(Date().timeIntervalSince1970 * 100), alt) { form.string(from: Date()) }
        if UserDefaults.standard.bool(forKey: Self.vorn) { p.vermerke("ABSTURZ oder leerer Akku: Die App endete unerwartet") }
        p.vermerke("App \(fassung) gestartet, iOS \(UIDevice.current.systemVersion), \(UIDevice.current.model)")
        return p
    }()

    private func sichereProtokoll() {
        guard protokoll.stand != protokollStand else { return }
        protokollStand = protokoll.stand
        try? FileManager.default.createDirectory(at: Self.protokolldatei.deletingLastPathComponent(), withIntermediateDirectories: true)
        try? protokoll.ungesendet().joined(separator: "\n").write(to: Self.protokolldatei, atomically: true, encoding: .utf8)
    }

    func imHintergrund() {
        UserDefaults.standard.set(false, forKey: Self.vorn)
        protokoll.vermerke("Im Hintergrund")
        sichereProtokoll()
    }

    // MARK: Aufbau

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = UIColor(named: "Grund")
        saal.frame = view.bounds
        saal.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(saal)
        let tipp = UITapGestureRecognizer(target: self, action: #selector(getippt))
        tipp.cancelsTouchesInView = false
        tipp.delegate = self
        view.addGestureRecognizer(tipp)

        let nc = NotificationCenter.default
        for n in [UIDevice.batteryLevelDidChangeNotification, UIDevice.batteryStateDidChangeNotification] {
            nc.addObserver(self, selector: #selector(meldeAkku), name: n, object: nil)
        }
        ablage.raeumeAuf(Date())
        pinFeld(text("pin"))(pinfeld)
        pinfeld.placeholder = nil
        pinfeld.accessibilityLabel = text("pin")
        pinfeld.textAlignment = .center
        pinfeld.layer.borderWidth = 2
        pinfeld.layer.cornerRadius = 16
        pinfeld.heightAnchor.constraint(equalToConstant: 80).isActive = true
        pinfeld.addAction(UIAction { [weak self] _ in
            if let self, self.meldungFehler, self.pinfeld.hasText { self.setzeMeldung("") }
        }, for: .editingChanged)

        zentrale = Zentrale(self, geheimnis: Einstellungen.geheimnis(), name: einstellungen.name, besitzer: einstellungen.besitzer,
                            geloest: einstellungen.geloest, laufend: einstellungen.wertung, jetzt: jetzt, protokoll: protokoll)
        netz.gefunden = { [weak self] r in self.map { $0.zentrale.gefunden(r, $0.jetzt) } }
        netz.verschwunden = { [weak self] in self?.zentrale.verschwunden($0) }
        netz.getrennt = { [weak self] r in self.map { $0.zentrale.getrennt(r, $0.jetzt) } }
        netz.nachricht = { [weak self] r, n in self.map { $0.zentrale.nachricht(r, n, $0.jetzt) } }
        netz.offen = { [weak self] r in
            guard let self else { return }
            self.zentrale.offen(r, self.jetzt)
            if !self.einstellungen.eingerichtet { self.einstellungen.eingerichtet = true; self.haltFest() }
        }
        if let r = zentrale.wertung { oeffneWertung(r, nil) } else { zeigeStart() } // nach einem Neustart auch ohne Turnierrechner weiter
        if let r = einstellungen.vonHand { zentrale.gefunden(r, jetzt) }
        puls = Timer.scheduledTimer(withTimeInterval: pulsZeit, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.schlage() } }
    }

    // Wischen vom Rand wirkt erst beim zweiten Mal: Schutz vor dem versehentlichen Verlassen ohne Sperre.
    override var preferredScreenEdgesDeferringSystemGestures: UIRectEdge { .all }

    override var preferredStatusBarStyle: UIStatusBarStyle { maske.map { $0.dunkel || !$0.aufBuehne ? .lightContent : .darkContent } ?? .default }

    func imVordergrund() {
        UserDefaults.standard.set(true, forKey: Self.vorn)
        haltFest()
        // Im Hintergrund hält iOS alles an; die alten Verbindungen erkennt der nächste Takt als getrennt.
        sucheAb = jetzt
        ohneRechnerAb = nil
        netz.schliesseFreie()
        netz.leseWlan()
        netz.sucheNeu()
        wertung?.gleicheAb()
        zeigeStart()
    }

    override func viewDidAppear(_ animated: Bool) {
        super.viewDidAppear(animated)
        view.window?.tintColor = UIColor { Stil(dunkel: $0.userInterfaceStyle == .dark, em: 18).aktion } // Dialoge des Systems
    }
    override func viewDidLayoutSubviews() { super.viewDidLayoutSubviews(); zeigeStart() } // nach dem Drehen
    override func traitCollectionDidChange(_ vorher: UITraitCollection?) { super.traitCollectionDidChange(vorher); zeigeStart() }

    private func schlage() {
        if zentrale.verbunden { sucheAb = jetzt } else if jetzt - sucheAb > 30 { sucheAb = jetzt; netz.sucheNeu() }
        zentrale.takt(jetzt)
        sichereProtokoll()
    }

    /// Sperrt ab der ersten geglückten Verbindung, danach bei jedem Start der App.
    private func haltFest() {
        guard !freigegeben, einstellungen.eingerichtet, einstellungen.sperren, UIApplication.shared.applicationState == .active else { return }
        Sperre.setze(true) { [weak self] gelungen in
            guard let self, !gelungen, !Sperre.aktiv, !self.hinweisGezeigt, self.presentedViewController == nil else { return }
            self.hinweisGezeigt = true
            self.meldung(text("sperre_hand_titel"), text("sperre_hand"))
        }
    }

    // MARK: Geste und Menü

    func gestureRecognizer(_ g: UIGestureRecognizer, shouldRecognizeSimultaneouslyWith andere: UIGestureRecognizer) -> Bool { true }

    @objc private func getippt(_ g: UITapGestureRecognizer) {
        let p = g.location(in: view)
        let rand = view.safeAreaInsets
        let drin = p.x < rand.left + Eckgeste.ecke && p.y < rand.top + Eckgeste.ecke
        guard geste.tipp(inEcke: drin, jetzt), presentedViewController == nil else { return }
        if freigegeben { zeigeMenue() } else { fragePin(nil) }
    }

    private func fragePin(_ hinweis: String?) {
        let a = UIAlertController(title: text("pin_eingeben"), message: hinweis, preferredStyle: .alert)
        a.addTextField(configurationHandler: pinFeld(text("pin")))
        a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel))
        a.addAction(UIAlertAction(title: text("weiter"), style: .default) { [weak self, weak a] _ in
            guard let self else { return }
            let warten = self.bremse.wartezeit(self.jetzt)
            if warten > 0 { self.fragePin(text("pin_warten", warten)); return }
            if a?.textFields?.first?.text == freigabePin {
                self.bremse.richtig()
                self.freigegeben = true
                self.zeigeMenue()
            } else {
                self.bremse.falsch(self.jetzt)
                let pause = self.bremse.wartezeit(self.jetzt)
                self.fragePin(pause > 0 ? text("pin_warten", pause) : text("pin_falsch"))
            }
        })
        present(a, animated: true)
    }

    private func zeigeMenue() {
        let a = UIAlertController(title: text("menue"), message: nil, preferredStyle: .alert)
        func punkt(_ s: String, _ tu: @escaping () -> Void) {
            a.addAction(UIAlertAction(title: text(s), style: .default) { _ in tu() })
        }
        punkt(wertung == nil ? "m_zu" : "m_weiter") { [weak self] in self?.zurueckZurWertung() }
        if zentrale.wertung != nil {
            punkt("m_verlassen") { [weak self] in self?.frageVerlassen() }
        }
        if uebt {
            punkt("m_training_ende") { [weak self] in self?.zurueckZurWertung(); self?.verlasseWertung("") }
        }
        if zentrale.bindung.besitzer != nil {
            punkt("m_loesen") { [weak self] in self.map { $0.zentrale.loeseBindung($0.jetzt); $0.zurueckZurWertung() } }
        }
        punkt("m_adresse") { [weak self] in self?.frageAdresse(text("adresse_text"), nil) }
        if Netz.wlanNameMoeglich && standort.authorizationStatus == .notDetermined {
            punkt("m_wlan") { [weak self] in self?.standort.requestWhenInUseAuthorization(); self?.zurueckZurWertung() }
        }
        if einstellungen.sperren {
            punkt("m_ohne") { [weak self] in self?.loese { self?.einstellungen.sperren = false; self?.zurueckZurWertung() } }
            // iOS lässt keine App sich selbst beenden: freigeben, dann geht es wie gewohnt hinaus.
            punkt("m_freigeben") { [weak self] in self?.loese { self?.meldung(text("frei_titel"), text("frei")) } }
        } else {
            punkt("m_mit") { [weak self] in self?.einstellungen.sperren = true; self?.zurueckZurWertung() }
        }
        present(a, animated: true)
    }

    private func loese(_ danach: @escaping () -> Void) {
        Sperre.setze(false) { [weak self] gelungen in
            if gelungen { danach() } else { self?.freigegeben = false; self?.meldung(text("loesen_hand_titel"), text("loesen_hand")) }
        }
    }

    /// Kamera für den QR-Film: gefragt wird erst beim Tippen auf „Wertung vom anderen Digi holen“.
    private func erbitteKamera(_ fertig: @escaping (Bool) -> Void) {
        guard AVCaptureDevice.default(for: .video) != nil else { fertig(false); return }
        let stand = AVCaptureDevice.authorizationStatus(for: .video)
        if stand != .notDetermined { fertig(stand == .authorized); return }
        Sperre.setze(false) { _ in // die Nachfrage von iOS soll nicht an der gesperrten App scheitern
            AVCaptureDevice.requestAccess(for: .video) { ja in
                DispatchQueue.main.async { [weak self] in self?.haltFest(); fertig(ja) }
            }
        }
    }

    private func zurueckZurWertung() {
        freigegeben = false
        haltFest()
    }

    private func pinFeld(_ hinweis: String) -> (UITextField) -> Void {
        { f in
            f.placeholder = hinweis
            f.keyboardType = .numberPad
            f.isSecureTextEntry = true
            f.textContentType = .oneTimeCode // sonst bietet iOS an, die PIN als Passwort zu speichern
        }
    }

    private func frageVerlassen() {
        let a = UIAlertController(title: text("m_verlassen"), message: text("verlassen_frage"), preferredStyle: .alert)
        a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel) { [weak self] _ in self?.zurueckZurWertung() })
        a.addAction(UIAlertAction(title: text("verlassen"), style: .destructive) { [weak self] _ in self?.zurueckZurWertung(); self?.verlasseWertung("") })
        present(a, animated: true)
    }

    private func frageAdresse(_ erklaerung: String, _ bisher: String?) {
        let a = UIAlertController(title: text("m_adresse"), message: erklaerung, preferredStyle: .alert)
        let alt = einstellungen.vonHand.map { "\($0.adresse):\($0.p)" }
        a.addTextField { f in
            f.placeholder = text("adresse_beispiel")
            f.text = bisher ?? alt
            f.keyboardType = .numbersAndPunctuation
            f.autocorrectionType = .no
        }
        a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel) { [weak self] _ in self?.zurueckZurWertung() })
        a.addAction(UIAlertAction(title: text("verbinden"), style: .default) { [weak self, weak a] _ in
            guard let self else { return }
            let eingabe = a?.textFields?.first?.text ?? ""
            if eingabe.trimmingCharacters(in: .whitespaces).isEmpty { self.einstellungen.vonHand = nil; self.zurueckZurWertung(); return }
            guard let ziel = Adresse.lies(eingabe) else { self.frageAdresse(text("adresse_ungueltig"), eingabe); return }
            self.netz.frage(ziel) { [weak self] r in
                guard let self else { return }
                guard let r else {
                    if self.presentedViewController == nil { self.frageAdresse(text("nicht_erreichbar_text", "\(ziel.host):\(ziel.port)"), eingabe) }
                    return
                }
                self.einstellungen.vonHand = r
                self.zentrale.gefunden(r, self.jetzt)
                self.zurueckZurWertung()
            }
        })
        present(a, animated: true)
    }

    // MARK: Zentrale -> Netz, Speicher, Bildschirm

    func verbinde(_ r: Rechner) { netz.verbinde(r) }
    func trenne(_ r: Rechner) { netz.trenne(r) }
    func sende(_ r: Rechner, _ n: Nachricht) { netz.sende(r, n) }
    func merkeBindung(_ b: Besitzer?, _ geloest: Set<String>) { einstellungen.besitzer = b; einstellungen.geloest = geloest }
    func merkeName(_ name: String) { einstellungen.name = name }
    func merkeWertung(_ r: Rechner?) { einstellungen.wertung = r }
    func holeAuftrag() { wertung?.gleicheAb() }

    func geraet() -> Nachricht {
        let g = UIDevice.current
        return [
            "system": "\(g.systemName) \(g.systemVersion), \(g.model)", "app": fassung,
            "ip": Netz.ip, "wlan": netz.wlan, "signal": -1, // iOS verrät die Empfangsstärke keiner App
            "akku": g.batteryLevel < 0 ? -1 : Int(g.batteryLevel * 100), "laedt": g.batteryState == .charging || g.batteryState == .full,
        ]
    }

    func oeffneWertung(_ r: Rechner, _ schein: String?) {
        let w = oeffneMaske(ablage, rechner: r.k, geraet: geraetename(Einstellungen.geheimnis(), r.k), training: false) { [weak self] methode, pfad, koerper, sitzung, fertig in
            guard let self else { return }
            self.netz.anfrage(self.zentrale.aktuell(r), methode, pfad, koerper, sitzung) { [weak self] a in
                if let self {
                    if a.status != 200 && a.status != self.letzteAntwort {
                        self.protokoll.vermerke("\(methode) \(pfad.prefix { $0 != "?" }): \(a.status)" + (a.fremd ? ", fremder Rechner" : ""))
                    }
                    self.letzteAntwort = a.status
                }
                fertig(a)
            }
        }
        Altspeicher.hole(zentrale.aktuell(r), ablage) { [weak self] in if self?.wertung === w { w.starte(schein) } }
    }

    private func oeffneUebung(_ x: Uebung) {
        guard wertung == nil else { return }
        let rechner = Uebungsrechner(x)
        oeffneMaske(Uebungsablage(), rechner: "training", geraet: "training", training: true) { _, pfad, koerper, _, fertig in
            DispatchQueue.main.async { fertig(rechner.antworte(pfad, koerper, ProcessInfo.processInfo.systemUptime)) }
        }.starte("training")
    }

    private func oeffneMaske(_ ablage: Ablage, rechner: String, geraet: String, training: Bool, _ sende: @escaping Wirt.Sender) -> Wertung {
        raeumeMaske() // eine Übung weicht der echten Wertung
        pinfeld.text = ""
        pinfeld.resignFirstResponder()
        setzeMeldung("")
        gezeigt = nil
        entferneDecke()
        let geraetesprache = Locale.preferredLanguages.first.map { String($0.prefix(2)) } ?? "de"
        let u = Wirt(self, geraetesprache == "de" ? "de" : "en", sende)
        let w = Wertung(u, ablage, rechner: rechner, geraet: geraet, geraetesprache: geraetesprache, training: training)
        let m = Maske(w, texte, einstellungen, saal) { [weak self] in self?.erbitteKamera($0) }
        wirt = u
        wertung = w
        maske = m
        m.frame = view.bounds
        m.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(m)
        meldeAkku()
        let neu = Timer(timeInterval: 0.25, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.wertung?.takt() } }
        RunLoop.main.add(neu, forMode: .common) // auch beim Rollen
        takt = neu
        return w
    }

    /// Die Seite der App für eine Wertung: Uhr, Netz, Bildschirm.
    @MainActor private final class Wirt: Wertungsumgebung {
        private weak var h: HauptController?
        typealias Sender = (String, String, Nachricht?, String?, @escaping (Antwort) -> Void) -> Void
        private let sprache: String
        private let sende: Sender
        init(_ h: HauptController, _ sprache: String, _ sende: @escaping Sender) { self.h = h; self.sprache = sprache; self.sende = sende }
        var jetzt: Double { ProcessInfo.processInfo.systemUptime }
        func anfrage(_ methode: String, _ pfad: String, _ koerper: Nachricht?, _ sitzung: String?, _ fertig: @escaping (Antwort) -> Void) {
            sende(methode, pfad, koerper, sitzung, fertig)
        }
        func zeichne() { h?.maske?.zeichne() }
        func frage(_ f: Rueckfrage) { h?.maske?.frage(f) }
        func zurStartseite(_ satz: Satz?) {
            let t = satz.flatMap { x in h?.texte.text(sprache, x) } ?? ""
            DispatchQueue.main.async { [self] in if h?.wirt === self { h?.verlasseWertung(t) } } // die Wertung ist noch mitten in ihrer Arbeit
        }
    }

    func pinErgebnis(_ e: PinErgebnis) {
        pinfeld.text = ""
        switch e {
        case .warten(let sekunden): setzeMeldung(text("pin_warten", sekunden), fehler: true)
        case .niemand: setzeMeldung(text("pin_niemand"), fehler: true)
        case .falsch: setzeMeldung(text("pin_unbekannt"), fehler: true)
        case .einer: break
        case .mehrere(let treffer):
            setzeMeldung("")
            let a = UIAlertController(title: text("wo_werten"), message: nil, preferredStyle: .alert)
            for t in treffer {
                a.addAction(UIAlertAction(title: ([t.name] + t.turniere).joined(separator: ", "), style: .default) { [weak self] _ in
                    self.map { $0.zentrale.beginne(t, $0.jetzt) }
                })
            }
            a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel))
            present(a, animated: true)
        }
    }

    private func gibPin() {
        let pin = (pinfeld.text ?? "").trimmingCharacters(in: .whitespaces)
        guard !pin.isEmpty else { return }
        setzeMeldung(text("pin_prueft"))
        zentrale.pin(pin, jetzt)
    }

    // MARK: Startseite

    func zeigeStart() {
        guard let zentrale, zentrale.wertung == nil else { return }
        let b = zentrale.startbild(jetzt)
        if b.turniere.contains(where: { !schonFrei.contains($0) }) { training = false } // neu freigegeben: jetzt wird ernsthaft gewertet
        schonFrei.removeAll { !b.turniere.contains($0) }
        guard wertung == nil, view.bounds.width > 0 else { return } // eine Übung läuft zu Ende
        let ip = Netz.ip
        if !b.rechner.isEmpty { ohneRechnerAb = nil } else if ohneRechnerAb == nil { ohneRechnerAb = jetzt }
        let vergeblich = ohneRechnerAb.map { jetzt - $0 >= geduld } ?? false
        let s = stil()
        // Die Übersicht hängt nicht an der Suche: Sie soll beim Rollen nicht neu entstehen.
        let neu = training ? Anzeige(b: Startbild(wr: nil, turniere: [], rechner: [], fest: nil, name: ""), ip: "", vergeblich: false, training: true, dunkel: s.dunkel, em: s.em, flaeche: view.bounds.size)
            : Anzeige(b: b, ip: ip, vergeblich: vergeblich, training: false, dunkel: s.dunkel, em: s.em, flaeche: view.bounds.size)
        if neu == gezeigt && decke != nil { zeigeTastatur(); return }
        let hatteFeld = pinfeld.window != nil
        let tippt = pinfeld.isFirstResponder
        let vorher = gezeigt
        gezeigt = neu
        if training { zeigeUebersicht(s); return }
        // Das Paar steht frei im Saal, solange es nichts zu lesen oder einzugeben gibt, auch wenn kein Turnierrechner gefunden wird.
        // Das Licht sagt dasselbe wie der Text: kühl sucht, aus heißt nichts gefunden, warm verbunden.
        let seite = Startseite(s, gross: b.wr == nil && b.turniere.isEmpty, flaeche: view.bounds.size, saal: saal,
                               licht: !b.rechner.isEmpty ? .warm : vergeblich ? .aus : .kalt, kopfzeile: (b.rechner + [fassung]).joined(separator: "\n"))
        let satz = text(!b.rechner.isEmpty ? "wartet" : vergeblich ? "kein_rechner" : "sucht")
        func titel(_ x: String, _ farbe: UIColor? = nil) -> UILabel {
            let l = seite.text(x, Grad.gross, farbe ?? s.tinte, true)
            l.accessibilityTraits = .header
            return l
        }
        func erklaere(_ x: String) { seite.dazu(seite.text(text(x), Grad.text, s.leise), 1) }
        // Jedes Mal neu und nie im UIStackView verborgen: Dort bliebe er danach ohne Höhe.
        hinweis = seite.text("", Grad.text, s.leise)
        pinfeld.removeFromSuperview()
        if let wr = b.wr {
            seite.dazu(seite.text(text("digi_von"), Grad.klein, s.leise))
            seite.dazu(titel(wr))
            if !b.rechner.isEmpty { erklaere("wartet_wr") } else { seite.dazu(seite.text(satz, Grad.text, vergeblich ? s.warn : s.tinte, true), 1) }
        } else if b.turniere.isEmpty {
            seite.dazu(titel(satz, vergeblich ? s.warn : s.tinte))
            if !b.rechner.isEmpty { erklaere("wartet_hinweis") }
        }
        if b.turniere.isEmpty && b.rechner.isEmpty {
            if vergeblich { erklaere("suche_weiter") }
            seite.dazu(Laufstreifen(s), 2)
        }
        if !b.turniere.isEmpty && b.wr == nil {
            seite.dazu(titel(text("pin_wr")))
            pinfeld.font = .systemFont(ofSize: s.e(Grad.gross), weight: .semibold)
            pinfeld.textColor = s.tinte
            pinfeld.backgroundColor = s.eingabe
            seite.dazu(pinfeld, 2)
            setzeMeldung(meldungstext, fehler: meldungFehler)
            seite.dazu(hinweis, 1)
            seite.dazu(knopf(s, .haupt, 3.1, text("weiter")) { [weak self] in self?.gibPin() }, 2)
        }
        // Immer erreichbar; neben der PIN-Eingabe klein und weit weg von „Weiter“.
        if b.turniere.isEmpty { seite.dazu(knopf(s, .normal, 3.1, text("training")) { [weak self] in self?.oeffneTraining(b) }, 2) }
        for t in b.turniere { seite.turnier(t.name, [t.flaeche, t.rechner].filter { !$0.isEmpty }.joined(separator: ", ")) }
        if !b.turniere.isEmpty { seite.unterListe(knopf(s, .schlicht, 2.7, text("training")) { [weak self] in self?.oeffneTraining(b) }) }
        if pinfeld.superview == nil && meldungFehler { meldungstext = ""; meldungFehler = false } // galt der PIN
        setzeMeldung(meldungstext, fehler: meldungFehler)
        if hinweis.superview == nil && !meldungstext.isEmpty { seite.dazu(hinweis, 1) }

        var rechner = b.rechner.map { $0 == b.fest ? text("fest_an", $0) : $0 }
        if let fest = b.fest, !b.rechner.contains(fest) { rechner.insert(text("fest_weg", fest), at: 0) }
        if !rechner.isEmpty { seite.angabe(text("z_rechner"), rechner.joined(separator: "\n"), punkt: !b.rechner.isEmpty) }
        else if vergeblich { seite.angabe(text("z_rechner"), text("nicht_gefunden"), farbe: s.warn) }
        else { seite.angabe(text("z_rechner"), text("noch_keiner")) }
        seite.angabe(text("z_version"), fassung)
        seite.angabe(text("z_ip"), ip.isEmpty ? "–" : ip)
        seite.angabe(text("z_digi"), b.name.isEmpty ? zentrale.digi : "\(b.name) (\(zentrale.digi))")

        zeige(seite)
        tastaturFaellig = pinfeld.superview != nil && (tippt || !hatteFeld || tastaturFaellig)
        zeigeTastatur()
        if let vorher, vorher.b.rechner.isEmpty != b.rechner.isEmpty || vorher.vergeblich != vergeblich { UIAccessibility.post(notification: .announcement, argument: satz) }
    }

    private func oeffneTraining(_ b: Startbild) {
        training = true
        schonFrei = b.turniere
        pinfeld.text = ""
        pinfeld.resignFirstResponder()
        setzeMeldung("")
        zeigeStart()
    }

    /// Trainingsmodus: je Wertungsmodus eine Übung. Nach der Unterschrift geht es hierher zurück.
    private func zeigeUebersicht(_ s: Stil) {
        let sprache = Bundle.main.preferredLocalizations.first?.hasPrefix("en") == true ? "en" : "de"
        let seite = Startseite(s, gross: false, flaeche: view.bounds.size, saal: saal, licht: .warm, kopfzeile: "", mitDaten: false)
        seite.dazu(knopf(s, .normal, 3.1, text("training_zurueck"), bild: "chevron.left") { [weak self] in self?.training = false; self?.zeigeStart() })
        let titel = seite.text(text("training"), Grad.gross, s.tinte, true)
        titel.accessibilityTraits = .header
        seite.dazu(titel, 2)
        seite.dazu(seite.text(text("training_text"), Grad.text, s.leise), 1)
        for (i, x) in uebungen.enumerated() {
            let k = knopf(s, .haupt, 3.8, "") { [weak self] in self?.oeffneUebung(x) }
            k.beschrifte(texte.name(sprache, x.name, x.nameEn), klein: texte.name(sprache, x.hinweis, x.hinweisEn))
            seite.dazu(k, i == 0 ? 2 : 1)
        }
        zeige(seite)
        UIAccessibility.post(notification: .screenChanged, argument: titel)
    }

    private func knopf(_ s: Stil, _ art: Knopf.Art, _ hoch: Double, _ titel: String, bild: String? = nil, _ tu: @escaping () -> Void) -> Knopf {
        let k = Knopf(s, art, hoch: hoch, titel, bild: bild, tu)
        k.heightAnchor.constraint(greaterThanOrEqualToConstant: s.e(hoch)).isActive = true
        return k
    }

    private func zeige(_ seite: Startseite) {
        entferneDecke()
        seite.frame = view.bounds
        seite.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(seite)
        decke = seite
    }

    /// Mit dem PIN-Feld geht die Tastatur auf, aber nicht über einem Dialog. Wer sie schließt, bekommt sie erst mit dem nächsten Feld wieder.
    private func zeigeTastatur() {
        guard tastaturFaellig, pinfeld.window != nil, presentedViewController == nil else { return }
        tastaturFaellig = false
        pinfeld.becomeFirstResponder()
    }

    /// Rückmeldung zur PIN oder aus der Wertung; ohne sie steht unter dem PIN-Feld, woher die PIN kommt.
    private func setzeMeldung(_ t: String, fehler: Bool = false) {
        let neu = t != meldungstext
        meldungstext = t
        meldungFehler = fehler
        let s = stil()
        hinweis.text = !t.isEmpty ? t : pinfeld.superview != nil ? text("pin_hinweis") : ""
        hinweis.textColor = fehler ? s.warn : t.isEmpty ? s.leise : s.tinte
        pinfeld.layer.borderColor = (fehler ? s.warn : s.aktion).cgColor
        if neu && !t.isEmpty { UIAccessibility.post(notification: .announcement, argument: t) }
    }

    /// Farben und Maß der Startseite; die Maske hat ihren eigenen Stil („Aa“).
    private func stil() -> Stil {
        let mass = UIFontMetrics.default.scaledValue(for: 100, compatibleWith: traitCollection) / 100
        return Stil(dunkel: traitCollection.userInterfaceStyle == .dark, em: 18 * min(1.3, max(1, mass)))
    }

    private func verlasseWertung(_ meldung: String) {
        guard wertung != nil else { return }
        let uebung = uebt
        raeumeMaske()
        gezeigt = nil
        setNeedsStatusBarAppearanceUpdate()
        setzeMeldung(meldung)
        if uebung { zeigeStart() } else { zentrale.zurueck(jetzt) }
    }

    private func raeumeMaske() {
        wertung?.schliesse()
        takt?.invalidate()
        takt = nil
        maske?.beende()
        maske?.removeFromSuperview()
        maske = nil
        wertung = nil
        wirt = nil
    }

    @objc private func meldeAkku() {
        let g = UIDevice.current
        wertung?.akku = g.batteryLevel < 0 ? nil : (Int((g.batteryLevel * 100).rounded()), g.batteryState == .charging || g.batteryState == .full)
    }

    // MARK: Bausteine

    private func meldung(_ titel: String?, _ inhalt: String) {
        let a = UIAlertController(title: titel, message: inhalt, preferredStyle: .alert)
        a.addAction(UIAlertAction(title: text("ok"), style: .default))
        present(a, animated: true)
    }

    private func entferneDecke() {
        decke?.removeFromSuperview()
        decke = nil
    }
}
