// Verbindung zwischen digitaler Wertung und Veranstaltung: abgesendete Bögen übernehmen,
// Rundenstart und Zeitplan vom Tablet, fehlende Paare, Sperren digital gewerteter Turniere.
#pragma once

#include "fensterzugang.h"

#include <QObject>
#include <QSet>

namespace tz {

class Digianbindung final : public QObject {
public:
    struct Wege {
        std::function<void()> seiteNeu;           // die gezeigte Seite nachladen
        std::function<void()> zeitplanNachziehen; // falls er gezeigt wird
    };
    Digianbindung(const Fensterzugang &fenster, Wege wege);

    // Vom Gerät gemeldetes Paar in die laufende Runde nehmen und die Bögen neu freigeben (WDSF 7.21).
    bool nimmFehlendesPaarAuf(int turnierId, int rundenIndex, int startnummer, const QString &wer);
    // Hauptrechner: Turniere mit freigegebenen PINs oder Bögen hält er selbst, dort wird digital gewertet.
    void gleicheSperrenAb();
    void sperreBeendete(); // freigegebene Runden, die nicht mehr gewertet werden

private:
    void uebernehmeBogen(int id, int ri, int wr, int tanz);
    void rundeFreigegeben(int id, int ri, int tanz);
    void bogenEntsperrt(int id, int ri, int wr, int tanz, const QString &begruendung, const QString &wer);
    void paarFehlt(int id, int ri, int wr, int nr);
    QString starteBlock(int id, bool zurueck);

    Fensterzugang m_f;
    Wege m_wege;
    QSet<int> m_sperren;
};

} // namespace tz
