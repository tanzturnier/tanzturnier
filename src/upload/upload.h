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
// - Schutz fremder Inhalte: Neben den Seiten liegt eine kleine Kennungsdatei
//   (`tanzturnier-kennung.txt`: Prüfwerte der Veranstaltung und des Rechners,
//   nichts Lesbares). Liegt im Zielverzeichnis eine andere Veranstaltung, der
//   Export eines anderen Rechners oder eine fremde index.html, wird nichts
//   übertragen und nichts entfernt; überschreiben lässt sich nur im Dialog.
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
    bool veranstaltungAnhaengen = true; // Unterverzeichnis mit dem Veranstaltungsnamen
    // Name dieses Unterverzeichnisses; leer = aus dem Titel. Nach dem ersten
    // Hochladen festgehalten, damit ein geänderter Titel die Adresse nicht ändert.
    QString unterverzeichnis;
    QString webadresse;               // Adresse des Zielverzeichnisses im Internet ("" = unbekannt, nur für Anzeige und Link)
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
// Adresse der Übersicht im Internet, samt angehängtem Veranstaltungsnamen und
// abschließendem "/"; leer ohne gültige Webadresse. Ohne Schema gilt https.
QString uploadWebadresse(const UploadZugang &z, const QString &veranstaltung);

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
        FremderInhalt,       // Zielverzeichnis gehört einer anderen Veranstaltung, einem anderen Rechner oder ist fremd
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
    // Später ohne Zutun neu versuchen? Nicht nach abgelehnter Anmeldung (der
    // Anbieter könnte das Konto sperren) oder wenn jemand entscheiden muss.
    bool voruebergehend() const { return art == Art::Verbindung || art == Art::Datei; }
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
    // Liest eine kleine Datei (Kennung, höchstens einige KB; mehr wird
    // abgeschnitten). Fehlt sie, ist das kein Fehler: `vorhanden` = false.
    virtual bool lies(const QString &pfad, QByteArray &inhalt, bool &vorhanden, UploadFehler &fehler) = 0;
    virtual void abbrechen() = 0;
};

// Prüft auf einer bestehenden Verbindung das Schreibrecht im Zielverzeichnis:
// legt eine Probedatei ab und entfernt sie wieder.
bool pruefeSchreibrecht(UploadTransport &transport, const QString &zielverzeichnis, UploadFehler &fehler);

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

    // Wem die Seiten im Zielverzeichnis gehören: Kennung der Veranstaltung und
    // dieses Rechners (beliebige Texte; auf den Server gehen nur Prüfwerte).
    void setzeHerkunft(const QString &veranstaltung, const QString &rechner);
    // Fremden Inhalt im Zielverzeichnis überschreiben – nur nach Rückfrage im Dialog.
    void setzeUeberschreiben(bool an) { m_ueberschreiben = an; }

    QString beschreibung() const override;
    // Lokaler Ordner, danach Abgleich mit dem Server. Das Ergebnis ist nur ok,
    // wenn beides gelang; Fehler beim Hochladen stehen in `fehler`.
    HtmlExportErgebnis uebernimm(const HtmlExportPlan &plan) override;
    void abbrechen() override;

    // Nur der Abgleich eines schon geschriebenen lokalen Exports (Export von Hand).
    UploadAbgleich gleicheAb(const QString &zielordner, const HtmlExportErgebnis &lokal);
    // Entfernt alles, was dieser Ordner dort veröffentlicht hat, samt Kennung.
    UploadAbgleich nimmVomServer(const QString &zielordner);
    QString zielverzeichnis() const { return m_verzeichnis; }

private:
    UploadAbgleich gleicheAb(const QString &zielordner, const HtmlExportErgebnis &lokal, bool raeumen);
    // Wie viel vom Abgleichstand noch gilt, nach dem Inhalt des Zielverzeichnisses.
    enum class Dort { Unveraendert, AllesNeu, StandUngueltig };
    bool pruefeInhalt(UploadTransport &transport, const QStringList &eigene, const std::map<QString, QString> &stand, Dort &dort, UploadFehler &fehler);
    bool eigeneKennung(const QByteArray &inhalt, bool eigenerStand) const;
    bool pruefeFremdeKennung(const QByteArray &inhalt, Dort &dort, UploadFehler &fehler) const;
    bool sucheFremdeDatei(UploadTransport &transport, const QStringList &eigene, const std::map<QString, QString> &stand, QString &fremd, UploadFehler &fehler) const;
    struct Lauf;
    UploadFehler pruefeZugang() const;
    void uebertrage(Lauf &l, UploadTransport &transport, bool raeumen);
    bool abgebrochen(UploadAbgleich &a) const;
    bool beginne(Lauf &l, UploadTransport &transport, bool raeumen);
    bool ladeHoch(Lauf &l, UploadTransport &transport, bool weiter);
    void entferneAlte(Lauf &l, UploadTransport &transport, bool raeumen);
    QByteArray kennung() const;
    UploadZugang m_zugang;
    QString m_fingerabdruck;
    QString m_verzeichnis;
    QByteArray m_veranstaltung, m_rechner; // Prüfwerte für die Kennungsdatei
    bool m_kennungAktuell = false;         // liegt schon richtig dort, nicht neu schreiben
    QByteArray m_rechnerAlt;               // Prüfwert der ersten Fassung (ohne Veranstaltung), gilt weiter als eigener
    bool m_ueberschreiben = false;
    UploadTransportFabrik m_fabrik;
    std::atomic<bool> m_abbruch{false};
    std::mutex m_mutex; // schützt m_transport gegen abbrechen() aus einem anderen Thread
    UploadTransport *m_transport = nullptr;
};

// Name der Datei mit dem Abgleichstand im lokalen Exportordner.
QString uploadAbgleichDatei();

// Name der Kennungsdatei im Zielverzeichnis auf dem Server.
QString uploadKennungsDatei();

// Ergänzt Fehlermeldung und Ergebnis um den Abgleich (für Meldungen).
void uebernimmAbgleich(HtmlExportErgebnis &erg, const UploadAbgleich &a);

} // namespace tz
