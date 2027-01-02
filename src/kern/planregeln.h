// Regelprüfung des Zeitplans (docs/zeitplan.md, „Regeln prüfen und
// optimieren“): Pausen, Umziehpause, Schutzzeiten für Kinder und Junioren,
// angekündigte und feste Uhrzeiten. Rechnet immer mit den geplanten Zeiten.
//
// Die Grenzen stehen hier und nicht in den Regelwerksdateien: Sie ändern kein
// Ergebnis, und eine geänderte Datei gälte nur für neue Veranstaltungen.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

enum class Planregel {
    Reihenfolge,      // Runde vor dem Ende der Runde davor
    Rundenpause,      // WDSF E.9.1; TSO F I 6.5.1.4, 6.5.5
    Umziehpause,      // Kombination: zwischen Standard und Latein
    Endzeit,          // WDSF E.9.2: Finale und Siegerehrung der Kinder und Junioren
    Teilung,          // TSO C 17.2: Kinder bis Jugend nicht auf zwei Tage
    Ankuendigung,     // TSO C 17.1: nicht vor dem angekündigten Beginn
    FesteZeit,        // „nicht vor“ eingetragen, der Block beginnt aber später
    WdsfTag,          // WDSF-Organisationshinweise: nicht vor 9 Uhr, höchstens 4 Stunden zwischen Runden
    Gleichzeitig,     // Paare oder Wertungsrichter auf zwei Flächen
    Schachtelung,     // TSO I 16.2: Formationsturniere JMC nicht mit anderen verschränkt
};
struct Planbefund {
    int positionId = 0;
    int turnierId = 0;      // 0 = freier Block
    bool verstoss = false;  // Pflicht verletzt; sonst Empfehlung oder Vorgabe
    std::string text;       // ohne den Namen des Turniers
};
struct Regelergebnis {
    Planregel regel = Planregel::Reihenfolge;
    std::string name, fundstelle;
    int geprueft = 0;       // Zahl der geprüften Stellen; 0 = trifft im Plan nicht zu
    std::vector<Planbefund> befunde;
};
// Alle Regeln in fester Reihenfolge, auch die eingehaltenen.
std::vector<Regelergebnis> pruefePlanregeln(const Veranstaltung &v);
struct Befundzahl {
    int verstoesse = 0, hinweise = 0;
};
Befundzahl zaehleBefunde(const std::vector<Regelergebnis> &l);

// WDSF E.9.2: "21:00" für Juvenile, "22:00" Junior I, "23:00" Junior II; sonst
// leer (auch für alle DTV-Turniere, die TSO nennt keine Uhrzeit).
std::string endzeitDesTurniers(const Turnier &t);

// TSO I 16.2: Zwischen den Runden eines Formationsturniers JMC tanzt auf seiner Fläche kein anderes Turnier (R4-DTV-1).
bool nichtSchachteln(const Turnier &t);

} // namespace tz
