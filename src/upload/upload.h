// Hochladen des Webseiten-Exports auf einen Server (SFTP oder FTPES),
// docs/html-export.md, Abschnitt „Hochladen“.
//
// Aufbau:
// - ServerZiel (ExportZiel): lässt zuerst den lokalen Ordner schreiben und
//   gleicht dann den Server mit dem lokalen Ordner ab. Was tatsächlich auf
//   dem Server liegt, merkt sich ein Abgleichstand je Server und Verzeichnis
//   im lokalen Ordner (`.tanzturnier-hochgeladen`). Hochgeladen wird jede
//   eigene Datei, deren Inhalt vom Abgleichstand abweicht; entfernt wird,
//   was im Abgleichstand steht, aber nicht mehr erzeugt wird. Bricht ein
//   Lauf ab, holt der nächste das Fehlende nach (auch bei „nur geänderte“).
// - UploadTransport: austauschbare Übertragung (curltransport.h für echte
//   Server, in den Tests eine Attrappe). Die Logik hier kennt kein Netz.
//
// Sicherheit:
// - SFTP nur mit bestätigtem Hostschlüssel (SHA-256-Fingerabdruck je Server,
//   hostschluessel.h). Ohne bestätigten Schlüssel baut ServerZiel keine
//   Verbindung auf; ein geänderter Schlüssel bricht den Lauf sofort ab.
//   Bestätigt wird nur im Exportdialog („Verbindung testen“), nie im
//   Arbeits-Thread.
// - FTPES nur mit gültigem TLS-Zertifikat (explizites TLS, AUTH TLS, auch
//   für die Datenverbindung). Eine Abschaltung der Prüfung gibt es nicht.
// - Kennwörter gehen nur über die Transport-Schnittstelle; sie stehen nie
//   in URLs, Einstellungen, Meldungen oder Protokollen (geheimspeicher.h).
#pragma once

#include "html/htmlexport.h"

#include <QByteArray>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>

namespace tz {

enum class UploadProtokoll { Sftp = 0, Ftpes = 1 };

// Zugangsdaten ohne Kennwort (das liegt im Geheimspeicher).
struct UploadZugang {
    UploadProtokoll protokoll = UploadProtokoll::Sftp;
    QString server;
    int port = 0; // 0 = Vorgabe des Protokolls (22 bzw. 21)
    QString benutzer;
    QString verzeichnis;              // Zielverzeichnis auf dem Server ("" = Anmeldeverzeichnis)
    bool veranstaltungAnhaengen = false; // Unterverzeichnis mit dem Veranstaltungsnamen
    QString schluesseldatei;          // nur SFTP: privater SSH-Schlüssel statt Kennwort

    int portOderVorgabe() const;
    bool vollstaendig() const { return !server.trimmed().isEmpty() && !benutzer.trimmed().isEmpty(); }
    // Schlüssel für Geheimspeicher und Abgleichstand: "sftp://benutzer@server:port".
    QString konto() const;
};

// Für Anzeigen: "SFTP" / "FTPES".
QString uploadProtokollName(UploadProtokoll p);

// Verzeichnisname aus dem Veranstaltungstitel: nur Buchstaben a–z, Ziffern,
// "-" und "_", Umlaute umschrieben, sonst "-"; höchstens 60 Zeichen.
QString uploadVerzeichnisName(const QString &veranstaltung);
// Zielverzeichnis auf dem Server samt angehängtem Veranstaltungsnamen, ohne
// abschließenden "/". Führender "/" = absolut, sonst relativ zum Anmeldeverzeichnis.
// Bestandteile "." und ".." werden verworfen.
QString uploadZielverzeichnis(const UploadZugang &z, const QString &veranstaltung);

// Fingerabdruck eines SSH-Hostschlüssels: Base64 des SHA-256 (44 Zeichen,
// wie ihn libcurl für die Prüfung erwartet).
QString hostschluesselFingerabdruck(const QByteArray &schluessel);
// Anzeigeform wie bei OpenSSH: "SHA256:" + Base64 ohne "=".
QString hostschluesselAnzeige(const QString &fingerabdruck);

enum class Hostschluesselpruefung { Bestaetigt, Unbekannt, Geaendert };
// Vergleich mit dem gespeicherten Fingerabdruck (leer = noch keiner bestätigt).
Hostschluesselpruefung pruefeHostschluessel(const QString &gespeichert, const QString &tatsaechlich);

struct UploadFehler {
    enum class Art {
        Keiner,
        Verbindung,          // Server nicht erreichbar, Zeitlimit, Abbruch der Verbindung
        Anmeldung,           // Benutzer/Kennwort/Schlüssel abgelehnt
        HostschluesselUnbekannt,
        HostschluesselGeaendert,
        Zertifikat,          // TLS-Zertifikat ungültig oder nicht vertrauenswürdig
        Datei,               // einzelne Datei/Verzeichnis abgelehnt (Rechte, Platz)
        Abgebrochen,
        Konfiguration,       // unvollständige Angaben, kein Kennwort, Build ohne Hochladen
    };
    Art art = Art::Keiner;
    QString text;            // lesbar, ohne Zugangsdaten
    QString fingerabdruck;   // bei Hostschlüssel-Fehlern: der vom Server gezeigte (falls bekannt)

