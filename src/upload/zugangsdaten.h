// Zugangsdaten für das Hochladen: Kennwörter und bestätigte Hostschlüssel.
//
// Kennwörter (Geheimspeicher):
// - nie in der Veranstaltungsdatei, nie in QSettings, nie in Meldungen;
// - dauerhaft nur im Speicher des Betriebssystems: macOS Schlüsselbund
//   (Security.framework), Windows Anmeldeinformationsverwaltung (wincred),
//   Linux Secret Service über libsecret (wenn beim Bauen vorhanden);
// - sonst bzw. auf Wunsch nur für die laufende Sitzung im Arbeitsspeicher.
// Der Geheimspeicher merkt sich gelesene Kennwörter für die Sitzung, damit
// der automatische Export mitten im Turnier keine Rückfrage des Systems
// auslöst (lies(..., false) fragt nie nach).
//
// Hostschlüssel (SFTP, Trust on first use): bestätigter SHA-256-Fingerabdruck
// je Server und Port, auf diesem Rechner in QSettings („hochladen/hostschluessel“).
// Ein Fingerabdruck ist kein Geheimnis.
#pragma once

#include <QString>

#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace tz {

class Geheimspeicher {
public:
    virtual ~Geheimspeicher() = default;
    // `rueckfrageErlaubt` false: nie einen Dialog des Systems zeigen (Arbeits-
    // oder Turnierablauf); dann ggf. kein Ergebnis.
    virtual std::optional<QString> lies(const QString &konto, bool rueckfrageErlaubt) = 0;
    // dauerhaft false: nur für diese Sitzung merken.
    virtual bool schreibe(const QString &konto, const QString &kennwort, bool dauerhaft, QString *fehler) = 0;
    virtual void entferne(const QString &konto) = 0;
    // Gibt es einen dauerhaften Speicher des Systems? Name für die Oberfläche.
    virtual bool dauerhaftMoeglich() const = 0;
    virtual QString name() const = 0;
};

// Nur Arbeitsspeicher (Tests, Selbsttest, Systeme ohne Speicher).
class SitzungsGeheimspeicher : public Geheimspeicher {
public:
    std::optional<QString> lies(const QString &konto, bool rueckfrageErlaubt) override;
    bool schreibe(const QString &konto, const QString &kennwort, bool dauerhaft, QString *fehler) override;
    void entferne(const QString &konto) override;
    bool dauerhaftMoeglich() const override { return false; }
    QString name() const override;

private:
    std::mutex m_mutex;
    std::map<QString, QString> m_kennwoerter;
};

// Der Geheimspeicher des Programms (System mit Sitzungs-Zwischenspeicher). Mit der Umgebungsvariablen
// TANZTURNIER_OHNE_SCHLUESSELBUND nur der Arbeitsspeicher: Testläufe setzen sie (main.cpp). Für macOS ist jeder
// frische Bau ein fremdes Programm und fragte sonst nach dem Kennwort des Schlüsselbunds.
Geheimspeicher &geheimspeicher();
// Ersetzt ihn (Tests, Selbsttest); nullptr = wieder der des Systems.
void setzeGeheimspeicher(std::unique_ptr<Geheimspeicher> speicher);

// Bestätigter Hostschlüssel (Base64 des SHA-256), leer = noch keiner.
QString bestaetigterHostschluessel(const QString &server, int port);
void bestaetigeHostschluessel(const QString &server, int port, const QString &fingerabdruck);
void vergissHostschluessel(const QString &server, int port);

} // namespace tz
