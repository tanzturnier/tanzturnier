// Exporteinstellungen je Veranstaltung und automatischer Webseiten-Export
// nach jeder entschiedenen Runde (docs/html-export.md, „Automatisch nach
// jeder Runde“).
//
// Gespeichert wird auf diesem Rechner (QSettings) unter der Kennung der
// Veranstaltung, nicht in der Veranstaltungsdatei: der Zielordner ist ein
// Pfad dieses Rechners, und im Netzbetrieb mit bis zu 30 Rechnern soll nicht
// jeder Rechner exportieren, der die Datei öffnet. Ohne Kennung (neue,
// noch nie gespeicherte Veranstaltung) gibt es keinen automatischen Export.
//
// Ausgelöst wird er sofort nach einer entschiedenen Runde und beim Abschluss
// (ausloesen), außerdem kurz nach jeder anderen Änderung, die auf den Seiten
// sichtbar wäre: Korrektur, „Zurück“, Wiederöffnen, Ausfall, neue Meldungen
// (aenderung). Scheitert das Hochladen vorübergehend, versucht es das
// Programm von selbst erneut.
//
// Der automatische Export kopiert im Thread der Oberfläche nur die
// Veranstaltung. Inhalte erzeugen, mit dem letzten Stand vergleichen und
// Dateien schreiben geschieht in einem Arbeits-Thread: Bei einer großen
// Veranstaltung dauert schon das Erzeugen über eine halbe Sekunde. Es läuft
// höchstens ein Export gleichzeitig; weitere Auslöser warten in einer Schlange.
// Fehler erscheinen als Meldung (Statuszeile) und halten den Ablauf nie an.
//
// Threads: Der Arbeits-Thread bekommt nur Kopien (Veranstaltung, Optionen,
// Zielordner, gemeinsam genutztes, zustandsloses ExportZiel) und meldet sein
// Ergebnis per Queued-Aufruf zurück; Modell, QSettings, Schlange und Signale
// gehören allein dem Thread der Oberfläche. Der Destruktor wartet auf einen
// angefangenen Schreibvorgang; eine danach noch ausstehende Rückmeldung
// verwirft Qt mit dem Objekt.
#pragma once

#include "html/htmlexport.h"
#include "kern/modell.h"
#include "upload/upload.h"

#include <QObject>
#include <QThreadPool>
#include <QTimer>

class QWidget;

#include <memory>
#include <optional>
#include <vector>

namespace tz {

struct ExportEinstellungen {
    QString ordner;
    // Umfang, Turnier, „nur geänderte“ und Zeitstempel werden nicht gespeichert.
    HtmlExportOptionen optionen;
    bool live = false; // nach jeder entschiedenen Runde automatisch exportieren
    // Nach dem Export auf einen Server hochladen (src/upload). Ohne Kennwort:
    // das liegt nur im Geheimspeicher (upload/zugangsdaten.h).
    bool hochladen = false;
    UploadZugang upload;
};

// Ob dieses Programm hochladen kann (mit libcurl gebaut, libcurl tauglich).
bool hochladenVerfuegbar(QString *grund = nullptr);
// Wohin ein Export mit diesen Einstellungen geht: lokaler Ordner oder Server.
// Liest Kennwort (ohne Rückfrage des Systems) und bestätigten Hostschlüssel
// im Thread der Oberfläche; das Ergebnis darf im Arbeits-Thread laufen.
std::shared_ptr<ExportZiel> exportZiel(const Veranstaltung &v, const ExportEinstellungen &e);
// Allgemeine Zugangsdaten (ohne Kennwort) für neue Veranstaltungen vorschlagen.
UploadZugang zuletztGenutzterZugang();
void merkeZugang(const UploadZugang &z);

// Einstellungen je Veranstaltung möglich (Kennung vorhanden)?
bool exportEinstellungenMoeglich(const Veranstaltung &v);
std::optional<ExportEinstellungen> ladeExportEinstellungen(const Veranstaltung &v);
void speichereExportEinstellungen(const Veranstaltung &v, const ExportEinstellungen &e);
// „Speichern unter“ vergibt eine neue Kennung: Einstellungen übernehmen, aber
// ohne automatischen Export – die Kopie soll die echten Seiten nicht ersetzen.
// true, wenn er bei der Vorlage eingeschaltet war.
bool uebernimmExportEinstellungen(const std::string &alteKennung, const std::string &neueKennung);
// Letzter Export dieser Veranstaltung, von Hand oder automatisch.
struct Exportstand {
    QString text;       // Ergebnis als Satz mit Datum und Uhrzeit (leer = noch keiner)
    bool ok = true;     // letzter Lauf vollständig
    bool server = false; // ging auf einen Server
    QDateTime zuletztOk; // letzter vollständiger Lauf (ungültig = noch keiner)
    QDateTime imNetz;    // letztes vollständiges Hochladen, das noch im Netz steht
};
Exportstand letzterExport(const Veranstaltung &v);
void merkeExport(const std::string &kennung, const HtmlExportErgebnis &erg, const QString &text);
// Nach „Vom Server nehmen“: im Netz steht nichts mehr.
void merkeZurueckgezogen(const std::string &kennung, const QString &text);
// Unterverzeichnis nach dem ersten Hochladen festhalten (UploadZugang::unterverzeichnis).
void merkeUnterverzeichnis(const Veranstaltung &v);

class LiveExport : public QObject {
    Q_OBJECT
public:
    // `v` muss länger leben als dieses Objekt (Veranstaltung des Hauptfensters).
    explicit LiveExport(const Veranstaltung &v, QObject *eltern = nullptr);
    ~LiveExport() override;

