// Farben, Tasten und Anordnung der Wertungsmaske, Farbbedeutung wie src/server/web/digi/digi.css, Bedienelemente von Apple.
// Angeordnet wird von Hand: Jeder Baustein sagt über sizeThatFits, wie hoch er bei gegebener Breite ist.
// Gegenstück: mobil/android/…/Bausteine.kt.
import UIKit
import UIKit.UIGestureRecognizerSubclass

/// Die drei Schriftgrade in em. Nur Zahlen, die getippt werden, dürfen davon abweichen.
enum Grad {
    static let gross = 1.67
    static let text = 0.95
    static let klein = 0.83
}

/// Farbtafel und Maß: `em` wächst mit „Aa“ und der Schriftgröße des Geräts.
struct Stil {
    let dunkel: Bool
    let em: CGFloat
    private func f(_ hell: Int, _ nacht: Int) -> UIColor { UIColor(hex: dunkel ? nacht : hell) }
    // Farben des Logos und der Download-Seite: Marineblau (dunkel: hell) ist Schrift und alles, was der Wertungsrichter eingetragen hat.
    // Petrol ist, was als Nächstes zu tun ist: Hauptknopf und das Feld, in das gerade geschrieben wird. Rot nur für Fehlendes und Fehler.
    // Gold bleibt dem Haken aus dem Logo vorbehalten: gesichert, abgesendet.
    var papier: UIColor { f(0xffffff, 0x0a1433) }
    var tinte: UIColor { f(0x0b1e54, 0xeef2ff) }
    var leise: UIColor { f(0x4b5470, 0xb9c4e0) }
    var linie: UIColor { f(0x7c86a0, 0x6a78a3) }      // Rand von Feldern und Knöpfen
    var haar: UIColor { f(0xd9dee8, 0x28345c) }       // trennt nur
    var akzent: UIColor { f(0x0b1e54, 0xdfe6fb) }
    var aufAkzent: UIColor { f(0xffffff, 0x0b1e54) }
    var aktion: UIColor { f(0x00757a, 0x45c4c1) }
    var aufAktion: UIColor { f(0xffffff, 0x04142c) }
    var gut: UIColor { aktion }
    var warn: UIColor { f(0xb3361e, 0xffa08a) }
    var warnFlaeche: UIColor { f(0xfdf1d8, 0x3a3424) }
    var fehler: UIColor { warn }
    var fehlerFlaeche: UIColor { f(0xfbe0df, 0x4a2230) }
    var gesperrt: UIColor { f(0xe8ecf3, 0x1b2853) }
    var band: UIColor { f(0xeef1f6, 0x15214a) }
    var leiste: UIColor { papier }
    var marke: UIColor { aktion }
    var aufMarke: UIColor { aufAktion }
    var glas: UIColor { f(0xffffff, 0x162858).withAlphaComponent(dunkel ? 0.58 : 0.62) }
    var glasrand: UIColor { f(0xffffff, 0xbed7ff).withAlphaComponent(dunkel ? 0.26 : 0.95) }
    var eingabe: UIColor { f(0xffffff, 0x050e28).withAlphaComponent(dunkel ? 0.6 : 0.8) } // PIN-Feld auf Glas
    // Kopf der Wertung, in beiden Darstellungen dunkel.
    let kopf = UIColor(hex: 0x0b1e54)
    let kopfEnde = UIColor(hex: 0x0d4a68)
    let aufKopf = UIColor.white
    let aufKopfLeise = UIColor(hex: 0xc9d6ea)
    let aufKopfWarn = UIColor(hex: 0xffa08a)
    let alarm = UIColor(hex: 0xb3361e)

    /// Logo oder Haken in den Farben des gewählten Schemas.
    func bild(_ name: String, aufDunkel: Bool? = nil) -> UIImage? { UIImage(named: name, in: nil, compatibleWith: UITraitCollection(userInterfaceStyle: aufDunkel ?? dunkel ? .dark : .light)) }
    /// Raster: `n` mal 8 pt, wächst mit der Schrift.
    func r(_ n: Double) -> CGFloat { (CGFloat(n * 8 / 18) * em).rounded() }
    func e(_ x: Double) -> CGFloat { (CGFloat(x) * em).rounded() }
    @MainActor func faerbe(_ v: UIView, _ grund: UIColor, _ rand: UIColor = .clear, _ radius: Double = 0, _ dick: CGFloat = 1) {
        v.backgroundColor = grund
        v.layer.cornerRadius = e(radius)
        v.layer.borderColor = rand.cgColor
        v.layer.borderWidth = rand == .clear ? 0 : dick
    }
}

