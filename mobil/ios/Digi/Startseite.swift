// Aufbau der Startseite: Glastafeln über der Bühne. Was darauf steht, bestimmt HauptController.
// Gegenstück: mobil/android/…/Startseite.kt.
import UIKit

/// Läuft, solange zu sehen; nach dem Hintergrund neu gestartet, weil iOS Animationen dort verwirft.
class Lebenszeichen: UIView {
    let s: Stil
    private var breite: CGFloat = 0
    init(_ s: Stil) {
        self.s = s
        super.init(frame: .zero)
        isUserInteractionEnabled = false
        NotificationCenter.default.addObserver(self, selector: #selector(beginne), name: UIApplication.willEnterForegroundNotification, object: nil)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func didMoveToWindow() { super.didMoveToWindow(); beginne() }
    override func layoutSubviews() {
        super.layoutSubviews()
        if bounds.width != breite { breite = bounds.width; beginne() }
    }
    @objc private func beginne() {
        if window == nil || bounds.width <= 0 { return }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        bewege(ruhig: UIAccessibility.isReduceMotionEnabled)
        CATransaction.commit()
    }
    /// `ruhig`: „Bewegung reduzieren“ ist an, dann nur auf- und abblenden.
    func bewege(ruhig: Bool) {}
    func endlos(_ ebene: CALayer, _ was: String, _ von: CGFloat, _ bis: CGFloat, _ dauer: Double, zurueck: Bool) {
        let a = CABasicAnimation(keyPath: was)
        a.fromValue = von
        a.toValue = bis
        a.duration = dauer
        a.autoreverses = zurueck
        a.repeatCount = .infinity
        a.timingFunction = CAMediaTimingFunction(name: zurueck ? .easeInEaseOut : .linear)
        a.timeOffset = CACurrentMediaTime().truncatingRemainder(dividingBy: zurueck ? 2 * dauer : dauer) // springt beim Neuzeichnen nicht
        ebene.add(a, forKey: was)
    }
}

/// Laufender Streifen: Die App sucht oder sendet noch. Kein Fortschritt, die Dauer kennt sie nicht.
final class Laufstreifen: Lebenszeichen {
    private let lauf = CALayer()
    override init(_ s: Stil) {
        super.init(s)
        backgroundColor = s.aktion.withAlphaComponent(0.22)
        clipsToBounds = true
        layer.cornerRadius = 2
        lauf.backgroundColor = s.aktion.cgColor
        lauf.cornerRadius = 2
        layer.addSublayer(lauf)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override var intrinsicContentSize: CGSize { CGSize(width: UIView.noIntrinsicMetric, height: 4) }
    override func sizeThatFits(_ size: CGSize) -> CGSize { CGSize(width: size.width, height: 4) }
    override func bewege(ruhig: Bool) {
        lauf.removeAllAnimations()
        let lang = ruhig ? bounds.width : bounds.width * 0.34
        lauf.frame = CGRect(x: 0, y: 0, width: lang, height: bounds.height)
        if ruhig { endlos(lauf, "opacity", 0.25, 1, 1.2, zurueck: true) } else { endlos(lauf, "position.x", -lang / 2, bounds.width + lang / 2, 1.6, zurueck: false) }
    }
}

/// Ruhig pulsierender Punkt: verbunden und bereit.
final class Pulspunkt: Lebenszeichen {
    private let hof = CALayer()
    private let kern = CALayer()
    override init(_ s: Stil) {
        super.init(s)
        for e in [hof, kern] { e.backgroundColor = s.aktion.cgColor; layer.addSublayer(e) }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override var intrinsicContentSize: CGSize { CGSize(width: 18, height: 18) }
    override func bewege(ruhig: Bool) {
        hof.removeAllAnimations()
        for (e, r) in [(hof, CGFloat(9)), (kern, CGFloat(5))] {
            e.frame = CGRect(x: bounds.midX - r, y: bounds.midY - r, width: 2 * r, height: 2 * r)
            e.cornerRadius = r
        }
        endlos(hof, "opacity", 0.4, 0.08, 1.2, zurueck: true)
        if !ruhig { endlos(hof, "transform.scale", 0.55, 1, 1.2, zurueck: true) }
    }
}

/// `gross`: Das Paar steht frei im Saal, darunter eine Tafel. Sonst Kopfzeile, Tafel und Liste; quer steht das Paar immer links.
/// Das Paar behält seinen Platz, gleich was in der Tafel steht.
final class Startseite: UIView {
    private let s: Stil
    private let frei: Bool // die Tafel bestimmt, wie weit das Paar herunterreicht
    private let inhalt = UIStackView()
    private let texte = UIStackView()
    private let liste = UIStackView()
    private let daten: Angabenraster
    private let tafel: Glas
    private let saal: Buehne

    init(_ s: Stil, gross: Bool, flaeche: CGSize, saal: Buehne, licht: Licht, kopfzeile: String, mitDaten: Bool = true) {
        self.s = s
        self.saal = saal
        let quer = flaeche.width > flaeche.height && flaeche.width >= 560
        let eng = flaeche.width < 360
        frei = gross && !quer
        daten = Angabenraster(s, eng: eng)
        tafel = Glas(s)
        super.init(frame: CGRect(origin: .zero, size: flaeche))
        saal.zeige(s, licht, gross || quer ? .paar : .keine, quer: quer)
        if !frei { saal.grenze = .greatestFiniteMagnitude }
        let polster = s.r(eng ? 2 : 3)
        let stapel = UIStackView()
        for x in [stapel, inhalt, texte, liste] { x.axis = .vertical }
        func luft() -> UIView { let v = UIView(); v.setContentHuggingPriority(.init(1), for: .vertical); return v }

        fuelle(tafel, inhalt, polster)
        inhalt.spacing = s.r(3)
        inhalt.addArrangedSubview(texte)
        if gross {
            let oben = luft()
            stapel.addArrangedSubview(oben)
            stapel.addArrangedSubview(tafel)
            if quer {
                let unten = luft()
                stapel.addArrangedSubview(unten)
                unten.heightAnchor.constraint(equalTo: oben.heightAnchor).isActive = true
            }
            inhalt.addArrangedSubview(daten)
        } else {
            liste.isLayoutMarginsRelativeArrangement = true
            liste.layoutMargins = UIEdgeInsets(top: 0, left: polster, bottom: 0, right: polster)
            for v in [kopf(kopfzeile, logo: !quer), luecke(s.r(2)), tafel, luecke(s.r(2)), liste, luecke(s.r(3)), luft()] { stapel.addArrangedSubview(v) }
            if mitDaten {
                let unten = Glas(s)
                fuelle(unten, daten, polster)
                stapel.addArrangedSubview(unten)
            }
        }

        let rolle = UIScrollView()
        rolle.keyboardDismissMode = .onDrag
        rolle.contentInsetAdjustmentBehavior = .never
        rolle.clipsToBounds = false // Schatten der Tafeln
        rolle.addSubview(stapel)
        addSubview(rolle)
        for v in [stapel, rolle] { v.translatesAutoresizingMaskIntoConstraints = false }
        let breite = stapel.widthAnchor.constraint(equalToConstant: 480)
        breite.priority = .init(999) // vor den Wunschbreiten der Texte
        NSLayoutConstraint.activate([
            rolle.topAnchor.constraint(equalTo: safeAreaLayoutGuide.topAnchor),
            rolle.leadingAnchor.constraint(equalTo: quer ? safeAreaLayoutGuide.centerXAnchor : safeAreaLayoutGuide.leadingAnchor),
            rolle.trailingAnchor.constraint(equalTo: safeAreaLayoutGuide.trailingAnchor),
            rolle.bottomAnchor.constraint(equalTo: keyboardLayoutGuide.topAnchor),
            stapel.topAnchor.constraint(equalTo: rolle.contentLayoutGuide.topAnchor, constant: 8),
            stapel.bottomAnchor.constraint(equalTo: rolle.contentLayoutGuide.bottomAnchor, constant: -16),
            stapel.heightAnchor.constraint(greaterThanOrEqualTo: rolle.frameLayoutGuide.heightAnchor, constant: -24),
            stapel.centerXAnchor.constraint(equalTo: rolle.frameLayoutGuide.centerXAnchor),
            breite,
            stapel.leadingAnchor.constraint(greaterThanOrEqualTo: rolle.frameLayoutGuide.leadingAnchor, constant: eng ? 8 : 16),
            rolle.contentLayoutGuide.widthAnchor.constraint(equalTo: rolle.frameLayoutGuide.widthAnchor),
        ])
        tafel.beiLage = { [weak self] in self?.meldeGrenze() }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private func meldeGrenze() {
        guard frei, window != nil, tafel.bounds.height > 0 else { return }
        let rolle = tafel.superview?.superview as? UIScrollView
        saal.grenze = (tafel.convert(tafel.bounds, to: saal).minY + (rolle?.contentOffset.y ?? 0)).rounded()
    }

    private func kopf(_ x: String, logo: Bool) -> UIView {
        let bild = UIImageView(image: s.bild("Logo"))
        bild.contentMode = .scaleAspectFit
        bild.widthAnchor.constraint(equalToConstant: 41).isActive = true
        bild.heightAnchor.constraint(equalToConstant: 48).isActive = true
        let name = text(Bundle.main.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String ?? "", Grad.text, s.tinte, true)
        name.setContentCompressionResistancePriority(.required, for: .horizontal)
        let rechts = text(x, Grad.klein, s.leise)
        rechts.textAlignment = .right
        let zeile = UIStackView(arrangedSubviews: (logo ? [bild] : []) + [name, rechts])
        zeile.alignment = .center
        zeile.spacing = s.r(1.5)
        zeile.isLayoutMarginsRelativeArrangement = true
        zeile.layoutMargins = UIEdgeInsets(top: 0, left: s.r(1), bottom: 0, right: s.r(1))
        name.setContentHuggingPriority(.defaultHigh, for: .horizontal)
        return zeile
    }

    func dazu(_ v: UIView, _ abstand: Double = 0) {
        if let letzte = texte.arrangedSubviews.last { texte.setCustomSpacing(s.r(abstand), after: letzte) }
        texte.addArrangedSubview(v)
    }

    func turnier(_ name: String, _ ort: String) {
        if let letzte = liste.arrangedSubviews.last { liste.setCustomSpacing(s.r(1), after: letzte) }
        liste.addArrangedSubview(text(name, Grad.text, s.tinte, true))
        liste.addArrangedSubview(text(ort, Grad.klein, s.tinte))
    }

    func unterListe(_ v: UIView) {
        if let letzte = liste.arrangedSubviews.last { liste.setCustomSpacing(s.r(3), after: letzte) }
        liste.addArrangedSubview(v)
    }

    func angabe(_ was: String, _ wert: String, farbe: UIColor? = nil, punkt: Bool = false) { daten.angabe(was, wert, farbe: farbe, punkt: punkt) }

    func text(_ x: String, _ groesse: Double, _ farbe: UIColor, _ fett: Bool = false) -> UILabel {
        let l = UILabel()
        l.text = x
        l.font = .systemFont(ofSize: s.e(groesse), weight: fett ? .semibold : .regular)
        l.textColor = farbe
        l.numberOfLines = 0
        return l
    }

    private func fuelle(_ glas: Glas, _ v: UIView, _ polster: CGFloat) {
        v.translatesAutoresizingMaskIntoConstraints = false
        glas.addSubview(v)
        NSLayoutConstraint.activate([
            v.topAnchor.constraint(equalTo: glas.topAnchor, constant: polster), v.bottomAnchor.constraint(equalTo: glas.bottomAnchor, constant: -polster),
            v.leadingAnchor.constraint(equalTo: glas.leadingAnchor, constant: polster), v.trailingAnchor.constraint(equalTo: glas.trailingAnchor, constant: -polster),
        ])
    }
    private func luecke(_ hoehe: CGFloat) -> UIView {
        let v = UIView()
        v.heightAnchor.constraint(equalToConstant: hoehe).isActive = true
        return v
    }
}
