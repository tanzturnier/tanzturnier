// QR-Codes zeigen und mit der Kamera lesen. Was darin steht, weiß nur Film.swift. Gegenstück: mobil/android/…/Kamera.kt.
import AVFoundation
import CoreImage.CIFilterBuiltins
import UIKit

enum Qr {
    static let ruhezone = 4
    private static let maler = CIContext()
    /// Ein Pixel je Modul, samt Ruhezone; von Apple kommt nur ein Modul Rand.
    static func code(_ text: String) -> CGImage? {
        let f = CIFilter.qrCodeGenerator()
        f.message = Data(text.utf8)
        f.correctionLevel = "M"
        guard let roh = f.outputImage else { return nil }
        let fehlt = CGFloat(ruhezone - 1)
        let ganz = roh.extent.insetBy(dx: -fehlt, dy: -fehlt)
        return maler.createCGImage(roh.composited(over: CIImage(color: .white).cropped(to: ganz)), from: ganz)
    }
}

/// Helligkeit des ganzen Geräts. Im Test ersetzt: Der Simulator nimmt keine an.
@MainActor enum Helligkeit {
    static var lies: () -> CGFloat = { UIScreen.main.brightness }
    static var setze: (CGFloat) -> Void = { UIScreen.main.brightness = $0 }
}

/// QR-Film, fünf Bilder je Sekunde, immer schwarz auf weiß; ganze Pixel je Modul, damit keine Kante verschwimmt.
/// Solange er zu sehen ist, leuchtet der Bildschirm voll.
final class Filmbild: UIView {
    private let codes: [UIImage]
    private let nummer: (Int) -> Void
    private var i = 0
    private var takt: Timer?
    private var vorher: CGFloat?

    init(_ bilder: [String], _ nummer: @escaping (Int) -> Void) {
        codes = bilder.compactMap { Qr.code($0).map { UIImage(cgImage: $0) } }
        self.nummer = nummer
        super.init(frame: .zero)
        backgroundColor = .white
        contentMode = .redraw
        accessibilityIgnoresInvertColors = true // umgekehrt liest ihn keine Kamera
        isAccessibilityElement = true
        accessibilityTraits = .image
        // Die Helligkeit gilt fürs ganze Gerät: im Hintergrund wieder wie vorher.
        NotificationCenter.default.addObserver(self, selector: #selector(leuchte), name: UIApplication.didBecomeActiveNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(dimme), name: UIApplication.willResignActiveNotification, object: nil)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        takt?.invalidate()
        takt = nil
        if window == nil { dimme(); return }
        leuchte()
        nummer(i + 1)
        if codes.count < 2 { return }
        let neu = Timer(timeInterval: 0.2, repeats: true) { [weak self] _ in MainActor.assumeIsolated { self?.weiter() } }
        RunLoop.main.add(neu, forMode: .common) // auch beim Rollen der Werte darunter
        takt = neu
    }
    private func weiter() { i = (i + 1) % codes.count; nummer(i + 1); setNeedsDisplay() }
    @objc private func leuchte() {
        guard window != nil, vorher == nil else { return }
        vorher = Helligkeit.lies()
        Helligkeit.setze(1)
    }
    @objc private func dimme() {
        if let vorher { Helligkeit.setze(vorher) }
        vorher = nil
    }

    override func draw(_ rect: CGRect) {
        UIColor.white.setFill()
        UIRectFill(bounds)
        guard codes.indices.contains(i), let c = UIGraphicsGetCurrentContext() else { return }
        let n = codes[i].size.width, fein = contentScaleFactor
        let seite = max(1, (min(bounds.width, bounds.height) * fein / n).rounded(.down)) * n / fein
        func ganz(_ x: CGFloat) -> CGFloat { (x * fein).rounded(.down) / fein }
        c.interpolationQuality = .none
        codes[i].draw(in: CGRect(x: ganz((bounds.width - seite) / 2), y: ganz((bounds.height - seite) / 2), width: seite, height: seite))
    }
}

/// Kamerabild, das QR-Codes meldet. Läuft nur, solange es zu sehen und die App vorn ist.
final class Kamera: UIView, AVCaptureMetadataOutputObjectsDelegate {
    private let gelesen: (String) -> Void
    private let fehler: () -> Void
    private let aufnahme = AVCaptureSession()
    private let reihe = DispatchQueue(label: "kamera") // Start und Stopp dauern, nie auf dem Hauptthread
    private var bereit = false

    override class var layerClass: AnyClass { AVCaptureVideoPreviewLayer.self }

    init(_ gelesen: @escaping (String) -> Void, _ fehler: @escaping () -> Void) {
        self.gelesen = gelesen
        self.fehler = fehler
        super.init(frame: .zero)
        backgroundColor = .black
        (layer as? AVCaptureVideoPreviewLayer)?.videoGravity = .resizeAspectFill
        let nc = NotificationCenter.default
        nc.addObserver(self, selector: #selector(laufe), name: UIApplication.willEnterForegroundNotification, object: nil)
        nc.addObserver(self, selector: #selector(halte), name: UIApplication.didEnterBackgroundNotification, object: nil)
        nc.addObserver(self, selector: #selector(gestoert), name: .AVCaptureSessionRuntimeError, object: aufnahme)
    }
    required init?(coder: NSCoder) { fatalError("nicht aus einer Datei") }

    /// false: keine Kamera oder keine Erlaubnis.
    private func richteEin() -> Bool {
        let aus = AVCaptureMetadataOutput()
        guard let k = AVCaptureDevice.default(for: .video), let ein = try? AVCaptureDeviceInput(device: k), aufnahme.canAddInput(ein), aufnahme.canAddOutput(aus) else { return false }
        aufnahme.addInput(ein)
        aufnahme.addOutput(aus)
        guard aus.availableMetadataObjectTypes.contains(.qr) else { return false }
        aus.metadataObjectTypes = [.qr]
        aus.setMetadataObjectsDelegate(self, queue: .main)
        (layer as? AVCaptureVideoPreviewLayer)?.session = aufnahme
        return true
    }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        if window == nil { halte(); return }
        if !bereit { bereit = richteEin() }
        if bereit { laufe() } else { DispatchQueue.main.async { [weak self] in self?.gestoert() } }
    }
    @objc private func laufe() {
        guard bereit, window != nil else { return }
        reihe.async { [aufnahme] in if !aufnahme.isRunning { aufnahme.startRunning() } }
    }
    @objc private func halte() { reihe.async { [aufnahme] in if aufnahme.isRunning { aufnahme.stopRunning() } } }
    @objc private func gestoert() { DispatchQueue.main.async { [weak self] in if let self, self.window != nil { self.fehler() } } }

    /// Das Bild steht aufrecht, auch wenn das Gerät quer liegt.
    override func layoutSubviews() {
        super.layoutSubviews()
        guard let c = (layer as? AVCaptureVideoPreviewLayer)?.connection, c.isVideoOrientationSupported, let o = window?.windowScene?.interfaceOrientation else { return }
        c.videoOrientation = AVCaptureVideoOrientation(rawValue: o.rawValue) ?? .portrait
    }

    func metadataOutput(_ output: AVCaptureMetadataOutput, didOutput objekte: [AVMetadataObject], from connection: AVCaptureConnection) {
        guard window != nil else { return }
        for x in objekte { if let t = (x as? AVMetadataMachineReadableCodeObject)?.stringValue { gelesen(t) } }
    }
}