    // Nach einer entschiedenen Runde: exportiert das Turnier (und die
    // Übersicht), wenn der automatische Export für die Veranstaltung an ist.
    // false: aus, nicht möglich oder ohne Zielordner (dann mit Meldung).
    bool ausloesen(int turnierId);
    // Irgendetwas an der Veranstaltung hat sich geändert: nach kurzer Ruhe
    // prüfen, ob sich dadurch eine Seite ändert, und nur dann exportieren.
    void aenderung();
    // Sofort die ganze Veranstaltung; `nurBeiAenderung` wie aenderung(): Der
    // Vergleich läuft im Arbeits-Thread, `gestartet` kommt nur, wenn sich etwas
    // geändert hat. false: aus oder nicht möglich.
    bool aktualisiere(bool nurBeiAenderung = false);
    // Wartet, bis der Arbeits-Thread fertig ist (blockiert; Selbsttest). Nach einem
    // Vergleich folgt der Export erst danach: bis untaetig() wiederholen.
    void warte();
    // Wie warte(), aber die Oberfläche bleibt bedienbar: nach kurzer Zeit
    // erscheint ein Fortschrittsdialog mit „Abbrechen“ (vor einem Export von Hand).
    void warteBedienbar(QWidget *eltern);
    // Vor dem Schließen der Veranstaltung: holt eine anstehende Änderung nach
    // und wartet bedienbar, bis alles geschrieben und hochgeladen ist.
    // true: das letzte Hochladen ist gescheitert, im Netz steht ein alter Stand.
    bool schliesseAb(QWidget *eltern);
    // Vorgemerktes und Neuversuche verwerfen (automatischer Export ausgeschaltet).
    void verwirf();
    // Geöffnete Datei. Eine Kopie oder Sicherung hat dieselbe Kennung wie das
    // Original; gibt es dieses noch, hält der automatische Export an, bis
    // uebernimmDatei() bestätigt, dass ab jetzt diese Datei gilt.
    void setzeDatei(const QString &pfad);
    bool andereDatei() const { return !m_bisherigeDatei.isEmpty(); }
    QString bisherigeDatei() const { return m_bisherigeDatei; }
    void uebernimmDatei();
    // Bricht einen laufenden Export ab (Hochladen endet binnen etwa einer Sekunde).
    void abbrechen();
    // Während eines Exports von Hand: Auslöser nur vormerken, danach nachholen.
    void pausiere(bool an);
    // Ein Export läuft (ein bloßer Vergleich zählt nicht).
    bool laeuft() const { return m_laeuft && !m_prueft; }
    // Wird das Hochladen von selbst erneut versucht?
    bool wiederholt() const { return m_neuversuch.isActive(); }
    // Kein Export läuft und keiner wartet (Selbsttest, Aufräumen).
    bool untaetig() const { return !m_laeuft && m_warteschlange.empty(); }

signals:
    // Für die Daueranzeige: Lauf begonnen oder beendet.
    void zustandGeaendert();
    // Export geplant und an den Arbeits-Thread übergeben (Selbsttest).
    void gestartet(int turnierId);
    void meldung(const QString &text, bool fehler);
    void fertig(const tz::HtmlExportErgebnis &ergebnis);

private:
    using Stand = std::shared_ptr<const Veranstaltung>;
    void pruefe(const ExportEinstellungen &e);
    void geprueft(int lauf, const Stand &stand, const QByteArray &abdruck);
    void starte(int turnierId, const ExportEinstellungen &e, Stand stand);
    void merkeVor(int turnierId);
    void abgeschlossen(const std::string &kennung, int turnierId, const QString &ordner, const HtmlExportErgebnis &erg);

    const Veranstaltung &m_v;
    std::shared_ptr<ExportZiel> m_aktiv; // Ziel des laufenden Exports (für abbrechen())
    QThreadPool m_pool; // ein Thread: Schreibvorgänge nie gleichzeitig
    void warteSchleife(QWidget *eltern, const QString &text, bool alles);
    QTimer m_takt;       // Ruhe nach einer Änderung
    QTimer m_neuversuch; // nach vorübergehend gescheitertem Hochladen
    int m_fehlversuche = 0;
    bool m_hochladenGescheitert = false; // letzter Lauf dieser Veranstaltung
    QString m_datei, m_bisherigeDatei;   // bisherige: Original, solange diese Datei nur eine Kopie ist
    std::string m_dateiKennung;
    QByteArray m_abdruck; // Inhalt aller Seiten beim letzten Abgleich (ohne Zeitstempel)
    std::string m_abdruckKennung;
    bool m_laeuft = false;  // Arbeits-Thread beschäftigt
    bool m_prueft = false;  // … mit einem Vergleich, geschrieben wird noch nichts
    int m_pruefung = 0;     // zählt hoch, sobald das Ergebnis eines Vergleichs nicht mehr gilt
    bool m_pause = false;
    // Vorgemerkte Auslöser: Kennung der Veranstaltung und Turnier-ID
    // (0 = ganze Veranstaltung, kNurBeiAenderung = Vergleich). Wechselt
    // die Veranstaltung im Hauptfenster, verfallen Einträge der alten.
    std::vector<std::pair<std::string, int>> m_warteschlange;
    void naechsterAusSchlange();
};

} // namespace tz
