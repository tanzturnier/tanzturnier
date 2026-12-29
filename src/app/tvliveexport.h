// Automatischer TV-/Grafik-Export (src/tvexport) nach jeder entschiedenen Runde
// und nach jeder Änderung, die in den Dateien sichtbar wäre: Korrektur,
// „Zurück“, Wiederöffnen, neue Meldungen.
//
// Der Zielordner steht je Veranstaltung auf diesem Rechner (QSettings), nicht
// in der Datei: im Netzbetrieb exportiert nur, wer ihn eingestellt hat.
//
// Geplant wird im Thread der Oberfläche (liest das Modell), geschrieben im
// Arbeits-Thread: ein Netzlaufwerk, das nicht antwortet, hält den Ablauf nicht
// an. Immer die ganze Veranstaltung, aber nur Dateien mit neuem Inhalt. Es
// läuft höchstens ein Schreibvorgang; was währenddessen kommt, geht danach als
// ein Stand hinaus.
#pragma once

#include "kern/modell.h"
#include "tvexport/tvexport.h"

#include <QObject>
#include <QThreadPool>
#include <QTimer>

#include <map>
#include <string>

namespace tz {

// Leer = ausgeschaltet.
QString tvExportOrdner(const Veranstaltung &v);
// `datei`: geöffnete Veranstaltungsdatei, für die der Ordner gilt (andereDatei).
void speichereTvExportOrdner(const Veranstaltung &v, const QString &ordner, const QString &datei);

class TvLiveExport : public QObject {
    Q_OBJECT
public:
    // `v` muss länger leben als dieses Objekt.
    explicit TvLiveExport(const Veranstaltung &v, QObject *eltern = nullptr);
    ~TvLiveExport() override; // wartet auf einen angefangenen Schreibvorgang

    // Geöffnete Datei. Eine Kopie hat dieselbe Kennung wie das Original; gibt es
    // dieses noch, exportiert sie nicht, bis der Ordner für sie neu gesetzt ist.
    void setzeDatei(const QString &pfad) { m_datei = pfad; }
    bool andereDatei() const;

    // Sofort (Runde entschieden, Ordner gesetzt). false: aus oder Kopie.
    bool ausloesen();
    // Nach kurzer Ruhe; geschrieben wird nur, was sich geändert hat.
    void aenderung();
    // Vor dem Verlassen der Veranstaltung: Anstehendes nachholen, höchstens `ms` warten.
    void schliesseAb(int ms = 5000);
    bool untaetig() const { return !m_laeuft && !m_nochmal && !m_takt.isActive(); }
    void setzeRuhe(int ms) { m_takt.setInterval(ms); } // Tests

signals:
    void meldung(const QString &text, bool fehler);
    void geschrieben(const QStringList &dateien);

private:
    void fertig(int lauf, const std::map<QString, QByteArray> &stand, const TvExportErgebnis &erg);

    const Veranstaltung &m_v;
    QThreadPool m_pool; // ein Thread
    QTimer m_takt;       // Ruhe nach einer Änderung
    QTimer m_neuversuch; // Ordner war nicht erreichbar
    int m_lauf = 0;      // Nummer des letzten Schreibvorgangs
    QString m_datei;
    QString m_ziel;                        // Kennung und Ordner, für die m_stand gilt
    std::map<QString, QByteArray> m_stand; // zuletzt vollständig geschriebene Inhalte
    bool m_laeuft = false;
    bool m_nochmal = false;
    bool m_fehlerGemeldet = false; // derselbe Ausfall nur einmal
};

} // namespace tz
