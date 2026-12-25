import UIKit
import WebKit

func text(_ schluessel: String, _ werte: CVarArg...) -> String {
    String(format: NSLocalizedString(schluessel, comment: ""), arguments: werte)
}

/// Hülle um die Digi-Seite des Turnierrechners: verbinden, festhalten, wach halten. Gewertet wird in der Seite selbst.
final class HauptController: UIViewController, WKNavigationDelegate, UIGestureRecognizerDelegate {
    private let einstellungen = Einstellungen()
    private var web: WKWebView!
    private var decke: UIView?         // liegt über der Webseite: Einrichtung oder Verbindungsfehler
    private var adresse: Adresse?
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
        if let u = einstellungen.ursprung { adresse = Adresse(ursprung: u); lade() } else { zeigeEinrichtung() }
    }

    // Wischen vom Rand wirkt erst beim zweiten Mal: Schutz vor dem versehentlichen Verlassen ohne Sperre.
    override var preferredScreenEdgesDeferringSystemGestures: UIRectEdge { .all }

    func imVordergrund() { haltFest() }

    /// Sperrt, sobald eine PIN gesetzt und ein Turnierrechner gewählt ist, also auch bei jedem Neustart der App.
    private func haltFest() {
        guard !freigegeben, adresse != nil, einstellungen.hatPin, UIApplication.shared.applicationState == .active else { return }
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
        guard geste.tipp(inEcke: drin, jetzt), adresse != nil, presentedViewController == nil else { return }
        if freigegeben || !einstellungen.hatPin { zeigeMenue() } else { fragePin(nil) }
    }

    private func fragePin(_ hinweis: String?) {
        let a = UIAlertController(title: text("pin_eingeben"), message: hinweis, preferredStyle: .alert)
        a.addTextField(configurationHandler: pinFeld(text("pin")))
        a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel))
        a.addAction(UIAlertAction(title: text("weiter"), style: .default) { [weak self, weak a] _ in
            guard let self else { return }
            let warten = self.bremse.wartezeit(self.jetzt)
            if warten > 0 { self.fragePin(text("pin_warten", warten)); return }
            if self.einstellungen.stimmtPin(a?.textFields?.first?.text ?? "") {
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
        let hatPin = einstellungen.hatPin
        let a = UIAlertController(title: text("menue"), message: nil, preferredStyle: .alert)
        func punkt(_ s: String, _ tu: @escaping () -> Void) {
            a.addAction(UIAlertAction(title: text(s), style: .default) { _ in tu() })
        }
        punkt("m_weiter") { [weak self] in self?.zurueckZurWertung() }
        punkt("m_neuladen") { [weak self] in self?.zurueckZurWertung(); self?.lade() }
        punkt("m_rechner") { [weak self] in self?.loese { self?.zeigeEinrichtung() } }
        punkt(hatPin ? "m_pin" : "m_pin_setzen") { [weak self] in self?.legePinFest(nil) }
        if hatPin {
            punkt("m_ohne") { [weak self] in self?.loese { self?.einstellungen.loeschePin(); self?.zurueckZurWertung() } }
            // iOS lässt keine App sich selbst beenden: freigeben, dann geht es wie gewohnt hinaus.
            punkt("m_freigeben") { [weak self] in self?.loese { self?.meldung(text("frei_titel"), text("frei")) } }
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

    // MARK: PIN festlegen

    private func frageSperre() {
        let a = UIAlertController(title: text("sperre_frage"), message: text("sperre_frage_text"), preferredStyle: .alert)
        a.addAction(UIAlertAction(title: text("ohne_sperre"), style: .cancel) { [weak self] _ in self?.einstellungen.ohneSperre = true })
        a.addAction(UIAlertAction(title: text("pin_festlegen"), style: .default) { [weak self] _ in self?.legePinFest(nil) })
        present(a, animated: true)
    }

    private func legePinFest(_ fehler: String?) {
        let a = UIAlertController(title: text("pin_neu"), message: fehler ?? text("pin_neu_text"), preferredStyle: .alert)
        a.addTextField(configurationHandler: pinFeld(text("pin")))
        a.addTextField(configurationHandler: pinFeld(text("pin_wiederholen")))
        a.addAction(UIAlertAction(title: text("abbrechen"), style: .cancel) { [weak self] _ in self?.zurueckZurWertung() })
        a.addAction(UIAlertAction(title: text("speichern"), style: .default) { [weak self, weak a] _ in
            guard let self, let f = a?.textFields, f.count == 2 else { return }
            let pin = f[0].text ?? ""
            if !Pin.formGueltig(pin) { self.legePinFest(text("pin_form")); return }
            if pin != f[1].text { self.legePinFest(text("pin_ungleich")); return }
            self.einstellungen.setzePin(pin)
            self.zurueckZurWertung()
        })
        present(a, animated: true)
    }

    private func pinFeld(_ hinweis: String) -> (UITextField) -> Void {
        { f in
            f.placeholder = hinweis
            f.keyboardType = .numberPad
            f.isSecureTextEntry = true
            f.textContentType = .oneTimeCode // sonst bietet iOS an, die PIN als Passwort zu speichern
        }
    }

    // MARK: Einrichtung

    private func zeigeEinrichtung() {
        nochmal?.invalidate()
        frist?.invalidate()
        freigegeben = false
        // Ohne Adresse sperrt haltFest() nicht. Gespeichert bleibt die alte, bis eine neue Verbindung sie ersetzt.
        adresse = nil
        web.stopLoading()
        let feld = UITextField()
        feld.placeholder = text("adresse_beispiel")
        feld.text = einstellungen.ursprung.map { Adresse(ursprung: $0).anzeige }
        feld.borderStyle = .roundedRect
        feld.keyboardType = .URL
        feld.autocapitalizationType = .none
        feld.autocorrectionType = .no
        feld.font = .preferredFont(forTextStyle: .title3)
        feld.heightAnchor.constraint(greaterThanOrEqualToConstant: 48).isActive = true
        zeigeDecke([
            zeile(text("einrichten_titel"), .title1),
            zeile(text("einrichten_text"), .body),
            knopf(text("qr_scannen"), true) { [weak self] in
                let s = ScannerController()
                s.modalPresentationStyle = .fullScreen
                s.gefunden = { self?.verbinde($0) }
                self?.present(s, animated: true)
            },
            zeile(text("oder_adresse"), .subheadline),
            feld,
            knopf(text("verbinden"), false) { [weak self, weak feld] in
                feld?.resignFirstResponder()
                self?.verbinde(feld?.text ?? "")
            },
        ])
    }

    private func verbinde(_ eingabe: String) {
        guard let neu = Adresse.lies(eingabe) else { meldung(nil, text("adresse_ungueltig")); return }
        adresse = neu
        einstellungen.ursprung = neu.ursprung
        lade()
        if einstellungen.hatPin { haltFest() } else if !einstellungen.ohneSperre { frageSperre() }
    }

    // MARK: Webseite

    private func lade() {
        nochmal?.invalidate()
        frist?.invalidate()
        guard let a = adresse, let url = URL(string: a.seite(Int64(Date().timeIntervalSince1970 * 1000))) else { return }
        if !ladefehler { zeigeDecke([zeile(text("verbinde", a.anzeige), .title3)]) }
        ladefehler = false
        geladen = false
        web.load(URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 8))
        // Auch wenn WebKit gar nichts meldet, etwa bei blockierter Umleitung.
        frist = Timer.scheduledTimer(withTimeInterval: 12, repeats: false) { [weak self] _ in
            MainActor.assumeIsolated {
                guard let self, !self.geladen, !self.ladefehler else { return }
                self.meldeFehler(text("nicht_erreichbar_text", a.anzeige))
            }
        }
    }

    private func meldeFehler(_ grund: String) {
        guard adresse != nil else { return }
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
        adresse?.gehoertDazu(aktion.request.url?.absoluteString ?? "") == true ? .allow : .cancel
    }

    func webView(_ w: WKWebView, decidePolicyFor antwort: WKNavigationResponse) async -> WKNavigationResponsePolicy {
        guard antwort.isForMainFrame, let h = antwort.response as? HTTPURLResponse, h.statusCode >= 400, let a = adresse else { return .allow }
        meldeFehler(text("kein_digi", a.anzeige))
        return .cancel
    }

    func webView(_ w: WKWebView, didFinish navigation: WKNavigation!) {
        guard let a = adresse, !ladefehler, !geladen else { return }
        // Kein Fehler, aber eine fremde Seite (z. B. Anmeldung eines Gast-WLANs)?
        w.evaluateJavaScript("typeof abgleich === 'function' && !!document.getElementById('wurzel')") { [weak self] digi, _ in
            guard let self, !self.ladefehler, self.adresse == a else { return }
            guard digi as? Bool == true else { self.meldeFehler(text("kein_digi", a.anzeige)); return }
            self.geladen = true
            self.adresse = Adresse(ursprung: a.ursprung) // Einmal-Token ist verbraucht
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
        guard let a = adresse else { return }
        meldeFehler(text("nicht_erreichbar_text", a.anzeige))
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
