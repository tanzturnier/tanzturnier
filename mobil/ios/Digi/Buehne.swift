// Der Saal hinter Startseite, Warten und Quittung: Parkett, Scheinwerfer und Logo über die ganze Fläche, darüber Tafeln aus Glas.
// In der Wertung selbst nur Grundfarbe und Kopfband: Dort zählen die Zahlen. Gegenstück: mobil/android/…/Buehne.kt.
import CoreImage
import UIKit

/// Kühl und schwenkend: sucht oder sendet. Warm: verbunden, angekommen. Aus: nichts gefunden, keine Verbindung.
enum Licht { case aus, kalt, warm }
enum Figur { case keine, paar, haken }

private struct Saalfarben {
    let oben, unten, brettA, brettB, fuge, licht: UIColor
    init(_ dunkel: Bool, _ l: Licht) {
        let warm = l == .warm
        func f(_ hell: Int, _ hellWarm: Int, _ nacht: Int, _ nachtWarm: Int) -> UIColor { UIColor(hex: dunkel ? warm ? nachtWarm : nacht : warm ? hellWarm : hell) }
        oben = f(0xf7fafd, 0xfffdf8, 0x071030, 0x0b1230)
        unten = f(0xc9dbe6, 0xefe4cf, 0x103058, 0x1c2748)
        brettA = f(0xdfe9ef, 0xead6b0, 0x12325c, 0x3d3338)
        brettB = f(0xcfdde6, 0xe2caa0, 0x0e2950, 0x30293a)
        fuge = f(0x0b1e54, 0x6e460a, 0xa0cdff, 0xffd796).withAlphaComponent(dunkel ? warm ? 0.2 : 0.17 : warm ? 0.16 : 0.13)
        licht = f(0xffffff, 0xffe296, 0x96cdf0, 0xffb846).withAlphaComponent(dunkel ? 0.42 : warm ? 0.85 : 0.95)
    }
}

/// Wo das Paar steht, liegt auch der Lichtfleck.
private struct Lage {
    let flaeche: CGSize
    let quer: Bool
    var mitte: CGFloat { flaeche.width * (quer ? 0.27 : 0.5) }
    var fuesse: CGFloat { flaeche.height * (quer ? 0.74 : 0.56) }
    var horizont: CGFloat { fuesse - flaeche.height * (quer ? 0.11 : 0.07) }
}

/// Immer da, hinter allem und bis unter die Leisten des Systems.
final class Buehne: UIView {
    private struct Bild: Equatable { let dunkel: Bool, licht: Licht, figur: Figur, quer: Bool }
    private var bild: Bild?
    private var figur: Figurbild?
    private var strahl: Strahl?
    /// Oberkante der Tafel darunter: Sie verdeckt das Logo nie.
    var grenze = CGFloat.greatestFiniteMagnitude { didSet { if grenze != oldValue { figur?.grenze = grenze } } }

