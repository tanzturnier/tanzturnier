// Farben, Tasten und Anordnung der Wertungsmaske, wie src/server/web/digi/digi.css.
// Angeordnet wird von Hand: Jeder Baustein sagt über sizeThatFits, wie hoch er bei gegebener Breite ist.
// Gegenstück: mobil/android/…/Bausteine.kt.
import UIKit

/// Farbtafel und Maß: `em` wächst mit „Aa“ und der Schriftgröße des Geräts.
struct Stil {
    let dunkel: Bool
    let em: CGFloat
    private func f(_ hell: Int, _ nacht: Int) -> UIColor { UIColor(hex: dunkel ? nacht : hell) }
    var papier: UIColor { f(0xf4f1ea, 0x0f141a) }
    var flaeche: UIColor { f(0xffffff, 0x1a222c) }
    var tinte: UIColor { f(0x1d2330, 0xeef1f4) }
    var leise: UIColor { f(0x5b6372, 0xa3adba) }
    var linie: UIColor { f(0xc9c3b4, 0x334050) }
    var akzent: UIColor { f(0x1d4f6e, 0xe0b64a) }
    var aufAkzent: UIColor { f(0xffffff, 0x141a21) }
    var gut: UIColor { f(0x1f7a45, 0x5fd08f) }
    var warn: UIColor { f(0x9a5b00, 0xf0b44c) }
    var warnFlaeche: UIColor { f(0xfff1d6, 0x3a2d12) }
    var fehler: UIColor { f(0xb3261e, 0xff8a80) }
    var fehlerFlaeche: UIColor { f(0xfde4e1, 0x3d1b19) }
    var gesperrt: UIColor { f(0xe4e0d6, 0x252e39) }
    let alarm = UIColor(hex: 0xb3261e)

    func e(_ x: Double) -> CGFloat { (CGFloat(x) * em).rounded() }
    @MainActor func faerbe(_ v: UIView, _ grund: UIColor, _ rand: UIColor = .clear, _ radius: Double = 0.7, _ dick: CGFloat = 2) {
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
        for t in teile where !t.v.isHidden {
            let h = t.v.hoehe(bei: innen)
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
            t.v.frame = CGRect(x: x, y: rand.top + ((innen - h[i]) / 2).rounded(.down), width: b[i], height: h[i])
            x += b[i]
        }
    }
}