    explicit operator bool() const { return art != Art::Keiner; }
    // Fehler, nach denen kein weiterer Versuch im selben Lauf sinnvoll ist.
    bool beendetLauf() const { return art != Art::Datei && art != Art::Keiner; }
};

// Eine Verbindung zu einem Server. Pfade sind vollständige Pfade auf dem
// Server ("verzeichnis/datei", führender "/" = absolut). Alle Aufrufe kommen
// aus einem Thread; nur abbrechen() darf aus einem anderen kommen.
class UploadTransport {
public:
    virtual ~UploadTransport() = default;
    // Stellt die Verbindung her und prüft die Identität des Servers, bevor
    // Zugangsdaten gesendet werden (SFTP: Hostschlüssel, FTPES: Zertifikat).
    virtual bool verbinde(UploadFehler &fehler) = 0;
    // Legt eine Datei ab; fehlende Verzeichnisse werden angelegt.
    virtual bool legeAb(const QString &pfad, const QByteArray &inhalt, UploadFehler &fehler) = 0;
    // Entfernt eine Datei; eine schon fehlende Datei gilt als entfernt.
    virtual bool entferne(const QString &pfad, UploadFehler &fehler) = 0;
    virtual void abbrechen() = 0;
};

// Erzeugt die Verbindung für einen Lauf (pro Lauf eine neue).
using UploadTransportFabrik = std::function<std::unique_ptr<UploadTransport>()>;

// Abgleichstand eines Servers im lokalen Exportordner.
struct UploadAbgleich {
    QStringList hochgeladen; // relativ zum Zielordner
    QStringList entfernt;    // auf dem Server entfernt
    QStringList offen;       // nicht übertragen (Fehler oder Abbruch)
    UploadFehler fehler;     // erster Fehler, der den Lauf beendet hat (oder letzter Dateifehler)
};

class ServerZiel final : public ExportZiel {
public:
    // `fingerabdruck`: bestätigter Hostschlüssel (nur SFTP; leer = keiner).
    // `veranstaltung`: Titel für „Veranstaltungsname an Verzeichnis anhängen“.
    ServerZiel(UploadZugang zugang, QString fingerabdruck, QString veranstaltung, UploadTransportFabrik fabrik);

    QString beschreibung() const override;
    // Lokaler Ordner, danach Abgleich mit dem Server. Das Ergebnis ist nur ok,
    // wenn beides gelang; Fehler beim Hochladen stehen in `fehler`.
    HtmlExportErgebnis uebernimm(const HtmlExportPlan &plan) override;
    void abbrechen() override;

    // Nur der Abgleich eines schon geschriebenen lokalen Exports (Export von Hand).
    UploadAbgleich gleicheAb(const QString &zielordner, const HtmlExportErgebnis &lokal);
    QString zielverzeichnis() const { return m_verzeichnis; }

private:
    UploadZugang m_zugang;
    QString m_fingerabdruck;
    QString m_verzeichnis;
    UploadTransportFabrik m_fabrik;
    std::atomic<bool> m_abbruch{false};
    std::mutex m_mutex; // schützt m_transport gegen abbrechen() aus einem anderen Thread
    UploadTransport *m_transport = nullptr;
};

// Name der Datei mit dem Abgleichstand im lokalen Exportordner.
QString uploadAbgleichDatei();

// Ergänzt Fehlermeldung und Ergebnis um den Abgleich (für Meldungen).
void uebernimmAbgleich(HtmlExportErgebnis &erg, const UploadAbgleich &a);

} // namespace tz
