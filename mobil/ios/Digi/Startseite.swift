// Aufbau der Startseite: Logo, Inhalt, unten die Angaben zum Gerät. Was darauf steht, bestimmt HauptController.
// Gegenstück: mobil/android/…/Startseite.kt.
import UIKit

/// Läuft, solange zu sehen; nach dem Hintergrund neu gestartet, weil iOS Animationen dort verwirft.
class Lebenszeichen: UIView {
    fileprivate let s: Stil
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
    fileprivate func bewege(ruhig: Bool) {}
    fileprivate func endlos(_ ebene: CALayer, _ was: String, _ von: CGFloat, _ bis: CGFloat, _ dauer: Double, zurueck: Bool) {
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
        backgroundColor = s.haar
        clipsToBounds = true
        layer.cornerRadius = 1.5
        lauf.backgroundColor = s.aktion.cgColor
        lauf.cornerRadius = 1.5
        layer.addSublayer(lauf)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override var intrinsicContentSize: CGSize { CGSize(width: UIView.noIntrinsicMetric, height: 3) }
    override func sizeThatFits(_ size: CGSize) -> CGSize { CGSize(width: size.width, height: 3) }
    fileprivate override func bewege(ruhig: Bool) {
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
    fileprivate override func bewege(ruhig: Bool) {
        hof.removeAllAnimations()
        for (e, r) in [(hof, CGFloat(9)), (kern, CGFloat(5))] {
            e.frame = CGRect(x: bounds.midX - r, y: bounds.midY - r, width: 2 * r, height: 2 * r)
            e.cornerRadius = r
        }
        endlos(hof, "opacity", 0.4, 0.08, 1.2, zurueck: true)
        if !ruhig { endlos(hof, "transform.scale", 0.55, 1, 1.2, zurueck: true) }
    }
}

/// `gross`: Logo und Name groß und mittig, sonst klein als Kopfzeile. Quer stehen sie immer links daneben.
/// Das Logo behält seinen Platz, gleich was darunter steht.
final class Startseite: UIView {
    let mittig: Bool
    private let s: Stil
    private let inhalt = UIStackView()
    private let daten = UIStackView()

    init(_ s: Stil, gross: Bool, flaeche: CGSize) {
        self.s = s
        let quer = flaeche.width > flaeche.height && flaeche.width >= 560
        let hoch = flaeche.height
        mittig = gross && !quer
        super.init(frame: CGRect(origin: .zero, size: flaeche))
        backgroundColor = s.papier
        let name = text(Bundle.main.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String ?? "", gross || quer ? 1.9 : 1.33, s.tinte, true)
        name.accessibilityTraits = .header
        let stapel = UIStackView()
        for x in [stapel, inhalt, daten] { x.axis = .vertical }

        if mittig {
            stapel.addArrangedSubview(luecke(hoch * (hoch < 640 ? 0.01 : 0.04)))
            stapel.addArrangedSubview(logo(hoch < 640 ? hoch * 0.26 : min(290, hoch * 0.34)))
            stapel.addArrangedSubview(luecke(s.e(1.3)))
            name.textAlignment = .center
            stapel.addArrangedSubview(name)
        } else if !quer {
            let bild = logo(60)
            bild.widthAnchor.constraint(equalToConstant: 60 * seitenverhaeltnis(bild)).isActive = true
            let kopf = UIStackView(arrangedSubviews: [bild, name])
            kopf.alignment = .center
            kopf.spacing = 14
            for v in [luecke(12), kopf, luecke(s.e(1.1))] { stapel.addArrangedSubview(v) }
        } else { stapel.addArrangedSubview(luecke(hoch >= 560 ? hoch * 0.12 : 16)) }
        let frei = UIView()
        frei.heightAnchor.constraint(greaterThanOrEqualToConstant: s.e(1.3)).isActive = true
        for v in [inhalt, frei, daten] { stapel.addArrangedSubview(v) }

        let rolle = UIScrollView()
        rolle.keyboardDismissMode = .onDrag
        rolle.contentInsetAdjustmentBehavior = .never
        rolle.addSubview(stapel)
        addSubview(rolle)
        for v in [stapel, rolle] { v.translatesAutoresizingMaskIntoConstraints = false }
        let breite = stapel.widthAnchor.constraint(equalToConstant: 480)
        breite.priority = .defaultHigh
        NSLayoutConstraint.activate([
            rolle.topAnchor.constraint(equalTo: safeAreaLayoutGuide.topAnchor),
            rolle.trailingAnchor.constraint(equalTo: safeAreaLayoutGuide.trailingAnchor),
            rolle.bottomAnchor.constraint(equalTo: keyboardLayoutGuide.topAnchor),
            stapel.topAnchor.constraint(equalTo: rolle.contentLayoutGuide.topAnchor),
            stapel.bottomAnchor.constraint(equalTo: rolle.contentLayoutGuide.bottomAnchor, constant: -20),
            stapel.heightAnchor.constraint(greaterThanOrEqualTo: rolle.frameLayoutGuide.heightAnchor, constant: -20),
            stapel.centerXAnchor.constraint(equalTo: rolle.frameLayoutGuide.centerXAnchor),
            breite,
            stapel.leadingAnchor.constraint(greaterThanOrEqualTo: rolle.frameLayoutGuide.leadingAnchor, constant: 24),
            rolle.contentLayoutGuide.widthAnchor.constraint(equalTo: rolle.frameLayoutGuide.widthAnchor),
        ])
        if quer {
            name.textAlignment = .center
            let links = UIStackView(arrangedSubviews: [logo(min(320, hoch * 0.5)), name])
            links.axis = .vertical
            links.spacing = s.e(0.8)
            links.translatesAutoresizingMaskIntoConstraints = false
            addSubview(links)
            NSLayoutConstraint.activate([
                links.leadingAnchor.constraint(equalTo: safeAreaLayoutGuide.leadingAnchor),
                links.widthAnchor.constraint(equalTo: safeAreaLayoutGuide.widthAnchor, multiplier: 0.42),
                links.centerYAnchor.constraint(equalTo: safeAreaLayoutGuide.centerYAnchor),
                rolle.leadingAnchor.constraint(equalTo: links.trailingAnchor),
            ])
        } else { rolle.leadingAnchor.constraint(equalTo: safeAreaLayoutGuide.leadingAnchor).isActive = true }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    func dazu(_ v: UIView, _ abstand: Double = 0) {
        if abstand > 0 { luft(abstand) }
        inhalt.addArrangedSubview(v)
    }
    func luft(_ hoehe: Double) { inhalt.addArrangedSubview(luecke(s.e(hoehe))) }
    func linie() { inhalt.addArrangedSubview(haarlinie()) }

    /// Zeile der Angaben zum Gerät: links was, rechts der Wert.
    func angabe(_ was: String, _ wert: String, farbe: UIColor? = nil, punkt: Bool = false) {
        if daten.arrangedSubviews.isEmpty { daten.addArrangedSubview(haarlinie()) }
        let links = text(was, 0.83, s.leise)
        let rechts = text(wert, 0.83, farbe ?? s.tinte, true)
        rechts.font = .monospacedDigitSystemFont(ofSize: s.e(0.83), weight: .semibold)
        rechts.textAlignment = .right
        for l in [links, rechts] { l.setContentHuggingPriority(.defaultHigh, for: .horizontal) }
        links.setContentCompressionResistancePriority(.required, for: .horizontal)
        let zeile = UIStackView(arrangedSubviews: [links, UIView()] + (punkt ? [Pulspunkt(s)] : []) + [rechts])
        zeile.alignment = .center
        zeile.spacing = 5
        zeile.isLayoutMarginsRelativeArrangement = true
        zeile.layoutMargins = UIEdgeInsets(top: s.e(0.5), left: 0, bottom: s.e(0.5), right: 0)
        zeile.isAccessibilityElement = true
        zeile.accessibilityLabel = "\(was): \(wert)"
        daten.addArrangedSubview(zeile)
        daten.addArrangedSubview(haarlinie())
    }

    func text(_ x: String, _ groesse: Double, _ farbe: UIColor, _ fett: Bool = false) -> UILabel {
        let l = UILabel()
        l.text = x
        l.font = .systemFont(ofSize: s.e(groesse), weight: fett ? .semibold : .regular)
        l.textColor = farbe
        l.numberOfLines = 0
        l.textAlignment = .natural
        return l
    }

    private func seitenverhaeltnis(_ b: UIImageView) -> CGFloat { b.image.map { $0.size.width / max(1, $0.size.height) } ?? 1 }
    private func logo(_ hoehe: CGFloat) -> UIImageView {
        let b = UIImageView(image: s.bild("Logo"))
        b.contentMode = .scaleAspectFit
        b.setContentCompressionResistancePriority(.fittingSizeLevel, for: .horizontal) // die Bilddatei ist breiter als der Schirm
        b.setContentHuggingPriority(.fittingSizeLevel, for: .horizontal)
        b.heightAnchor.constraint(equalToConstant: hoehe).isActive = true
        return b
    }
    private func luecke(_ hoehe: CGFloat) -> UIView {
        let v = UIView()
        v.heightAnchor.constraint(equalToConstant: hoehe.rounded()).isActive = true
        return v
    }
    private func haarlinie() -> UIView {
        let v = luecke(1)
        v.backgroundColor = s.haar
        return v
    }
}