    override init(frame: CGRect) {
        super.init(frame: frame)
        isUserInteractionEnabled = false
        accessibilityElementsHidden = true
        clipsToBounds = true
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    /// Die Wertung deckt alles ab: nichts zeigen, nichts bewegen.
    func leere() {
        bild = nil
        figur = nil
        strahl = nil
        subviews.forEach { $0.removeFromSuperview() }
    }

    func zeige(_ s: Stil, _ licht: Licht, _ was: Figur, quer: Bool) {
        let alt = bild
        let neu = Bild(dunkel: s.dunkel, licht: licht, figur: was, quer: quer)
        if neu == alt { return }
        let blende = alt.map { $0.dunkel == neu.dunkel && $0.quer == neu.quer } ?? false // das Licht wechselt sanft
        if !blende { leere() }
        bild = neu
        let vorher = subviews
        let farben = Saalfarben(s.dunkel, licht)
        var dazu: [UIView] = [Boden(farben, quer)]
        strahl = licht == .aus ? nil : Strahl(s, farben, quer, schwenkt: licht == .kalt)
        if let strahl { dazu.append(strahl) }
        figur = was == .keine ? nil : Figurbild(s, was, quer, grenze)
        if let figur { dazu.append(figur) }
        for v in dazu {
            v.frame = bounds
            v.autoresizingMask = [.flexibleWidth, .flexibleHeight]
            addSubview(v)
            if blende && !(v === figur && alt?.figur == was) { v.alpha = 0 }
        }
        guard blende else { return }
        UIView.animate(withDuration: 0.6) { dazu.forEach { $0.alpha = 1 } } completion: { _ in vorher.forEach { $0.removeFromSuperview() } }
    }

    private final class Boden: UIView {
        private let f: Saalfarben
        private let quer: Bool
        init(_ f: Saalfarben, _ quer: Bool) { self.f = f; self.quer = quer; super.init(frame: .zero); contentMode = .redraw }
        required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
        override func draw(_ rect: CGRect) {
            guard let c = UIGraphicsGetCurrentContext() else { return }
            let l = Lage(flaeche: bounds.size, quer: quer)
            let b = bounds.width, h = bounds.height, y0 = l.horizont
            verlauf(c, [f.oben, f.unten], 0, y0)
            // Dielen laufen auf den Fluchtpunkt zu; Reihe n liegt zwischen den Tiefen n und n + 1.
            let diele: CGFloat = 150, tief = h - y0
            func x(_ i: Int, _ z: CGFloat) -> CGFloat { l.mitte + (CGFloat(i) - 0.5) * diele / z }
            for n in (1...9).reversed() {
                let nah = CGFloat(n) * 0.95, fern = nah + 0.95
                let weit = Int((b * fern / diele).rounded(.up)) + 1
                for i in -weit...weit {
                    ((i + n) % 2 == 0 ? f.brettA : f.brettB).setFill()
                    c.addLines(between: [CGPoint(x: x(i, fern), y: y0 + tief / fern), CGPoint(x: x(i + 1, fern), y: y0 + tief / fern),
                                         CGPoint(x: x(i + 1, nah), y: y0 + tief / nah), CGPoint(x: x(i, nah), y: y0 + tief / nah)])
                    c.closePath()
                    c.fillPath()
                }
            }
            f.fuge.setStroke()
            c.setLineWidth(1.5)
            let weit = Int((b * 9 / diele).rounded(.up))
            for i in -weit...weit { c.strokeLineSegments(between: [CGPoint(x: x(i, 9), y: y0 + tief / 9), CGPoint(x: x(i, 0.95), y: y0 + tief / 0.95)]) }
            c.clip(to: CGRect(x: 0, y: y0, width: b, height: tief))
            verlauf(c, [f.unten, f.unten.withAlphaComponent(0)], y0 + tief / 9, y0 + tief * 0.45, danach: false)
        }
        private func verlauf(_ c: CGContext, _ farben: [UIColor], _ von: CGFloat, _ bis: CGFloat, danach: Bool = true) {
            guard let g = CGGradient(colorsSpace: CGColorSpaceCreateDeviceRGB(), colors: farben.map(\.cgColor) as CFArray, locations: nil) else { return }
            c.drawLinearGradient(g, start: CGPoint(x: 0, y: von), end: CGPoint(x: 0, y: bis), options: danach ? [.drawsBeforeStartLocation, .drawsAfterEndLocation] : .drawsBeforeStartLocation)
        }
    }

    /// Kegel und Fleck, klein gemalt und weichgezeichnet, dann groß gezogen: So kostet das Schwenken nichts.
    private final class Strahl: UIView {
        private let schein: Schein
        init(_ s: Stil, _ f: Saalfarben, _ quer: Bool, schwenkt: Bool) {
            schein = Schein(s, f, quer, schwenkt)
            super.init(frame: .zero)
            addSubview(schein)
        }
        required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
        override func layoutSubviews() { super.layoutSubviews(); schein.richte(bounds.size) }
    }
    private final class Schein: Lebenszeichen {
        private let f: Saalfarben
        private let quer: Bool
        private let schwenkt: Bool
        private var gemalt = CGSize.zero
        init(_ s: Stil, _ f: Saalfarben, _ quer: Bool, _ schwenkt: Bool) { self.f = f; self.quer = quer; self.schwenkt = schwenkt; super.init(s) }
        required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

        /// Gedreht wird um die Lampe über dem Schirm. Rundum größer: Beim Schwenken darf kein Rand zu sehen sein.
        func richte(_ g: CGSize) {
            if g == gemalt || g.width <= 0 || g.height <= 0 { return }
            gemalt = g
            let ueber = g.width * 0.4
            let l = Lage(flaeche: g, quer: quer)
            let gross = CGSize(width: g.width + 2 * ueber, height: g.height + ueber)
            layer.anchorPoint = CGPoint(x: (l.mitte + ueber) / gross.width, y: (ueber - 60) / gross.height)
            bounds = CGRect(origin: .zero, size: gross)
            center = CGPoint(x: l.mitte, y: -60)
            layer.contents = male(l, ueber, gross)
        }
        override func bewege(ruhig: Bool) {
            layer.removeAnimation(forKey: "transform.rotation.z")
            if schwenkt && !ruhig { endlos(layer, "transform.rotation.z", -.pi / 36, .pi / 36, 3.2, zurueck: true) }
        }
        private func male(_ l: Lage, _ ueber: CGFloat, _ gross: CGSize) -> CGImage? {
            let klein: CGFloat = 1 / 8
            let format = UIGraphicsImageRendererFormat()
            format.scale = 1
            format.opaque = false
            let maler = UIGraphicsImageRenderer(size: CGSize(width: (gross.width * klein).rounded(.up), height: (gross.height * klein).rounded(.up)), format: format)
            let halb = 250 * (quer ? l.flaeche.height / 820 * 1.3 : max(1, l.flaeche.width / 560))
            let raum = CGColorSpaceCreateDeviceRGB()
            func richte(_ c: CGContext) { c.scaleBy(x: klein, y: klein); c.translateBy(x: ueber, y: ueber) }
            func farben(_ a: CGFloat, _ b: CGFloat) -> CGGradient? {
                CGGradient(colorsSpace: raum, colors: [a, b].map { f.licht.withAlphaComponent(f.licht.cgColor.alpha * $0).cgColor } as CFArray, locations: nil)
            }
            let kegel = maler.image { x in
                let c = x.cgContext
                richte(c)
                let unten = l.fuesse + 6
                c.addLines(between: [CGPoint(x: l.mitte - halb * 0.17, y: -60), CGPoint(x: l.mitte + halb * 0.17, y: -60), CGPoint(x: l.mitte + halb * 0.92, y: unten), CGPoint(x: l.mitte - halb * 0.92, y: unten)])
                c.closePath()
                c.clip()
                if let g = farben(0.8, 0.2) { c.drawLinearGradient(g, start: CGPoint(x: 0, y: -60), end: CGPoint(x: 0, y: unten), options: []) }
            }
            var weich = kegel
            // Auf dem Prozessor: Metal hält sonst eine Sperre auf seinem Shader-Cache, und macOS beendet die App beim Anhalten (0xDEAD10CC).
            if let ein = CIImage(image: kegel), let aus = CIContext(options: [.useSoftwareRenderer: true]).createCGImage(ein.applyingGaussianBlur(sigma: Double(12 * klein)), from: ein.extent) { weich = UIImage(cgImage: aus) }
            return maler.image { x in
                weich.draw(at: .zero)
                let c = x.cgContext
                richte(c)
                c.translateBy(x: l.mitte, y: l.fuesse)
                c.scaleBy(x: 1, y: 0.3)
                if let g = farben(1, 0) { c.drawRadialGradient(g, startCenter: .zero, startRadius: 0, endCenter: .zero, endRadius: halb * 0.9, options: []) }
            }.cgImage
        }
    }

    /// Das Paar mit Spiegelung im Parkett oder der goldene Haken.
    private final class Figurbild: UIView {
        var grenze: CGFloat { didSet { setNeedsLayout() } }
        private let haken: Bool
        private let quer: Bool
        private let bild: UIImageView
        private let spiegel: UIImageView
        private let auslauf = CAGradientLayer()

        init(_ s: Stil, _ was: Figur, _ quer: Bool, _ grenze: CGFloat) {
            haken = was == .haken
            self.quer = quer
            self.grenze = grenze
            let b = s.bild(haken ? "Haken" : "Logo")
            bild = UIImageView(image: b)
            spiegel = UIImageView(image: b)
            super.init(frame: .zero)
            // Gespiegelt und nach unten auslaufend; die Maske dreht sich mit.
            spiegel.transform = CGAffineTransform(scaleX: 1, y: -1)
            spiegel.alpha = 0.2
            spiegel.isHidden = haken
            auslauf.colors = [UIColor.black.cgColor, UIColor.clear.cgColor]
            auslauf.startPoint = CGPoint(x: 0.5, y: 1)
            auslauf.endPoint = CGPoint(x: 0.5, y: 0.6)
            spiegel.layer.mask = auslauf
            addSubview(spiegel)
            addSubview(bild)
        }
        required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
        override func safeAreaInsetsDidChange() { super.safeAreaInsetsDidChange(); setNeedsLayout() }
        override func layoutSubviews() {
            super.layoutSubviews()
            guard let g = bild.image?.size, g.height > 0 else { return }
            let l = Lage(flaeche: bounds.size, quer: quer)
            let seiten = g.width / g.height
            let oben = safeAreaInsets.top + (haken && !quer ? 80 : 16) // neben dem Haken steht der Knopf „Aa“
            let unten = quer ? min(l.fuesse, bounds.height - 16) : min(l.fuesse, grenze - 16)
            let platz = unten - oben
            var h = min(platz, bounds.height * (quer ? 0.6 : 0.45), bounds.width * (quer ? 0.44 : 0.86) / seiten)
            if haken { h = min(h, 180, platz * 0.6) }
            isHidden = h < 48
            if h < 48 { return }
            let fuss = (haken ? unten - (platz - h) / 2 : unten).rounded()
            let ort = CGRect(x: l.mitte - h * seiten / 2, y: fuss - h, width: h * seiten, height: h)
            bild.frame = ort
            spiegel.bounds = CGRect(origin: .zero, size: ort.size)
            spiegel.center = CGPoint(x: ort.midX, y: fuss + h / 2)
            CATransaction.begin()
            CATransaction.setDisableActions(true)
            auslauf.frame = spiegel.bounds
            CATransaction.commit()
        }
    }
}

/// Tafel aus Milchglas über der Bühne.
final class Glas: UIView {
    static let radius: CGFloat = 28
    /// Nach jeder neuen Anordnung.
    var beiLage: (() -> Void)?
    private let milch = UIVisualEffectView()