extension UIColor {
    convenience init(hex: Int) {
        self.init(red: CGFloat(hex >> 16 & 255) / 255, green: CGFloat(hex >> 8 & 255) / 255, blue: CGFloat(hex & 255) / 255, alpha: 1)
    }
}

extension UIView {
    func hoehe(bei breite: CGFloat) -> CGFloat { sizeThatFits(CGSize(width: breite, height: .greatestFiniteMagnitude)).height.rounded(.up) }
    func wunschbreite(bis breite: CGFloat) -> CGFloat { min(breite, sizeThatFits(CGSize(width: breite, height: .greatestFiniteMagnitude)).width.rounded(.up)) }
    /// Der Inhalt hat sich geändert: beim nächsten Durchgang alles neu anordnen.
    func ordneNeu() {
        (self as? Rolle)?.veraltet = true
        setNeedsLayout()
        subviews.forEach { $0.ordneNeu() }
    }
}

/// Untereinander, alle in voller Breite. Verborgene Teile brauchen keinen Platz.
final class Spalte: UIView {
    var rand = UIEdgeInsets.zero
    /// Ist mehr Höhe da als nötig, bekommt sie der erste Teil.
    var streckt = false
    private var teile: [(v: UIView, abstand: CGFloat)] = []

    convenience init(_ v: [UIView], abstand: CGFloat = 0) {
        self.init(frame: .zero)
        for (i, x) in v.enumerated() { dazu(x, i == 0 ? 0 : abstand) }
    }
    var istLeer: Bool { teile.isEmpty }
    func dazu(_ v: UIView, _ abstand: CGFloat = 0) { teile.append((v, abstand)); addSubview(v) }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let innen = max(0, size.width - rand.left - rand.right)
        var b: CGFloat = 0, h = rand.top + rand.bottom
        for t in teile where !t.v.isHidden { b = max(b, t.v.wunschbreite(bis: innen)); h += t.abstand + t.v.hoehe(bei: innen) }
        return CGSize(width: min(size.width, b + rand.left + rand.right), height: h)
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        let innen = max(0, bounds.width - rand.left - rand.right)
        var y = rand.top
        var mehr = streckt ? max(0, bounds.height - hoehe(bei: bounds.width)) : 0
        for t in teile where !t.v.isHidden {
            let h = t.v.hoehe(bei: innen) + mehr
            mehr = 0
            t.v.frame = CGRect(x: rand.left, y: y + t.abstand, width: innen, height: h)
            y += t.abstand + h
        }
    }
}

/// Nebeneinander, senkrecht mittig.
final class Zeile: UIView {
    enum Breite { case teil(CGFloat), wunsch, fest(CGFloat) }
    struct Teil {
        let v: UIView
        let breite: Breite
        var links: CGFloat = 0
        var hoch: CGFloat?
    }
    var rand = UIEdgeInsets.zero
    var mindesthoehe: CGFloat = 0
    var mittig = false
    /// Die gestreckten Teile nehmen die volle Höhe ein.
    var fuellend = false
    private let teile: [Teil]

