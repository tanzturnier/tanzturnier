import CoreLocation
import UIKit
import WebKit

func text(_ schluessel: String, _ werte: CVarArg...) -> String {
    String(format: NSLocalizedString(schluessel, comment: ""), arguments: werte)
}

/// Startseite und Hülle um die Digi-Seite des Turnierrechners: verbinden, festhalten, wach halten. Gewertet wird in der Seite selbst.
final class HauptController: UIViewController, WKNavigationDelegate, WKScriptMessageHandler, UIGestureRecognizerDelegate, Umgebung {
    private let einstellungen = Einstellungen()
    private var web: WKWebView!
    private var decke: UIView?         // liegt über der Webseite: Startseite oder Verbindungsfehler
    private let netz = Netz()
    private var zentrale: Zentrale!
    private var schein: String?        // für die nächste Anmeldung der Seite, danach verbraucht
    private var gezeigt: Startbild?    // steht gerade auf der Startseite
    private var pinfeld = UITextField() // bleibt beim Neuzeichnen erhalten: Es wird gerade getippt
    private var hinweis = UILabel()
    private var fuss = UILabel()
    private var puls: Timer?
    private var sucheAb = 0.0
    private let standort = CLLocationManager()
    private var freigegeben = false    // Turnierleitung hat die PIN eingegeben, bis „Zurück zur Wertung“
    private var geladen = false
    private var ladefehler = false
    private var hinweisGezeigt = false // Geführter Zugriff: einmal je Start erklären
    private var bremse = Versuchsbremse()
    private var geste = Eckgeste()
    private var nochmal: Timer?
    private var frist: Timer?
    private var jetzt: Double { ProcessInfo.processInfo.systemUptime }

