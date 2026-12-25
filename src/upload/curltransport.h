// Übertragung per libcurl (SFTP über libssh2, FTPES über TLS). Nur gebaut,
// wenn CMake ein libcurl mit SFTP und FTPS findet (TANZTURNIER_MIT_UPLOAD).
//
// - Zugangsdaten nur über CURLOPT_USERNAME/CURLOPT_PASSWORD (bzw.
//   CURLOPT_KEYPASSWD für einen Schlüssel), nie in der URL; keine
//   ausführliche Ausgabe von libcurl.
// - SFTP: Hostschlüssel immer gegen den bestätigten SHA-256 geprüft
//   (CURLOPT_SSH_HOST_PUBLIC_KEY_SHA256), bevor die Anmeldung beginnt.
//   Ohne bestätigten Schlüssel verbindet verbinde() nicht.
//   holeHostschluessel() liest nur den Schlüssel und bricht vor der
//   Anmeldung ab (für die Bestätigung im Dialog).
// - FTPES: explizites TLS für Steuer- und Datenverbindung (CURLUSESSL_ALL),
//   Zertifikat und Servername werden geprüft; auf macOS und Windows mit den
//   Zertifikaten des Systems (CURLSSLOPT_NATIVE_CA). Passives FTP.
// - Zeitlimits: Verbindungsaufbau 20 s, Antwort 30 s, Stillstand 30 s;
//   abbrechen() beendet eine laufende Anfrage binnen etwa einer Sekunde.
#pragma once

#include "upload.h"

#include <atomic>

namespace tz {

class CurlTransport final : public UploadTransport {
public:
    // `kennwort`: Kennwort des Benutzers bzw. Passphrase der Schlüsseldatei.
    // `fingerabdruck`: bestätigter Hostschlüssel (nur SFTP).
    CurlTransport(UploadZugang zugang, QString kennwort, QString fingerabdruck);
    ~CurlTransport() override;

    bool verbinde(UploadFehler &fehler) override;
    bool legeAb(const QString &pfad, const QByteArray &inhalt, UploadFehler &fehler) override;
    bool entferne(const QString &pfad, UploadFehler &fehler) override;
    bool lies(const QString &pfad, QByteArray &inhalt, bool &vorhanden, UploadFehler &fehler) override;
    void abbrechen() override { m_abbruch = true; }

    // Nur SFTP: Fingerabdruck des Hostschlüssels lesen, ohne sich anzumelden.
    // Leer bei Fehler (dann `fehler` gesetzt).
    static QString holeHostschluessel(const UploadZugang &zugang, UploadFehler &fehler,
                                      const std::atomic<bool> *abbruch = nullptr);

    // Ob dieses libcurl SFTP (mit Hostschlüssel-Prüfung) und FTPS kann.
    static bool verfuegbar(QString *grund = nullptr);

private:
    struct Impl;
    Impl *d;
    std::atomic<bool> m_abbruch{false};
};

// Fabrik für ServerZiel.
UploadTransportFabrik curlTransportFabrik(const UploadZugang &zugang, const QString &kennwort,
                                          const QString &fingerabdruck);

} // namespace tz