    init(_ teile: [Teil]) { self.teile = teile; super.init(frame: .zero); teile.forEach { addSubview($0.v) } }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private var sichtbar: [Teil] { teile.filter { !$0.v.isHidden } }
    private func breiten(_ gesamt: CGFloat) -> [CGFloat] {
        let t = sichtbar
        var frei = gesamt - rand.left - rand.right - t.reduce(0) { $0 + $1.links }
        var b = t.map { x -> CGFloat in if case .fest(let f) = x.breite { return f } else { return 0 } }
        frei -= b.reduce(0, +)
        for (i, x) in t.enumerated() { if case .wunsch = x.breite { b[i] = x.v.wunschbreite(bis: max(0, frei)); frei -= b[i] } }
        let gewicht = t.reduce(0) { s, x in if case .teil(let g) = x.breite { return s + g } else { return s } }
        for (i, x) in t.enumerated() { if case .teil(let g) = x.breite { b[i] = max(0, (frei * g / gewicht).rounded(.down)) } }
        return b
    }
    private func hoehen(_ b: [CGFloat]) -> [CGFloat] { zip(sichtbar, b).map { $0.hoch ?? $0.v.hoehe(bei: $1) } }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let b = breiten(size.width)
        let gestreckt = sichtbar.contains { if case .teil = $0.breite { return true } else { return false } }
        let summe = b.reduce(rand.left + rand.right, +) + sichtbar.reduce(0) { $0 + $1.links }
        return CGSize(width: gestreckt ? size.width : summe, height: max(mindesthoehe, (hoehen(b).max() ?? 0) + rand.top + rand.bottom))
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        let b = breiten(bounds.width), h = hoehen(b)
        let summe = b.reduce(0, +) + sichtbar.reduce(0) { $0 + $1.links }
        var x = rand.left + (mittig ? max(0, ((bounds.width - rand.left - rand.right - summe) / 2).rounded(.down)) : 0)
        let innen = bounds.height - rand.top - rand.bottom
        for (i, t) in sichtbar.enumerated() {
            x += t.links
            var hoehe = h[i]
            if fuellend, case .teil = t.breite { hoehe = innen }
            t.v.frame = CGRect(x: x, y: rand.top + ((innen - hoehe) / 2).rounded(.down), width: b[i], height: hoehe)
            x += b[i]
        }
    }
}

/// Gleich breite Spalten: feste Zahl oder so viele, wie mit `mindest` Breite passen.
final class Raster: UIView {
    private let spalten: Int
    private let mindest: CGFloat
    private let luecke: CGFloat // negativ: Felder teilen sich ihre Linie
    init(_ spalten: Int, mindest: CGFloat = 0, luecke: CGFloat) { self.spalten = spalten; self.mindest = mindest; self.luecke = luecke; super.init(frame: .zero) }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private func anordnung(_ gesamt: CGFloat) -> (n: Int, breite: CGFloat, hoehen: [CGFloat]) {
        let n = spalten > 0 ? spalten : max(1, Int((gesamt + luecke) / (mindest + luecke)))
        let b = max(0, (gesamt - luecke * CGFloat(n - 1)) / CGFloat(n))
        return (n, b, stride(from: 0, to: subviews.count, by: n).map { a in subviews[a..<min(subviews.count, a + n)].map { $0.hoehe(bei: b) }.max() ?? 0 })
    }
    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let a = anordnung(size.width)
        return CGSize(width: size.width, height: a.hoehen.reduce(0, +) + luecke * CGFloat(max(0, a.hoehen.count - 1)))
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        let a = anordnung(bounds.width)
        var y: CGFloat = 0
        // Ist mehr Höhe da als nötig, wachsen die Zeilen: sonst klaffte im Raster eine Lücke.
        var mehr = max(0, bounds.height - hoehe(bei: bounds.width))
        for (zeile, wunsch) in a.hoehen.enumerated() {
            let dazu = (mehr / CGFloat(a.hoehen.count - zeile)).rounded(.down)
            mehr -= dazu
            let h = wunsch + dazu
            for i in zeile * a.n..<min(subviews.count, (zeile + 1) * a.n) {
                let links = (CGFloat(i % a.n) * (a.breite + luecke)).rounded()
                subviews[i].frame = CGRect(x: links, y: y, width: (CGFloat(i % a.n) * (a.breite + luecke) + a.breite).rounded() - links, height: h)
            }
            y += h + luecke
        }
    }
}

/// Weiß, ob gerade ein Finger aufliegt. Erkennt selbst nie etwas und hält keine Taste auf.
final class Fingerwache: UIGestureRecognizer {
    var liegt = false
    /// Nach dem Loslassen, wenn die getroffene Taste ihren Tipp schon hat.
    var los: () -> Void = {}
    private var aktive: Set<UITouch> = []

