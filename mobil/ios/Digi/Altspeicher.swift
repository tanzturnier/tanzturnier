import UIKit
import WebKit

/// Liest den Speicher der Webseite aus Fassung 1 unter der Adresse des Turnierrechners, ohne sie zu laden (Altbestand.swift).
@MainActor
final class Altspeicher: NSObject, WKNavigationDelegate {
    private static let frist = 20.0 // danach beginnt die Wertung ohne den Altbestand
    private static var laufend: Altspeicher?
    private let web = WKWebView(frame: .zero)
    private var weiter: (([String: String]?) -> Void)?

    /// Ruft danach in jedem Fall `weiter`.
    static func hole(_ r: Rechner, _ ablage: Ablage, _ weiter: @escaping () -> Void) {
        let marke = Altbestand.marke(r.k)
        let alt = FileManager.default.urls(for: .libraryDirectory, in: .userDomainMask)[0].appendingPathComponent("WebKit")
        guard FileManager.default.fileExists(atPath: alt.path), ablage.lies(marke) == nil else { weiter(); return }
        laufend?.ende(nil)
        laufend = Altspeicher(r) { inhalt in
            if let inhalt { Altbestand.uebernimm(inhalt, ablage, r.k); _ = ablage.schreib(marke, ["erledigt": true]) }
            weiter()
        }
    }

    private init(_ r: Rechner, _ weiter: @escaping ([String: String]?) -> Void) {
        self.weiter = weiter
        super.init()
        web.navigationDelegate = self
        web.loadHTMLString("<!doctype html><title></title>", baseURL: URL(string: r.ursprung + "/"))
        DispatchQueue.main.asyncAfter(deadline: .now() + Self.frist) { [weak self] in MainActor.assumeIsolated { self?.ende(nil) } }
    }
    private func ende(_ inhalt: [String: String]?) {
        guard let w = weiter else { return }
        weiter = nil
        if Self.laufend === self { Self.laufend = nil }
        web.navigationDelegate = nil
        web.stopLoading()
        w(inhalt)
    }

    func webView(_ w: WKWebView, didFinish navigation: WKNavigation!) {
        w.evaluateJavaScript("(function(){var o={};for(var i=0;i<localStorage.length;i++){var k=localStorage.key(i);o[k]=localStorage.getItem(k)}return o})()") { [weak self] x, _ in
            self?.ende(x as? [String: String])
        }
    }
    func webView(_ w: WKWebView, didFail navigation: WKNavigation!, withError fehler: Error) { ende(nil) }
    func webView(_ w: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError fehler: Error) { ende(nil) }
    func webViewWebContentProcessDidTerminate(_ w: WKWebView) { ende(nil) }
}
