import AVFoundation
import UIKit

/// Liest einen QR-Code mit der Rückkamera.
final class ScannerController: UIViewController, AVCaptureMetadataOutputObjectsDelegate {
    var gefunden: ((String) -> Void)?
    private let sitzung = AVCaptureSession()
    private let schlange = DispatchQueue(label: "digi.kamera")
    private var bild: AVCaptureVideoPreviewLayer?
    private var fertig = false

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        let zu = UIButton(configuration: .filled())
        zu.setTitle(text("abbrechen"), for: .normal)
        zu.addAction(UIAction { [weak self] _ in self?.dismiss(animated: true) }, for: .touchUpInside)
        zu.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(zu)
        NSLayoutConstraint.activate([
            zu.centerXAnchor.constraint(equalTo: view.centerXAnchor),
            zu.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor, constant: -24),
            zu.heightAnchor.constraint(greaterThanOrEqualToConstant: 52),
        ])
        AVCaptureDevice.requestAccess(for: .video) { erlaubt in
            DispatchQueue.main.async { [weak self] in
                if erlaubt { self?.starte() } else { self?.zeigeKeineKamera() }
            }
        }
    }

    private func starte() {
        guard let kamera = AVCaptureDevice.default(for: .video), let ein = try? AVCaptureDeviceInput(device: kamera),
              sitzung.canAddInput(ein) else { zeigeKeineKamera(); return }
        sitzung.addInput(ein)
        let aus = AVCaptureMetadataOutput()
        guard sitzung.canAddOutput(aus) else { zeigeKeineKamera(); return }
        sitzung.addOutput(aus)
        aus.setMetadataObjectsDelegate(self, queue: .main)
        aus.metadataObjectTypes = [.qr]
        let b = AVCaptureVideoPreviewLayer(session: sitzung)
        b.videoGravity = .resizeAspectFill
        b.frame = view.bounds
        view.layer.insertSublayer(b, at: 0)
        bild = b
        schlange.async { [sitzung] in sitzung.startRunning() }
    }

    private func zeigeKeineKamera() {
        let l = UILabel()
        l.text = text("keine_kamera")
        l.textColor = .white
        l.numberOfLines = 0
        l.textAlignment = .center
        l.frame = view.bounds.insetBy(dx: 24, dy: 120)
        l.autoresizingMask = [.flexibleWidth, .flexibleHeight]
        view.addSubview(l)
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        bild?.frame = view.bounds
    }

    override func viewWillDisappear(_ animated: Bool) {
        super.viewWillDisappear(animated)
        schlange.async { [sitzung] in if sitzung.isRunning { sitzung.stopRunning() } }
    }

    func metadataOutput(_ output: AVCaptureMetadataOutput, didOutput objekte: [AVMetadataObject], from connection: AVCaptureConnection) {
        guard !fertig, let inhalt = (objekte.first as? AVMetadataMachineReadableCodeObject)?.stringValue else { return }
        fertig = true
        dismiss(animated: true) { [gefunden] in gefunden?(inhalt) }
    }

    override var supportedInterfaceOrientations: UIInterfaceOrientationMask { .portrait }
}