    init() {
        super.init(target: nil, action: nil)
        cancelsTouchesInView = false
        delaysTouchesEnded = false
    }
    override func canPrevent(_ andere: UIGestureRecognizer) -> Bool { false }
    override func canBePrevented(by andere: UIGestureRecognizer) -> Bool { false }
    override func touchesBegan(_ t: Set<UITouch>, with e: UIEvent) { aktive.formUnion(t); liegt = true }
    override func touchesEnded(_ t: Set<UITouch>, with e: UIEvent) { hebe(t) }
    override func touchesCancelled(_ t: Set<UITouch>, with e: UIEvent) { hebe(t) }
    /// Erkenner bekommen das Loslassen vor den Tasten: Was der Tipp auslöst, zeichnet schon wieder sofort.
    private func hebe(_ t: Set<UITouch>) {
        aktive.subtract(t)
        if aktive.isEmpty { liegt = false; state = .failed }
    }
    override func reset() {
        super.reset()
        aktive = []
        liegt = false
        DispatchQueue.main.async { [weak self] in MainActor.assumeIsolated { self?.los() } }
    }
}

/// Rollender Bereich um einen Baustein, senkrecht oder waagrecht (`quer`).
final class Rolle: UIScrollView {
    var veraltet = true
    var hoechstens = CGFloat.greatestFiniteMagnitude
    /// Breiter wird der Inhalt nicht, er steht dann mittig.
    var breitest = CGFloat.greatestFiniteMagnitude
    /// Waagrecht: soll beim ersten Anordnen zu sehen sein.
    var zuerst: UIView?
    private let inhalt: UIView
    private let quer: Bool

    init(_ inhalt: UIView, quer: Bool = false) {
        self.inhalt = inhalt
        self.quer = quer
        super.init(frame: .zero)
        contentInsetAdjustmentBehavior = .never
        delaysContentTouches = false // Tasten sprechen sofort an; ein Wischen bricht sie ab
        showsHorizontalScrollIndicator = quer
        alwaysBounceVertical = false
        addSubview(inhalt)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    override func touchesShouldCancel(in view: UIView) -> Bool { !(view is Unterschriftsfeld) }
    /// Im Unterschriftsfeld wird geschrieben, nicht gerollt.
    override func gestureRecognizerShouldBegin(_ g: UIGestureRecognizer) -> Bool {
        if g === panGestureRecognizer {
            let p = panGestureRecognizer.location(in: self), weg = panGestureRecognizer.translation(in: self)
            if hitTest(CGPoint(x: p.x - weg.x, y: p.y - weg.y), with: nil) is Unterschriftsfeld { return false }
        }
        return super.gestureRecognizerShouldBegin(g)
    }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        if quer { let g = inhalt.sizeThatFits(CGSize(width: .greatestFiniteMagnitude, height: size.height)); return CGSize(width: size.width, height: g.height) }
        return CGSize(width: size.width, height: min(hoechstens, inhalt.hoehe(bei: min(size.width, breitest))))
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        let b = quer ? inhalt.wunschbreite(bis: .greatestFiniteMagnitude) : min(bounds.width, breitest)
        if !veraltet && inhalt.frame.width == b { return } // beim Rollen bleibt alles, wie es ist
        veraltet = false
        inhalt.frame = CGRect(x: quer ? 0 : ((bounds.width - b) / 2).rounded(.down), y: 0, width: b, height: quer ? bounds.height : inhalt.hoehe(bei: b))
        contentSize = CGSize(width: max(quer ? b : 0, bounds.width), height: inhalt.frame.height)
        guard let z = zuerst, bounds.width > 0 else { return }
        zuerst = nil
        inhalt.layoutIfNeeded()
        contentOffset.x = min(max(0, z.frame.midX - bounds.width / 2), max(0, contentSize.width - bounds.width))
    }
}

/// Ein Knopf mit eigenen Farben; `an` = gewählt, für Bedienungshilfen als „ausgewählt“.
final class Taste: UIControl {
    let schrift = UILabel()
    var polster: UIEdgeInsets
    var eckzeichen = "" // klein oben rechts, solange die Taste gewählt ist
    /// Vorgelesener Name, wenn er von der Aufschrift abweicht.
    var hilfe: String?
    /// 0 bis 3 Merkpunkte als Kreise statt einer Aufschrift; mit Aufschrift stehen sie links davon (`kreisbreite`).
    static let kreisbreite = 3.0
    var kreise: Kreise? { didSet { if let k = kreise { k.isUserInteractionEnabled = false; addSubview(k) } } }
    private(set) var an = false
    private var soll: (UIColor, UIColor, UIColor) = (.clear, .clear, .black)
    private let ecke = UILabel()
    private let s: Stil
    private let radius: Double
    private let hoch: CGFloat