    // MARK: Aufbau

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .systemBackground
        let k = WKWebViewConfiguration()
        let fassung = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "0"
        k.applicationNameForUserAgent = "TanzturnierDigi/\(fassung) (iOS)"
        k.userContentController.add(self, name: "zurStartseite") // geladen wird nur der Turnierrechner mit dem erwarteten Zertifikat
        web = WKWebView(frame: view.bounds, configuration: k)
        web.navigationDelegate = self
        web.allowsBackForwardNavigationGestures = false
        web.allowsLinkPreview = false
        web.isOpaque = false
        web.backgroundColor = .systemBackground
        web.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(web)
        NSLayoutConstraint.activate([
            web.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor),
            web.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            web.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            web.trailingAnchor.constraint(equalTo: view.trailingAnchor),
        ])
        let tipp = UITapGestureRecognizer(target: self, action: #selector(getippt))
        tipp.cancelsTouchesInView = false
        tipp.delegate = self
        view.addGestureRecognizer(tipp)

        let nc = NotificationCenter.default
        for n in [UIDevice.batteryLevelDidChangeNotification, UIDevice.batteryStateDidChangeNotification] {
            nc.addObserver(self, selector: #selector(meldeAkku), name: n, object: nil)
        }
        hinweis = zeile("", .body)
        fuss = zeile("", .footnote)
        pinFeld(text("pin"))(pinfeld)
        pinfeld.borderStyle = .roundedRect
        pinfeld.textAlignment = .center
        pinfeld.font = .preferredFont(forTextStyle: .title1)
        pinfeld.heightAnchor.constraint(greaterThanOrEqualToConstant: 56).isActive = true

        zentrale = Zentrale(self, geheimnis: Einstellungen.geheimnis(), name: einstellungen.name, besitzer: einstellungen.besitzer,
                            geloest: einstellungen.geloest, laufend: einstellungen.wertung, jetzt: jetzt)
        netz.gefunden = { [weak self] r in self.map { $0.zentrale.gefunden(r, $0.jetzt) } }
        netz.verschwunden = { [weak self] in self?.zentrale.verschwunden($0) }
        netz.getrennt = { [weak self] r in self.map { $0.zentrale.getrennt(r, $0.jetzt) } }
        netz.nachricht = { [weak self] r, n in self.map { $0.zentrale.nachricht(r, n, $0.jetzt) } }
        netz.offen = { [weak self] r in
            guard let self else { return }
            self.zentrale.offen(r, self.jetzt)
            if !self.einstellungen.eingerichtet { self.einstellungen.eingerichtet = true; self.haltFest() }
        }
        if zentrale.wertung == nil { zeigeStart() } else { lade() }
        if let r = einstellungen.vonHand { zentrale.gefunden(r, jetzt) }
        puls = Timer.scheduledTimer(withTimeInterval: pulsZeit, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.schlage() } }
    }

    // Wischen vom Rand wirkt erst beim zweiten Mal: Schutz vor dem versehentlichen Verlassen ohne Sperre.
    override var preferredScreenEdgesDeferringSystemGestures: UIRectEdge { .all }

    func imVordergrund() {
        haltFest()
        // Im Hintergrund hält iOS alles an; die alten Verbindungen erkennt der nächste Takt als getrennt.
        sucheAb = jetzt
        netz.leseWlan()
        netz.sucheNeu()
    }

    private func schlage() {
        if zentrale.verbunden { sucheAb = jetzt } else if jetzt - sucheAb > 30 { sucheAb = jetzt; netz.sucheNeu() }
        zentrale.takt(jetzt)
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
        punkt(zentrale.wertung == nil ? "m_zu" : "m_weiter") { [weak self] in self?.zurueckZurWertung() }
        if zentrale.wertung != nil {
            punkt("m_neuladen") { [weak self] in self?.zurueckZurWertung(); self?.lade() }
            punkt("m_verlassen") { [weak self] in self?.frageVerlassen() }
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
        a.addAction(UIAlertAction(title: text("verlassen"), style: .destructive) { [weak self] _ in self?.zurueckZurWertung(); self?.verlasseSeite("") })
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
    func holeAuftrag() { if geladen { web.evaluateJavaScript("if (typeof abgleich === 'function') { abgleich(); } null") } }

    func geraet() -> Nachricht {
        let g = UIDevice.current
        return [
            "system": "\(g.systemName) \(g.systemVersion), \(g.model)", "app": Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "0",
            "ip": Netz.ip, "wlan": netz.wlan, "signal": -1, // iOS verrät die Empfangsstärke keiner App
            "akku": g.batteryLevel < 0 ? -1 : Int(g.batteryLevel * 100), "laedt": g.batteryState == .charging || g.batteryState == .full,
        ]
    }

    func oeffneSeite(_ r: Rechner, _ schein: String?) {
        pinfeld.text = ""
        pinfeld.resignFirstResponder()
        hinweis.text = ""
        self.schein = schein
        ladefehler = false
        lade()
    }

    func pinErgebnis(_ e: PinErgebnis) {
        pinfeld.text = ""
        switch e {
        case .warten(let sekunden): hinweis.text = text("pin_warten", sekunden)
        case .niemand: hinweis.text = text("pin_niemand")
        case .falsch: hinweis.text = text("pin_unbekannt")
        case .einer: break
        case .mehrere(let treffer):
            hinweis.text = ""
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
        hinweis.text = text("pin_prueft")
        zentrale.pin(pin, jetzt)
    }

    // MARK: Startseite

    func zeigeStart() {
        guard let zentrale, zentrale.wertung == nil else { return }
        let ip = Netz.ip
        fuss.text = text("fuss", zentrale.digi, ip.isEmpty ? "–" : ip, netz.wlan.isEmpty ? "–" : netz.wlan) + "\n" + text("menue_hinweis")
        let b = zentrale.startbild(jetzt)
        if b == gezeigt && decke != nil { return }
        let tippt = pinfeld.isFirstResponder
        gezeigt = b
        var teile: [UIView] = []
        if let wr = b.wr {
            let name = zeile(wr, .largeTitle)
            name.font = UIFontMetrics(forTextStyle: .largeTitle).scaledFont(for: .boldSystemFont(ofSize: 38))
            teile += [zeile(text("digi_von"), .body), name]
        }
        if b.turniere.isEmpty {
            let bild = UIImageView(image: UIImage(named: "Logo"))
            bild.contentMode = .scaleAspectFit
            bild.backgroundColor = .white // dunkelblau, sonst im Dunkelmodus nicht zu sehen
            bild.heightAnchor.constraint(equalToConstant: 260).isActive = true
            teile += [bild, zeile(text(b.rechner.isEmpty ? "sucht" : "wartet"), .title2)]
        } else {
            for t in b.turniere {
                teile.append(zeile(t.name + "\n" + [t.flaeche, t.rechner].filter { !$0.isEmpty }.joined(separator: ", "), .title3))
            }
            if b.wr == nil {
                teile += [zeile(text("pin_wr"), .headline), pinfeld, knopf(text("weiter"), true) { [weak self] in self?.gibPin() }]
            } else { teile.append(zeile(text("wartet_wr"), .body)) }
        }
        teile.append(hinweis)
        if !b.rechner.isEmpty { teile.append(zeile(text("verbunden", b.rechner.joined(separator: ", ")), .subheadline)) }
        if let fest = b.fest { teile.append(zeile(text("fest_bei", fest), .subheadline)) }
        if !b.name.isEmpty { teile.append(zeile(b.name, .title2)) }
        teile.append(fuss)
        zeigeDecke(teile)
        if tippt && pinfeld.window != nil { pinfeld.becomeFirstResponder() }
    }

    private func verlasseSeite(_ meldung: String) {
        guard zentrale.wertung != nil else { return }
        nochmal?.invalidate()
        frist?.invalidate()
        geladen = false
        ladefehler = false
        schein = nil
        gezeigt = nil
        web.loadHTMLString("", baseURL: nil)
        hinweis.text = meldung
        zentrale.zurueck(jetzt)
    }

    /// Ruft die Digi-Seite auf, sobald sie niemanden mehr angemeldet hat (digi.js, appBruecke).
    func userContentController(_ c: WKUserContentController, didReceive m: WKScriptMessage) {
        if geladen { verlasseSeite(m.body as? String ?? "") }
    }

    // MARK: Webseite

    private func lade() {
        nochmal?.invalidate()
        frist?.invalidate()
        guard let a = zentrale.wertung, let url = URL(string: a.seite(Int64(Date().timeIntervalSince1970 * 1000), schein)) else { return }
        if !ladefehler { zeigeDecke([zeile(text("verbinde", zentrale.rechnername(a)), .title3)]) }
        ladefehler = false
        geladen = false
        web.load(URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 8))
        // Auch wenn WebKit gar nichts meldet, etwa bei blockierter Umleitung.
        frist = Timer.scheduledTimer(withTimeInterval: 12, repeats: false) { [weak self] _ in
            MainActor.assumeIsolated {
                guard let self, !self.geladen, !self.ladefehler else { return }
                self.meldeFehler(text("nicht_erreichbar_text", self.zentrale.rechnername(a)))
            }
        }
    }

    private func meldeFehler(_ grund: String) {
        guard zentrale.wertung != nil else { return }
        ladefehler = true
        zeigeDecke([
            zeile(text("nicht_erreichbar"), .title1),
            zeile(grund, .body),
            knopf(text("erneut"), true) { [weak self] in self?.lade() },
            zeile(text("menue_hinweis"), .footnote),
        ])
        nochmal?.invalidate()
        nochmal = Timer.scheduledTimer(withTimeInterval: 3, repeats: false) { [weak self] _ in
            MainActor.assumeIsolated { self?.lade() }
        }
    }

    func webView(_ w: WKWebView, decidePolicyFor aktion: WKNavigationAction) async -> WKNavigationActionPolicy {
        let url = aktion.request.url?.absoluteString ?? ""
        return zentrale.wertung?.gehoertDazu(url) == true || url == "about:blank" ? .allow : .cancel
    }

    /// Das Zertifikat hat der Rechner selbst ausgestellt: nur weiter, wenn es genau das erwartete ist.
    func webView(_ w: WKWebView, respondTo frage: URLAuthenticationChallenge) async -> (URLSession.AuthChallengeDisposition, URLCredential?) {
        guard let trust = frage.protectionSpace.serverTrust, let a = zentrale.wertung else { return (.cancelAuthenticationChallenge, nil) }
        if fingerabdruck(trust) == a.k { return (.useCredential, URLCredential(trust: trust)) }
        meldeFehler(text("fremd", zentrale.rechnername(a)))
        return (.cancelAuthenticationChallenge, nil)
    }

    func webView(_ w: WKWebView, decidePolicyFor antwort: WKNavigationResponse) async -> WKNavigationResponsePolicy {
        guard antwort.isForMainFrame, let h = antwort.response as? HTTPURLResponse, h.statusCode >= 400, let a = zentrale.wertung else { return .allow }
        meldeFehler(text("kein_digi", zentrale.rechnername(a)))
        return .cancel
    }

    func webView(_ w: WKWebView, didFinish navigation: WKNavigation!) {
        guard let a = zentrale.wertung, !ladefehler, !geladen else { return }
        // Kein Fehler, aber eine fremde Seite (z. B. Anmeldung eines Gast-WLANs)?
        w.evaluateJavaScript("typeof abgleich === 'function' && !!document.getElementById('wurzel')") { [weak self] digi, _ in
            guard let self, !self.ladefehler, self.zentrale.wertung == a else { return }
            guard digi as? Bool == true else { self.meldeFehler(text("kein_digi", self.zentrale.rechnername(a))); return }
            self.geladen = true
            self.schein = nil // verbraucht
            self.entferneDecke()
            self.meldeAkku()
        }
    }

    func webView(_ w: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError fehler: Error) { gescheitert(fehler) }
    func webView(_ w: WKWebView, didFail navigation: WKNavigation!, withError fehler: Error) { gescheitert(fehler) }

    private func gescheitert(_ fehler: Error) {
        let f = fehler as NSError
        // Abgebrochen durch uns selbst: neues Laden oder decidePolicyFor.
        if (f.domain == NSURLErrorDomain && f.code == NSURLErrorCancelled) || f.domain == "WebKitErrorDomain" { return }
        guard let a = zentrale.wertung else { return }
        meldeFehler(text("nicht_erreichbar_text", zentrale.rechnername(a)))
    }

    // Speicher knapp oder Absturz der Seite: neu laden, die App selbst läuft weiter.
    func webViewWebContentProcessDidTerminate(_ w: WKWebView) { lade() }

    @objc private func meldeAkku() {
        let g = UIDevice.current
        guard geladen, g.batteryLevel >= 0 else { return }
        let laedt = g.batteryState == .charging || g.batteryState == .full
        web.evaluateJavaScript("if (typeof setzeAkku === 'function') setzeAkku(\(g.batteryLevel), \(laedt))")
    }

    // MARK: Bausteine

    private func meldung(_ titel: String?, _ inhalt: String) {
        let a = UIAlertController(title: titel, message: inhalt, preferredStyle: .alert)
        a.addAction(UIAlertAction(title: text("ok"), style: .default))
        present(a, animated: true)
    }

    private func zeile(_ inhalt: String, _ stil: UIFont.TextStyle) -> UILabel {
        let l = UILabel()
        l.text = inhalt
        l.font = .preferredFont(forTextStyle: stil)
        l.numberOfLines = 0
        l.textAlignment = .center
        return l
    }

    private func knopf(_ titel: String, _ haupt: Bool, _ tu: @escaping () -> Void) -> UIButton {
        var k: UIButton.Configuration = haupt ? .filled() : .bordered()
        k.title = titel
        k.buttonSize = .large
        return UIButton(configuration: k, primaryAction: UIAction { _ in tu() })
    }

    private func zeigeDecke(_ teile: [UIView]) {
        entferneDecke()
        let rolle = UIScrollView()
        rolle.backgroundColor = .systemBackground
        rolle.keyboardDismissMode = .onDrag
        let stapel = UIStackView(arrangedSubviews: teile)
        stapel.axis = .vertical
        stapel.spacing = 16
        rolle.translatesAutoresizingMaskIntoConstraints = false
        stapel.translatesAutoresizingMaskIntoConstraints = false
        rolle.addSubview(stapel)
        view.addSubview(rolle)
        let mitte = stapel.centerYAnchor.constraint(equalTo: rolle.frameLayoutGuide.centerYAnchor)
        mitte.priority = .defaultLow // weicht, wenn der Inhalt höher ist als der Bildschirm
        let breite = stapel.widthAnchor.constraint(equalToConstant: 480)
        breite.priority = .defaultHigh
        NSLayoutConstraint.activate([
            rolle.topAnchor.constraint(equalTo: view.topAnchor),
            rolle.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            rolle.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            rolle.bottomAnchor.constraint(equalTo: view.keyboardLayoutGuide.topAnchor),
            stapel.topAnchor.constraint(greaterThanOrEqualTo: rolle.contentLayoutGuide.topAnchor, constant: 24),
            stapel.bottomAnchor.constraint(equalTo: rolle.contentLayoutGuide.bottomAnchor, constant: -24),
            stapel.centerXAnchor.constraint(equalTo: rolle.frameLayoutGuide.centerXAnchor),
            breite,
            stapel.leadingAnchor.constraint(greaterThanOrEqualTo: rolle.frameLayoutGuide.leadingAnchor, constant: 24),
            rolle.contentLayoutGuide.widthAnchor.constraint(equalTo: rolle.frameLayoutGuide.widthAnchor),
            mitte,
        ])
        decke = rolle
    }

    private func entferneDecke() {
        decke?.removeFromSuperview()
        decke = nil
    }
}
