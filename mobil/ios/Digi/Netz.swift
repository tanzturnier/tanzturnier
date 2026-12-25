import Foundation
import Network
import class NetworkExtension.NEHotspotNetwork
import Security

/// Suche und WebSocket-Verbindungen. Alles läuft auf dem Hauptthread.
final class Netz {
    var gefunden: (Rechner) -> Void = { _ in }
    var verschwunden: (Rechner) -> Void = { _ in }
    var offen: (Rechner) -> Void = { _ in }
    var getrennt: (Rechner) -> Void = { _ in }
    var nachricht: (Rechner, Nachricht) -> Void = { _, _ in }

    // MARK: Suche

    private var browser: NWBrowser?
    private var bekannt: [NWEndpoint: Rechner] = [:]

    /// Von vorn suchen: beim Start, nach dem Hintergrund und wenn lange nichts zu finden war.
    func sucheNeu() {
        browser?.stateUpdateHandler = nil
        browser?.browseResultsChangedHandler = nil
        browser?.cancel()
        let b = NWBrowser(for: .bonjourWithTXTRecord(type: "_tanzdigi._tcp", domain: "local."), using: NWParameters())
        b.browseResultsChangedHandler = { [weak self] alle, _ in self?.uebernimm(alle) }
        b.start(queue: .main)
        browser = b
    }

    private func uebernimm(_ alle: Set<NWBrowser.Result>) {
        var neu: [NWEndpoint: Rechner] = [:]
        for e in alle {
            guard case .bonjour(let txt) = e.metadata, let r = Rechner.lies(txt["k"] ?? "", Int(txt["p"] ?? "") ?? 0, txt["a"] ?? "") else { continue }
            neu[e.endpoint] = r
        }
        let vorher = bekannt
        bekannt = neu
        for (e, r) in neu where vorher[e] != r { gefunden(r) }
        let schluessel = Set(neu.values.map(\.schluessel))
        for r in Set(vorher.values) where !schluessel.contains(r.schluessel) { verschwunden(r) }
    }

    // MARK: Verbindungen

    private var verbindungen: [Rechner: NWConnection] = [:]

    func verbinde(_ r: Rechner) {
        guard let url = URL(string: "wss://\(r.adresse):\(r.p + 1)/") else { return }
        let ws = NWProtocolWebSocket.Options()
        ws.autoReplyPing = true
        ws.maximumMessageSize = 1 << 20
        let c = verbindung(.url(url), erwartet: r.k, ws: ws) { _ in }
        verbindungen[r] = c
        c.stateUpdateHandler = { [weak self, weak c] z in
            guard let self, let c, self.verbindungen[r] === c else { return }
            switch z {
            case .ready:
                self.offen(r)
                self.empfange(r, c)
            case .failed, .waiting: self.ende(r, c) // „waiting“: nicht erreichbar; der Takt versucht es wieder
            default: break
            }
        }
        c.start(queue: .main)
    }

    private func ende(_ r: Rechner, _ c: NWConnection) {
        guard verbindungen[r] === c else { return }
        verbindungen[r] = nil
        c.cancel()
        getrennt(r)
    }

    private func empfange(_ r: Rechner, _ c: NWConnection) {
        c.receiveMessage { [weak self] daten, kontext, _, fehler in
            guard let self, self.verbindungen[r] === c else { return }
            let art = (kontext?.protocolMetadata(definition: NWProtocolWebSocket.definition) as? NWProtocolWebSocket.Metadata)?.opcode
            if fehler != nil || art == .close || (daten == nil && art == nil) { self.ende(r, c); return }
            if let daten, let n = (try? JSONSerialization.jsonObject(with: daten)) as? Nachricht { self.nachricht(r, n) }
            self.empfange(r, c)
        }
    }

    func trenne(_ r: Rechner) {
        guard let c = verbindungen.removeValue(forKey: r) else { return }
        c.stateUpdateHandler = nil
        // Leere Nachricht zum Abschluss: Was davor kam, geht noch hinaus.
        let k = NWConnection.ContentContext(identifier: "ende", metadata: [NWProtocolWebSocket.Metadata(opcode: .close)])
        c.send(content: nil, contentContext: k, isComplete: true, completion: .contentProcessed { _ in c.cancel() })
        DispatchQueue.main.asyncAfter(deadline: .now() + 1) { c.cancel() }
    }