    init(_ s: Stil, _ radius: Double, _ groesse: Double, _ hoehe: Double, _ text: String = "", _ tu: @escaping () -> Void) {
        self.s = s
        self.radius = radius
        hoch = s.e(hoehe)
        polster = UIEdgeInsets(top: s.e(0.2), left: s.e(0.25), bottom: s.e(0.2), right: s.e(0.25))
        super.init(frame: .zero)
        schrift.font = .systemFont(ofSize: s.e(groesse), weight: .semibold)
        schrift.textAlignment = .center
        schrift.adjustsFontSizeToFitWidth = true
        schrift.minimumScaleFactor = 0.6
        beschrifte(text)
        ecke.font = .systemFont(ofSize: s.e(0.6), weight: .semibold)
        ecke.isHidden = true
        addSubview(schrift)
        addSubview(ecke)
        isAccessibilityElement = true
        addAction(UIAction { _ in tu() }, for: .touchUpInside)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    func faerbe(_ grund: UIColor, _ rand: UIColor, _ farbe: UIColor, an: Bool = false) {
        self.an = an
        soll = (grund, rand, farbe)
        male()
    }
    private func male() {
        let (grund, rand, farbe) = isEnabled ? soll : (s.gesperrt, radius == 0 ? s.linie : s.gesperrt, s.leise)
        schrift.textColor = farbe
        ecke.textColor = farbe
        ecke.text = eckzeichen
        ecke.isHidden = !an || eckzeichen.isEmpty
        s.faerbe(self, grund, rand, radius)
    }
    /// Übliche Farben einer wählbaren Taste.
    func waehle(_ an: Bool) {
        // Im Raster bleibt die geteilte Linie auch zwischen zwei gewählten Feldern sichtbar.
        if an { faerbe(s.akzent, radius == 0 ? s.linie : s.akzent, s.aufAkzent, an: true) } else { faerbe(s.papier, s.linie, s.tinte) }
    }
    func frei(_ ja: Bool) { isEnabled = ja; male() }
    /// `klein`: zweite Zeile unter der Aufschrift.
    func beschrifte(_ t: String, klein: String = "") {
        let ganz = klein.isEmpty ? t : t + "\n" + klein
        if schrift.text == ganz { return }
        if klein.isEmpty { schrift.text = t } else {
            let x = NSMutableAttributedString(string: ganz, attributes: [.font: schrift.font as Any])
            x.addAttribute(.font, value: UIFont.systemFont(ofSize: s.e(0.8), weight: .semibold), range: NSRange(location: (t as NSString).length, length: (klein as NSString).length + 1))
            schrift.attributedText = x
            schrift.textAlignment = .center
            schrift.textColor = isEnabled ? soll.2 : s.leise
        }
        schrift.numberOfLines = ganz.contains(" ") || ganz.contains("\n") ? 0 : 1 // ein einzelnes Wort wird eher kleiner als umbrochen
    }
    override var isHighlighted: Bool { didSet { alpha = isHighlighted ? 0.5 : 1 } }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let g = schrift.sizeThatFits(CGSize(width: max(0, size.width - polster.left - polster.right), height: .greatestFiniteMagnitude))
        return CGSize(width: g.width.rounded(.up) + polster.left + polster.right, height: max(hoch, g.height.rounded(.up) + polster.top + polster.bottom))
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        schrift.frame = bounds.inset(by: polster)
        kreise?.frame = schrift.text?.isEmpty ?? true ? bounds : CGRect(x: 0, y: 0, width: s.e(Self.kreisbreite), height: bounds.height)
        let g = ecke.sizeThatFits(bounds.size)
        ecke.frame = CGRect(x: bounds.width - s.e(0.2) - g.width, y: s.e(0.1), width: g.width, height: g.height)
    }

    override var accessibilityLabel: String? { get { hilfe ?? schrift.text } set { hilfe = newValue } }
    override var accessibilityTraits: UIAccessibilityTraits {
        get { var t: UIAccessibilityTraits = .button; if an { t.insert(.selected) }; if !isEnabled { t.insert(.notEnabled) }; return t }
        set {}
    }
}