/// Gleich breite Spalten: feste Zahl oder so viele, wie mit `mindest` Breite passen.
final class Raster: UIView {
    /// Wenige Teile nehmen die ganze Breite ein (nur ohne feste Spaltenzahl).
    var fuellend = false
    private let spalten: Int
    private let mindest: CGFloat
    private let luecke: CGFloat
    init(_ spalten: Int, mindest: CGFloat = 0, luecke: CGFloat) { self.spalten = spalten; self.mindest = mindest; self.luecke = luecke; super.init(frame: .zero) }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private func anordnung(_ gesamt: CGFloat) -> (n: Int, breite: CGFloat, hoehen: [CGFloat]) {
        let n = spalten > 0 ? spalten : min(fuellend ? max(1, subviews.count) : .max, max(1, Int((gesamt + luecke) / (mindest + luecke))))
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
        for (zeile, h) in a.hoehen.enumerated() {
            for i in zeile * a.n..<min(subviews.count, (zeile + 1) * a.n) {
                let links = (CGFloat(i % a.n) * (a.breite + luecke)).rounded()
                subviews[i].frame = CGRect(x: links, y: y, width: (CGFloat(i % a.n) * (a.breite + luecke) + a.breite).rounded() - links, height: h)
            }
            y += h + luecke
        }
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
        showsHorizontalScrollIndicator = false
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
    /// Nach langem Druck; der Tipp selbst zählt dann nicht mehr.
    var beiLangemDruck: (() -> Void)? {
        didSet { if oldValue == nil && beiLangemDruck != nil { addGestureRecognizer(UILongPressGestureRecognizer(target: self, action: #selector(lange))) } }
    }
    private(set) var an = false
    private var matt = false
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
        schrift.font = .boldSystemFont(ofSize: s.e(groesse))
        schrift.textAlignment = .center
        schrift.adjustsFontSizeToFitWidth = true
        schrift.minimumScaleFactor = 0.6
        beschrifte(text)
        ecke.font = .boldSystemFont(ofSize: s.e(0.85))
        ecke.isHidden = true
        addSubview(schrift)
        addSubview(ecke)
        isAccessibilityElement = true
        addAction(UIAction { _ in tu() }, for: .touchUpInside)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    func faerbe(_ grund: UIColor, _ rand: UIColor, _ farbe: UIColor, an: Bool = false, dick: CGFloat = 2) {
        self.an = an
        schrift.textColor = farbe
        ecke.textColor = farbe
        ecke.text = eckzeichen
        ecke.isHidden = !an || eckzeichen.isEmpty
        s.faerbe(self, grund, rand, radius, dick)
    }
    /// Übliche Farben einer wählbaren Taste.
    func waehle(_ an: Bool, _ grund: UIColor? = nil) {
        if an { faerbe(s.akzent, s.akzent, s.aufAkzent, an: true) } else { faerbe(grund ?? s.flaeche, s.linie, s.tinte) }
    }
    func frei(_ ja: Bool) { isEnabled = ja; matt = !ja; zeigeDruck() }
    func beschrifte(_ t: String) {
        if schrift.text == t { return }
        schrift.text = t
        schrift.numberOfLines = t.contains(" ") || t.contains("\n") ? 0 : 1 // ein einzelnes Wort wird eher kleiner als umbrochen
    }
    /// Zweite, kleine Zeile unter der Aufschrift. Die Farbe setzt danach `faerbe` oder `waehle`.
    func beschrifte(_ t: String, klein: String) {
        if schrift.text == "\(t)\n\(klein)" { return }
        let gross = schrift.font.pointSize
        let neu = NSMutableAttributedString(string: "\(t)\n", attributes: [.font: UIFont.boldSystemFont(ofSize: gross)])
        neu.append(NSAttributedString(string: klein, attributes: [.font: UIFont.boldSystemFont(ofSize: (gross * 0.48).rounded())]))
        schrift.numberOfLines = 0
        schrift.attributedText = neu
        schrift.textAlignment = .center
    }

    @objc private func lange(_ g: UILongPressGestureRecognizer) { if g.state == .began { beiLangemDruck?() } }

    override var isHighlighted: Bool { didSet { zeigeDruck() } }
    private func zeigeDruck() { alpha = matt ? 0.42 : isHighlighted ? 0.7 : 1 }

    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let g = schrift.sizeThatFits(CGSize(width: max(0, size.width - polster.left - polster.right), height: .greatestFiniteMagnitude))
        return CGSize(width: g.width.rounded(.up) + polster.left + polster.right, height: max(hoch, g.height.rounded(.up) + polster.top + polster.bottom))
    }
    override func layoutSubviews() {
        super.layoutSubviews()
        schrift.frame = bounds.inset(by: polster)
        let g = ecke.sizeThatFits(bounds.size)
        ecke.frame = CGRect(x: bounds.width - s.e(0.4) - g.width, y: s.e(0.2), width: g.width, height: g.height)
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

/// „Turnier · Runde“: Wird es eng, verliert nur das Turnier Zeichen, die Runde bleibt lesbar.
final class Kopfzeile: UIView {
    private let schrift: UILabel
    private let turnier: String
    private let runde: String
    init(_ schrift: UILabel, _ turnier: String, _ runde: String) {
        self.schrift = schrift
        self.turnier = turnier
        self.runde = runde
        super.init(frame: .zero)
        schrift.numberOfLines = 1
        schrift.text = turnier + ende
        addSubview(schrift)
        isAccessibilityElement = true
        accessibilityLabel = [turnier, runde].filter { !$0.isEmpty }.joined(separator: " · ")
        accessibilityTraits = .header
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    private var ende: String { runde.isEmpty ? "" : turnier.isEmpty ? runde : " · \(runde)" }
    private func breite(_ t: String) -> CGFloat { NSAttributedString(string: t, attributes: [.font: schrift.font as Any]).size().width.rounded(.up) }

    override func sizeThatFits(_ size: CGSize) -> CGSize { CGSize(width: min(size.width, breite(turnier + ende)), height: schrift.font.lineHeight.rounded(.up)) }
    override func layoutSubviews() {
        super.layoutSubviews()
        var t = turnier + ende
        var n = turnier.count
        while n > 1 && breite(t) > bounds.width {
            n -= 1
            t = turnier.prefix(n).trimmingCharacters(in: .whitespaces) + "…" + ende
        }
        if schrift.text != t { schrift.text = t }
        schrift.frame = bounds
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
        let kasten = UIBezierPath(roundedRect: bounds.insetBy(dx: 1, dy: 1), cornerRadius: s.e(0.7))
        s.flaeche.setFill()
        kasten.fill()
        s.linie.setStroke()
        kasten.lineWidth = 2
        kasten.setLineDash([8, 5], count: 2, phase: 0)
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
