// TLS-Identität eines Rechners für den Mehrplatzbetrieb: selbst erzeugtes
// Schlüsselpaar (EC P-256) und selbstsigniertes Zertifikat über OpenSSL
// libcrypto. Qt selbst kann keine Schlüssel/Zertifikate erzeugen.
//
// Vertrauen entsteht nicht über eine Zertifizierungsstelle, sondern über
// Anheften: Der Arbeitsplatz merkt sich den SHA-256-Fingerabdruck, den der
// Hauptrechner bei der Kopplung mit dem Kopplungscode bestätigt hat
// (siehe verbindung.h). Konzept: docs/architektur/mehrplatz.md, Abschnitt 9.
#pragma once

#include <QSslCertificate>
#include <QSslKey>
#include <QString>

#include <optional>

namespace tz::netz {

struct Identitaet {
    QSslKey schluessel;
    QSslCertificate zertifikat;

    bool gueltig() const { return !schluessel.isNull() && !zertifikat.isNull(); }
    QString fingerabdruck() const;
};

// SHA-256 über das DER-kodierte Zertifikat, Kleinbuchstaben-Hex (64 Zeichen).
QString fingerabdruck(const QSslCertificate &zertifikat);

// Schlüsseltyp für neue Identitäten. Beim OpenSSL-Backend von Qt EC P-256;
// bei jedem anderen Backend (Windows: „schannel“) RSA 3072 im PKCS#1-Format,
// denn Schannel konnte den EC-Schlüssel serverseitig nicht importieren
// (Windows-Erstbau 2026-12-19: „Failed to import private key“, 0x80092002).
// Umgebungsvariable TANZTURNIER_NETZ_SCHLUESSEL=ec|rsa erzwingt einen Typ.
QSsl::KeyAlgorithm schluesseltypFuerBackend();

// Einzeilige Beschreibung der TLS-Umgebung für Protokoll und Tests: aktives
// und verfügbare Backends, TLS-Bibliothek, unterstützte Funktionen, Schlüsseltyp.
QString tlsUmgebung();

// Neues Schlüsselpaar + Zertifikat (gültig 10 Jahre, CN = rechnerName).
std::optional<Identitaet> identitaetErzeugen(const QString &rechnerName, QString *fehler = nullptr);

// Lädt `<verzeichnis>/netz-schluessel.pem` und `netz-zertifikat.pem` oder
// erzeugt beide neu. Der Schlüssel wird nur für den Eigentümer lesbar
// angelegt (0600). Den Ort legt Stufe 2 fest (Einstellungen des Rechners).
// Hinweis Windows: die Unix-Rechte wirken dort nicht (Qt setzt nur das
// Schreibschutz-Attribut); Schutz nur über das Benutzerprofil (arc42-Risiko).
std::optional<Identitaet> identitaetLadenOderErzeugen(const QString &verzeichnis,
                                                      const QString &rechnerName,
                                                      QString *fehler = nullptr);

// Beide Dateien sind da, lassen sich aber nicht lesen. Dann hilft auch kein Neustart: Ersetzt werden sie nie von selbst.
bool identitaetBeschaedigt(const QString &verzeichnis);

} // namespace tz::netz