/// Eine ganze Zeile zum Antippen.
final class Tippzeile: UIControl {
    private let inhalt: UIView
    init(_ inhalt: UIView, _ text: String, _ tu: @escaping () -> Void) {
        self.inhalt = inhalt
        super.init(frame: .zero)
        inhalt.isUserInteractionEnabled = false
        addSubview(inhalt)
        isAccessibilityElement = true
        accessibilityLabel = text
        accessibilityTraits = .button
        addAction(UIAction { _ in tu() }, for: .touchUpInside)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override var isHighlighted: Bool { didSet { alpha = isHighlighted ? 0.7 : 1 } }
    override func sizeThatFits(_ size: CGSize) -> CGSize { inhalt.sizeThatFits(size) }
    override func layoutSubviews() { super.layoutSubviews(); inhalt.frame = bounds }
}

/// Drei Kreise, davon `n` gefüllt.
final class Kreise: UIView {
    var n: Int { didSet { if n != oldValue { setNeedsDisplay() } } }
    private let radius: CGFloat
    private let farbe: UIColor
    init(_ n: Int, radius: CGFloat, farbe: UIColor) {
        self.n = n
        self.radius = radius
        self.farbe = farbe
        super.init(frame: .zero)
        isOpaque = false
        backgroundColor = .clear
        contentMode = .redraw
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func sizeThatFits(_ size: CGSize) -> CGSize { CGSize(width: min(size.width, radius * 7.6), height: (radius * 3).rounded(.up)) }
    override func draw(_ rect: CGRect) {
        farbe.set()
        for i in 0..<Bogen.merkMax {
            let x = bounds.midX + (CGFloat(i) - CGFloat(Bogen.merkMax - 1) / 2) * radius * 2.6
            let k = UIBezierPath(ovalIn: CGRect(x: x - radius, y: bounds.midY - radius, width: 2 * radius, height: 2 * radius))
            k.lineWidth = 1.5
            k.stroke()
            if i < n { k.fill() }
        }
    }
}

/// Ein Knopf des Systems. Vermessen wird selbst, damit er in die Anordnung von Hand passt.
final class Knopf: UIButton {
    enum Art { case haupt, normal, gefahr, schlicht }
    var mindestbreite: CGFloat = 0
    private let s: Stil
    private let hoch: CGFloat
    private var groesse = 1.0
    private var titel = ""
    private var unten = ""
    private var bild: String?