    init(_ s: Stil) {
        super.init(frame: .zero)
        milch.effect = UIBlurEffect(style: s.dunkel ? .systemUltraThinMaterialDark : .systemUltraThinMaterialLight)
        milch.contentView.backgroundColor = s.glas
        milch.clipsToBounds = true
        milch.layer.cornerRadius = Self.radius
        milch.layer.cornerCurve = .continuous
        milch.layer.borderWidth = 1
        milch.layer.borderColor = s.glasrand.cgColor
        milch.isUserInteractionEnabled = false
        addSubview(milch)
        layer.shadowColor = UIColor(hex: 0x0b1e54).cgColor
        layer.shadowOpacity = s.dunkel ? 0.4 : 0.16
        layer.shadowRadius = 18
        layer.shadowOffset = CGSize(width: 0, height: 10)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
    override func layoutSubviews() {
        super.layoutSubviews()
        milch.frame = bounds
        layer.shadowPath = UIBezierPath(roundedRect: bounds, cornerRadius: Self.radius).cgPath
        beiLage?()
    }
}

/// Kopf der Wertung: von Marineblau nach Petrol, in beiden Darstellungen dunkel.
final class Kopfband: UIView {
    override class var layerClass: AnyClass { CAGradientLayer.self }
    init(_ s: Stil) {
        super.init(frame: .zero)
        guard let l = layer as? CAGradientLayer else { return }
        l.colors = [s.kopf.cgColor, s.kopfEnde.cgColor]
        l.startPoint = CGPoint(x: 0, y: 0.5)
        l.endPoint = CGPoint(x: 1, y: 0.5)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }
}

/// Angaben zu zweit nebeneinander, oben klein was, darunter der Wert; passt eine IP-Adresse nicht in die halbe Breite, untereinander.
final class Angabenraster: UIView {
    private let s: Stil
    private let eng: Bool
    private var zuletzt: CGFloat = 0
    init(_ s: Stil, eng: Bool) { self.s = s; self.eng = eng; super.init(frame: .zero) }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    private var wertschrift: UIFont { .monospacedDigitSystemFont(ofSize: s.e(eng ? Grad.klein : Grad.text), weight: .semibold) }
    private func label(_ x: String, _ schrift: UIFont, _ farbe: UIColor) -> UILabel {
        let l = UILabel()
        l.text = x
        l.font = schrift
        l.textColor = farbe
        l.numberOfLines = 0
        return l
    }
    func angabe(_ was: String, _ wert: String, farbe: UIColor? = nil, punkt: Bool = false) {
        var teile: [Zeile.Teil] = punkt ? [Zeile.Teil(v: Pulspunkt(s), breite: .fest(18), hoch: 18)] : []
        teile.append(Zeile.Teil(v: label(wert, wertschrift, farbe ?? s.tinte), breite: .teil(1), links: punkt ? 4 : 0))
        let unten = Zeile(teile)
        let feld = Spalte([label(was, .systemFont(ofSize: s.e(Grad.klein)), s.leise), unten])
        feld.isAccessibilityElement = true
        feld.accessibilityLabel = "\(was): \(wert)"
        addSubview(feld)
    }

