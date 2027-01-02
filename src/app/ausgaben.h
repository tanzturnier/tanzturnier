// Was nach außen geht, solange die Veranstaltung offen ist: Webseiten, Dateien für die
// Fernsehgrafik, Ergebnisdaten für Grafik und Medien, Zeitplan ans Online-Tool, HeatDraw.
#pragma once

#include "fensterzugang.h"

#include <QObject>

class QLabel;
class QStatusBar;
class QToolButton;

namespace tz {

class FeedAusgabe;
class HeatdrawAusgabe;
class LiveExport;
class OnlineSender;
class TvLiveExport;

class Ausgaben final : public QObject {
public:
    Ausgaben(const Fensterzugang &fenster, std::function<QString()> pfad);

    LiveExport *liveExport() const { return m_liveExport; }
    OnlineSender *online() const { return m_online; }
    HeatdrawAusgabe *heatdraw() const { return m_heatdraw; }

    void standGeaendert(bool geladen); // geladen: nur geöffnet, nichts bearbeitet
    void neueVeranstaltung();
    void rundeAbgeschlossen(int turnierId);
    QString veroeffentlicheSofort();
    bool schliesseAb();
    bool schliesseFeedsAb(); // vor „Speichern unter“: waren Ergebnisdaten oder HeatDraw eingeschaltet?

    void baueOnlinestatus(QStatusBar *zeile);
    void baueWebstatus(QStatusBar *zeile);
    void zeigeOnlineStand();
    void zeigeWebStand();

    void zeigeOnlineDialog();
    void oeffneHtmlExport(int turnier); // -1 = ganze Veranstaltung
    void legeTvExportOrdnerFest();
    void zeigeErgebnisdaten();
    void zeigeHeatdraw();

private:
    void ausloesen();
    void zeigeHeatdrawStand();
    void aktualisiereWebseiten();

    Fensterzugang m_f;
    std::function<QString()> m_pfad; // Datei der Veranstaltung
    LiveExport *m_liveExport;             // automatischer Webseiten-Export nach jeder Runde
    TvLiveExport *m_tvExport;             // Dateien für die Fernsehgrafik, ebenso
    FeedAusgabe *m_feed, *m_feedRegie;    // Ergebnisdaten, öffentlich und vorab für die Regie
    OnlineSender *m_online;               // nur vom Hauptrechner (docs/online-tool.md)
    QLabel *m_onlineStatus = nullptr;
    HeatdrawAusgabe *m_heatdraw;          // Live-Dienst, nur vom Hauptrechner (docs/heatdraw.md)
    QLabel *m_heatdrawStatus = nullptr;
    QToolButton *m_webStatus = nullptr;   // Stand der Webseiten im Netz, mit Menü
};

} // namespace tz