    /// `bild`: Pfeil zurück vor oder weiter hinter der Aufschrift.
    init(_ s: Stil, _ art: Art, hoch: Double, _ titel: String, bild: String? = nil, _ tu: @escaping () -> Void) {
        self.s = s
        self.hoch = s.e(hoch)
        self.bild = bild
        super.init(frame: .zero)
        var k: UIButton.Configuration
        switch art {
        case .haupt: k = .filled(); k.baseBackgroundColor = s.aktion; k.baseForegroundColor = s.aufAktion
        case .normal: k = .plain(); k.baseForegroundColor = s.aktion
        case .gefahr: k = .plain(); k.baseForegroundColor = s.fehler
        case .schlicht: k = .plain(); k.baseForegroundColor = s.aktion
        }
        if art == .normal || art == .gefahr {
            k.background.strokeColor = art == .gefahr ? s.fehler : s.linie
            k.background.strokeWidth = 1
        }
        k.cornerStyle = .fixed
        k.background.cornerRadius = 16
        k.titleAlignment = .center
        k.titleLineBreakMode = .byWordWrapping
        k.contentInsets = NSDirectionalEdgeInsets(top: s.e(0.3), leading: s.e(art == .schlicht ? 0.4 : 1), bottom: s.e(0.3), trailing: s.e(art == .schlicht ? 0.4 : 1))
        if let bild {
            k.image = UIImage(systemName: bild)
            k.preferredSymbolConfigurationForImage = UIImage.SymbolConfiguration(pointSize: s.e(0.85), weight: .semibold)
            k.imagePlacement = bild == "chevron.left" ? .leading : .trailing
            k.imagePadding = s.e(0.3)
        }
        configuration = k
        addAction(UIAction { _ in tu() }, for: .touchUpInside)
        beschrifte(titel)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private func gesetzt(_ x: String, _ groesse: Double, _ weight: UIFont.Weight) -> NSAttributedString {
        NSAttributedString(string: x, attributes: [.font: UIFont.systemFont(ofSize: s.e(groesse), weight: weight)])
    }
    func frei(_ ja: Bool) { isEnabled = ja }
    /// `klein`: zweite Zeile unter der Aufschrift.
    func beschrifte(_ t: String, klein: String = "", groesse: Double = 1) {
        if titel == t && unten == klein { return }
        titel = t
        unten = klein
        self.groesse = groesse
        configuration?.attributedTitle = AttributedString(gesetzt(t, groesse, .semibold))
        configuration?.attributedSubtitle = klein.isEmpty ? nil : AttributedString(gesetzt(klein, 0.82, .regular))
    }
    override func sizeThatFits(_ size: CGSize) -> CGSize {
        guard let k = configuration else { return super.sizeThatFits(size) }
        let neben = k.contentInsets.leading + k.contentInsets.trailing + (bild == nil ? 0 : s.e(0.3) + s.e(0.9))
        let raum = CGSize(width: max(1, size.width - neben), height: .greatestFiniteMagnitude)
        var b: CGFloat = 0, h = k.contentInsets.top + k.contentInsets.bottom
        for x in [gesetzt(titel, groesse, .semibold), gesetzt(unten, 0.82, .regular)] where x.length > 0 {
            let g = x.boundingRect(with: raum, options: [.usesLineFragmentOrigin, .usesFontLeading], context: nil)
            b = max(b, g.width.rounded(.up) + 2)
            h += g.height.rounded(.up)
        }
        return CGSize(width: min(size.width, max(mindestbreite, b + neben)), height: max(hoch, h))
    }
}

/// Gleich hohe Zeilen, die den Platz ausfüllen; die Felder teilen sich ihre Linie.
final class Fuellraster: UIView {
    private let spalten: Int
    init(_ tasten: [UIView], _ spalten: Int) { self.spalten = spalten; super.init(frame: .zero); tasten.forEach(addSubview) }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func layoutSubviews() {
        super.layoutSubviews()
        let zeilen = max(1, (subviews.count + spalten - 1) / spalten)
        func kante(_ i: Int, _ n: Int, _ gesamt: CGFloat) -> CGFloat { ((gesamt - 1) * CGFloat(i) / CGFloat(n)).rounded() }
        for (i, v) in subviews.enumerated() {
            let x = kante(i % spalten, spalten, bounds.width), y = kante(i / spalten, zeilen, bounds.height)
            v.frame = CGRect(x: x, y: y, width: kante(i % spalten + 1, spalten, bounds.width) + 1 - x, height: kante(i / spalten + 1, zeilen, bounds.height) + 1 - y)
        }
    }
}

/// Säule mit den Werten eines Felds: oben die Nummer, darunter die Tasten, neben- oder untereinander.
final class Saeule: UIView {
    private let kopf: UILabel?
    private let teile: [(v: UIView, gewicht: CGFloat)]
    private let gestapelt: Bool
    init(_ kopf: UILabel?, _ teile: [(v: UIView, gewicht: CGFloat)], gestapelt: Bool) {
        self.kopf = kopf
        self.teile = teile
        self.gestapelt = gestapelt
        super.init(frame: .zero)
        if let kopf { addSubview(kopf) }
        teile.forEach { addSubview($0.v) }
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func layoutSubviews() {
        super.layoutSubviews()
        var o: CGFloat = 0
        if let kopf { o = kopf.hoehe(bei: bounds.width) + 8; kopf.frame = CGRect(x: 0, y: 0, width: bounds.width, height: o); o -= 1 }
        let summe = teile.reduce(0) { $0 + $1.gewicht }, raum = gestapelt ? bounds.height - o : bounds.width
        var bis: CGFloat = 0
        for t in teile {
            let a = bis
            bis += t.gewicht
            let von = ((raum - 1) * a / summe).rounded(), ende = ((raum - 1) * bis / summe).rounded() + 1
            t.v.frame = gestapelt ? CGRect(x: 0, y: o + von, width: bounds.width, height: max(0, ende - von)) : CGRect(x: von, y: o, width: max(0, ende - von), height: max(0, bounds.height - o))
        }
    }
}

/// Nebeneinander in voller Höhe: feste Breiten, der Rest gleich verteilt.
final class Streifen: UIView {
    private let teile: [(v: UIView, breite: CGFloat?)]
    private let luecke: CGFloat
    init(_ teile: [(v: UIView, breite: CGFloat?)], luecke: CGFloat) { self.teile = teile; self.luecke = luecke; super.init(frame: .zero); teile.forEach { addSubview($0.v) } }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func layoutSubviews() {
        super.layoutSubviews()
        let fest = teile.reduce(0) { $0 + ($1.breite ?? 0) }, offene = teile.filter { $0.breite == nil }.count
        let rest = offene > 0 ? max(0, (bounds.width - fest - luecke * CGFloat(teile.count - 1)) / CGFloat(offene)) : 0
        var x: CGFloat = 0
        for t in teile {
            let b = t.breite ?? rest
            t.v.frame = CGRect(x: x.rounded(), y: 0, width: b.rounded(), height: bounds.height)
            x += b + luecke
        }
    }
}

/// Feld für die Unterschrift; Striche in 1000 × 300 wie am Turnierrechner.
final class Unterschriftsfeld: UIView {
    private var striche: [[Int]]
    private var schreibt = false
    private let s: Stil
    private let hoechstens: CGFloat
    private let fertig: ([[Int]]) -> Void