    private func anordnung(_ gesamt: CGFloat) -> (n: Int, breite: CGFloat, luecke: CGFloat, hoehen: [CGFloat]) {
        let luecke = s.r(2)
        let n = (gesamt - luecke) / 2 >= ("192.168.178.188" as NSString).size(withAttributes: [.font: wertschrift]).width ? 2 : 1
        let b = max(0, ((gesamt - luecke * CGFloat(n - 1)) / CGFloat(n)).rounded(.down))
        return (n, b, n == 2 ? luecke : luecke / 2, stride(from: 0, to: subviews.count, by: n).map { a in subviews[a..<min(subviews.count, a + n)].map { $0.hoehe(bei: b) }.max() ?? 0 })
    }
    override func sizeThatFits(_ size: CGSize) -> CGSize {
        let a = anordnung(size.width)
        return CGSize(width: size.width, height: a.hoehen.reduce(0, +) + a.luecke * CGFloat(max(0, a.hoehen.count - 1)))
    }
    override var intrinsicContentSize: CGSize { CGSize(width: UIView.noIntrinsicMetric, height: hoehe(bei: bounds.width > 0 ? bounds.width : 300)) }
    override func layoutSubviews() {
        super.layoutSubviews()
        if bounds.width != zuletzt { zuletzt = bounds.width; invalidateIntrinsicContentSize() }
        let a = anordnung(bounds.width)
        var y: CGFloat = 0
        for (zeile, h) in a.hoehen.enumerated() {
            for i in zeile * a.n..<min(subviews.count, (zeile + 1) * a.n) {
                subviews[i].frame = CGRect(x: CGFloat(i % a.n) * (a.breite + s.r(2)), y: y, width: a.breite, height: subviews[i].hoehe(bei: a.breite))
            }
            y += h + a.luecke
        }
    }
}
