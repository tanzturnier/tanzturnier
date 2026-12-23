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
// Der automatische Export erzeugt die Inhalte im Thread der Oberfläche
// (planeHtmlExport liest das Modell und die Regelwerks-Kataloge des Kerns,
// die nicht für mehrere Threads gebaut sind) und schreibt die Dateien in
// einem Arbeits-Thread (ExportZiel::uebernimm). Es läuft höchstens ein
// Export gleichzeitig; weitere Auslöser warten in einer Schlange.
// Fehler erscheinen als Meldung (Statuszeile) und halten den Ablauf nie an.
//
// Threads: Der Arbeits-Thread bekommt nur Kopien (Plan mit Bytes und Namen,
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
// Ergebnis des letzten automatischen Exports als Satz (leer = noch keiner).
QString letzterLiveExport(const Veranstaltung &v);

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
    // Wartet, bis ein laufender Schreibvorgang fertig ist (blockiert; Selbsttest).
    void warte();
    // Wie warte(), aber die Oberfläche bleibt bedienbar: nach kurzer Zeit
    // erscheint ein Fortschrittsdialog mit „Abbrechen“ (vor einem Export von Hand).
    void warteBedienbar(QWidget *eltern);
    // Bricht einen laufenden Export ab (Hochladen endet binnen etwa einer Sekunde).
    void abbrechen();
    // Während eines Exports von Hand: Auslöser nur vormerken, danach nachholen.
    void pausiere(bool an);
    bool laeuft() const { return m_laeuft; }
    // Kein Export läuft und keiner wartet (Selbsttest, Aufräumen).
    bool untaetig() const { return !m_laeuft && m_warteschlange.empty(); }

signals:
    // Export geplant und an den Arbeits-Thread übergeben (Selbsttest).
    void gestartet(int turnierId);
    void meldung(const QString &text, bool fehler);
    void fertig(const tz::HtmlExportErgebnis &ergebnis);

private:
    void abgeschlossen(const std::string &kennung, int turnierId, const QString &ordner, const HtmlExportErgebnis &erg);

    const Veranstaltung &m_v;
    std::shared_ptr<ExportZiel> m_aktiv; // Ziel des laufenden Exports (für abbrechen())
    QThreadPool m_pool; // ein Thread: Schreibvorgänge nie gleichzeitig
    bool m_laeuft = false;
    bool m_pause = false;
    // Vorgemerkte Auslöser: Kennung der Veranstaltung und Turnier-ID. Wechselt
    // die Veranstaltung im Hauptfenster, verfallen Einträge der alten.
    std::vector<std::pair<std::string, int>> m_warteschlange;
    void naechsterAusSchlange();
};

} // namespace tz