    init(_ s: Stil, _ striche: [[Int]], hoechstens: CGFloat, _ fertig: @escaping ([[Int]]) -> Void) {
        self.s = s
        self.striche = striche
        self.hoechstens = hoechstens
        self.fertig = fertig
        super.init(frame: .zero)
        isOpaque = false
        backgroundColor = .clear
        contentMode = .redraw
        isAccessibilityElement = true
        accessibilityTraits = .allowsDirectInteraction // auch mit VoiceOver schreibt der Finger
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    func setze(_ neu: [[Int]]) { if !schreibt && neu != striche { striche = neu; setNeedsDisplay() } }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let b = min(size.width, hoechstens * CGFloat(Regeln.feldB) / CGFloat(Regeln.feldH)).rounded(.down)
        return CGSize(width: b, height: (b * CGFloat(Regeln.feldH) / CGFloat(Regeln.feldB)).rounded(.down))
    }
    override func draw(_ rect: CGRect) {
        let kasten = UIBezierPath(roundedRect: bounds.insetBy(dx: 1, dy: 1), cornerRadius: s.e(0.5))
        s.papier.setFill()
        kasten.fill()
        s.leise.setStroke()
        kasten.lineWidth = 1
        kasten.stroke()
        func p(_ x: Int, _ y: Int) -> CGPoint { CGPoint(x: CGFloat(x) * bounds.width / CGFloat(Regeln.feldB), y: CGFloat(y) * bounds.height / CGFloat(Regeln.feldH)) }
        s.tinte.setStroke()
        for l in striche where l.count >= 2 {
            let weg = UIBezierPath()
            weg.lineWidth = max(3, 5 * bounds.width / CGFloat(Regeln.feldB))
            weg.lineCapStyle = .round
            weg.lineJoinStyle = .round
            weg.move(to: p(l[0], l[1]))
            if l.count == 2 { weg.addLine(to: CGPoint(x: p(l[0], l[1]).x + 0.1, y: p(l[0], l[1]).y)) }
            for i in stride(from: 2, to: l.count - 1, by: 2) { weg.addLine(to: p(l[i], l[i + 1])) }
            weg.stroke()
        }
    }

    private func punkt(_ t: UITouch) -> [Int] {
        let p = t.location(in: self)
        func auf(_ v: CGFloat, _ gesamt: CGFloat, _ n: Int) -> Int { gesamt > 0 ? min(n, max(0, Int((v / gesamt * CGFloat(n)).rounded()))) : 0 }
        return [auf(p.x, bounds.width, Regeln.feldB), auf(p.y, bounds.height, Regeln.feldH)]
    }
    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard let t = touches.first, striche.count < Regeln.maxStriche else { return }
        schreibt = true
        striche.append(punkt(t))
        setNeedsDisplay()
    }
    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) {
        guard schreibt, let t = touches.first, var l = striche.popLast() else { return }
        let bisher = striche.reduce(0) { $0 + $1.count }
        for x in event?.coalescedTouches(for: t) ?? [t] {
            let p = punkt(x)
            if hypot(Double(p[0] - l[l.count - 2]), Double(p[1] - l[l.count - 1])) < 5 || bisher + l.count >= Regeln.maxZahlen { continue }
            l += p
        }
        striche.append(l)
        setNeedsDisplay()
    }
    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) { schliesseAb() }
    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) { schliesseAb() }
    private func schliesseAb() { if schreibt { schreibt = false; fertig(striche) } }
}
