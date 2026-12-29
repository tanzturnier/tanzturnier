// Abweichungen einzelner Wertungsrichter in Endrunden mit Plätzen (Skating,
// Majorität): Hat ein Wertungsrichter bestimmte Paare anders gesetzt als die
// übrigen? Gegenstück zu kern/ajsabweichung.h, ebenso vertraulich und nur für
// die Chairperson (docs/wertungsabweichung.md).
//
// Rechenregel (eigene Festlegung):
//  - Vergleichswert = Median der Plätze der ANDEREN Wertungsrichter für dasselbe
//    Paar und denselben Tanz; mit WR-Gruppen (Formation) nur derselben Gruppe.
//  - Differenz = Vergleichswert − eigener Platz, gemittelt über die Tänze:
//    + heißt besser gesetzt als von den anderen, wie beim AJS-Bericht.
//  - Kein Niveau: Jeder vergibt jeden Platz einmal, niemand wertet durchgehend
//    höher. Dafür verschiebt ein Paar, das weit nach vorn gesetzt wird, die
//    überholten Paare um einen Platz nach hinten.
//  - Nicht gewertet: Tänze nach einem Ausfall und Felder mit Lift (deren Platz
//    ergibt sich aus der Regel, nicht aus der Wertung).
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Stufen in Hundertstel Plätzen, je „ab“. ANNAHME, keine Vorgabe bekannt.
struct Platzabweichungsschwellen {
    int leicht = 125; // über 1,00: Von einem einzigen Paar überholt zu werden, fällt nicht auf
    int deutlich = 200;
    int stark = 300;
};
struct Platzabweichungswert {
    int runde = 0;            // Index in Turnier::runden
    int tanz = 0;
    int platz = 0;            // 0 = kein Platz (nicht getanzt)
    bool lift = false;
    int vergleich2 = 0;       // Median der anderen, doppelt
    bool vergleichbar = false;
};
struct Platzabweichungspaar {
    int startnummer = 0;
    std::string herkunft;                // Nation, bei DTV-Turnieren LTV
    bool eigeneHerkunft = false;
    Platzbereich platz;                  // Platz im Turnier
    bool vergleichbar = false;
    int eigene = 0, andere = 0;          // mittlerer Platz, Hundertstel
    int differenz = 0;                   // Hundertstel, + = besser gesetzt
    int stufe = 0;                       // 0–3
    std::vector<Platzabweichungswert> werte;
};
struct Platzabweichungsrichter {
    int wertungsrichterId = 0;
    std::string herkunft;
    std::vector<Platzabweichungspaar> paare; // bester Platz zuerst
    int auffaellig = 0;
    int groesste = -1;                   // Index des Paares mit der größten Differenz (Betrag)
    int eigenePaare = 0;
    int eigeneDifferenz = 0;             // Mittel über die Paare der eigenen Nation (LTV)
};
struct Platzabweichungen {
    std::vector<int> runden;             // ausgewertete Endrunden mit Plätzen
    std::vector<int> offen;
    bool nachLtv = false;                // Herkunft = LTV (DTV-Turnier) statt Nation
    bool herkunftFehlt = false;
    std::vector<Platzabweichungsrichter> richter; // in Reihenfolge des Wertungsgerichts
};
Platzabweichungen platzabweichungen(const Veranstaltung &v, const Turnier &t, const Platzabweichungsschwellen &s = {});

} // namespace tz
