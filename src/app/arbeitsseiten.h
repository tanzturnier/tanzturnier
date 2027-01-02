// Die Arbeitsseiten rechts im Hauptfenster: Aufbau, Wechsel der gezeigten Seite und die Wege aus der Übersicht.
#pragma once

#include "seitenart.h"

#include <QString>

#include <functional>

class QStackedWidget;
class QWidget;

namespace tz {

struct Kontext;
class ErgebnisSeite;
class FlaechenSeite;
class OffizielleSeite;
class PanelSeite;
class PersonalplanSeite;
class RundenSeite;
class StarterSeite;
class StartlisteSeite;
class TurnierSeite;
class TurniereSeite;
class UebersichtSeite;
class VeranstaltungSeite;
class WertungsrichterSeite;
class ZeitplanSeite;

class Arbeitsseiten {
public:
    struct Wege { // aus der Übersicht
        std::function<void(Seitenart, int turnier)> zeigeSeite;
        std::function<void(int turnier)> oeffneTurnier; // im eigenen Fenster
        std::function<void(const QString &tag)> checkin; // leer = heute
        std::function<void()> pruefung, startgeld;
        std::function<void()> minuteVergangen;
    };
    Arbeitsseiten(QWidget *fenster, Wege wege);

    void baue(Kontext &kontext);
    void zeige(Seitenart art, int nummer); // nummer: Index des Turniers oder -1
    void ziehePlaeneNach();                // Zeitplan oder Personalplan, wenn gerade gezeigt

    QStackedWidget *stapel = nullptr;
    VeranstaltungSeite *veranstaltung = nullptr;
    WertungsrichterSeite *wertungsrichter = nullptr;
    OffizielleSeite *offizielle = nullptr;
    StarterSeite *starter = nullptr;
    TurnierSeite *turnier = nullptr;
    StartlisteSeite *startliste = nullptr;
    RundenSeite *runden = nullptr;
    ErgebnisSeite *ergebnis = nullptr;
    TurniereSeite *turniere = nullptr;
    FlaechenSeite *flaechen = nullptr;
    UebersichtSeite *uebersicht = nullptr;
    PanelSeite *panels = nullptr;
    ZeitplanSeite *zeitplan = nullptr;
    PersonalplanSeite *personalplan = nullptr;

private:
    void verbindeUebersicht();

    QWidget *m_fenster;
    Wege m_wege;
};

} // namespace tz