    func trenneAlle() { Array(verbindungen.keys).forEach { trenne($0) } }

    func sende(_ r: Rechner, _ n: Nachricht) {
        guard let c = verbindungen[r], let daten = try? JSONSerialization.data(withJSONObject: n) else { return }
        let k = NWConnection.ContentContext(identifier: "text", metadata: [NWProtocolWebSocket.Metadata(opcode: .text)])
        c.send(content: daten, contentContext: k, isComplete: true, completion: .idempotent)
    }

    /// Notlösung ohne Suche: Fingerabdruck bei der ersten Verbindung übernehmen; nil = nichts erreichbar.
    func frage(_ a: Adresse, _ fertig: @escaping (Rechner?) -> Void) {
        guard let port = NWEndpoint.Port(rawValue: UInt16(a.port)) else { fertig(nil); return }
        var antwort: ((Rechner?) -> Void)? = fertig
        var k = ""
        let c = verbindung(.hostPort(host: NWEndpoint.Host(a.host), port: port), erwartet: nil, ws: nil) { k = $0 }
        func schluss(_ r: Rechner?) {
            antwort?(r)
            antwort = nil
            c.stateUpdateHandler = nil
            c.cancel()
        }
        c.stateUpdateHandler = { z in
            switch z {
            case .ready: schluss(Rechner.lies(k, a.port, a.host))
            case .failed, .waiting: schluss(nil)
            default: break
            }
        }
        c.start(queue: .main)
        DispatchQueue.main.asyncAfter(deadline: .now() + 5) { if antwort != nil { schluss(nil) } }
    }

    /// Kein Zertifikat des Turnierrechners ist öffentlich beglaubigt; es zählt allein der Fingerabdruck. nil nur beim ersten Kontakt von Hand.
    private func verbindung(_ ziel: NWEndpoint, erwartet: String?, ws: NWProtocolWebSocket.Options?, gesehen: @escaping (String) -> Void) -> NWConnection {
        let tls = NWProtocolTLS.Options()
        sec_protocol_options_set_verify_block(tls.securityProtocolOptions, { _, vertrauen, urteil in
            let k = fingerabdruck(sec_trust_copy_ref(vertrauen).takeRetainedValue())
            if let k { gesehen(k) }
            urteil(k != nil && (erwartet == nil || k == erwartet))
        }, .main)
        let p = NWParameters(tls: tls)
        p.prohibitedInterfaceTypes = [.cellular]
        if let ws { p.defaultProtocolStack.applicationProtocols.insert(ws, at: 0) }
        return NWConnection(to: ziel, using: p)
    }

    // MARK: WLAN

    /// Der WLAN-Name braucht Apples Berechtigung „Access Wi-Fi Information“ (bauen.sh, DIGI_WLANNAME) und den Standort.
    static let wlanNameMoeglich = Bundle.main.object(forInfoDictionaryKey: "DigiWlanName") as? String == "YES"
    private(set) var wlan = ""

    func leseWlan() {
        guard Netz.wlanNameMoeglich else { return }
        NEHotspotNetwork.fetchCurrent { [weak self] n in DispatchQueue.main.async { self?.wlan = n?.ssid ?? "" } }
    }

    /// IPv4-Adresse im WLAN; im Simulator die des Macs.
    static var ip: String {
        var liste: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&liste) == 0 else { return "" }
        defer { freeifaddrs(liste) }
        var zeiger = liste
        while let a = zeiger?.pointee {
            zeiger = a.ifa_next
            guard let adresse = a.ifa_addr, adresse.pointee.sa_family == UInt8(AF_INET), String(cString: a.ifa_name) == "en0" else { continue }
            var text = [CChar](repeating: 0, count: Int(NI_MAXHOST))
            if getnameinfo(adresse, socklen_t(adresse.pointee.sa_len), &text, socklen_t(text.count), nil, 0, NI_NUMERICHOST) == 0 { return String(cString: text) }
        }
        return ""
    }
}

func fingerabdruck(_ vertrauen: SecTrust) -> String? {
    (SecTrustCopyCertificateChain(vertrauen) as? [SecCertificate])?.first.map { sha256(SecCertificateCopyData($0) as Data) }
}
