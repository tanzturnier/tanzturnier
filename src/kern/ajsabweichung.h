// Abweichungen einzelner Wertungsrichter bei absoluter Wertung (AJS): Hat ein
// Wertungsrichter bestimmte Paare anders bewertet als die übrigen, besonders
// Paare des eigenen Landes? Reine Rechnung auf ausgewerteten Runden, ganzzahlig.
// Vertraulich, nur für die Chairperson: nicht in Saalmonitor, HTML-/TV-Export
// oder Moderationsunterlagen verwenden (docs/wertungsabweichung.md).
//
// Rechenregel (eigene Festlegung, keine Vorgabe der WDSF bekannt):
//  - Vergleichswert einer Wertung = Median der Werte der ANDEREN Wertungsrichter
//    derselben Gruppe für dasselbe Paar, denselben Tanz, dieselbe Komponente.
//    Der eigene Wert zählt nicht mit, sonst fiele die Abweichung zu klein aus.
//    Median statt Mittel, damit der Ausreißer eines anderen nicht hier erscheint.
//  - Auch gestrichene Werte zählen: Gefragt ist, was gewertet wurde.
//  - Differenz des Paares = Mittel (Wert − Vergleichswert) über alle Tänze und
//    Runden. Ein Wert im Gruppentanz zählt so oft, wie er Komponenten bedient
//    (AJS 24: je Tanz ein, zwei oder vier Werte, zusammen immer vierfach).
//  - Niveau je Runde = Median der Paardifferenzen dieser Runde: um so viel wertet
//    der Wertungsrichter durchgehend höher oder tiefer als die anderen. Bei
//    weniger als drei vergleichbaren Paaren nicht bestimmbar, dann 0.
//  - Bereinigte Differenz = Differenz ohne das Niveau der jeweiligen Runde.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// Stufen der Hinterlegung in Hundertsteln, je „ab“. ANNAHME: Zu Schwellen liegt
// keine Vorgabe der WDSF vor. Ein Überschreiten heißt nur „ansehen“.
struct AjsAbweichungsschwellen {
    int leicht = 25;
    int deutlich = 50;
    int stark = 100;
};
// Weniger andere Wertungsrichter in der Gruppe: kein Vergleich.
inline constexpr int kAjsAbweichungMindestensAndere = 2;
inline constexpr int kAjsNiveauMindestensPaare = 3;

struct AjsAbweichungswert {
    int wert = 0;             // Hundertstel
    int vergleich2 = 0;       // Median der anderen in halben Hundertsteln
    int gewicht = 1;          // Komponenten, für die der Wert zählt
    bool vergleichbar = false;
    bool gestrichen = false;  // außerhalb der Toleranz (wie in der Auswertung)
};
struct AjsAbweichungstanz {
    int runde = 0;                          // Index in Turnier::runden
    int tanz = 0;
    std::vector<AjsAbweichungswert> werte;  // AJS 3.0: Gruppentanz einer, Solotanz je Komponente einer; AJS 24: je Spalte (ajsSpalten) einer; leer = nicht gewertet
};
struct AjsAbweichungspaar {
    int startnummer = 0;
    std::string nation;
    bool eigeneNation = false;
    Platzbereich platz;                     // Turnier, Stand der ausgewerteten Runden; ohne Platz möglich
    bool vergleichbar = false;              // sonst sind die folgenden Werte ohne Bedeutung
    int eigene = 0, andere = 0;             // Mittel, Hundertstel
    int differenz = 0, bereinigt = 0;       // Hundertstel, mit Vorzeichen
    int stufe = 0;                          // 0–3 aus `bereinigt`
    std::vector<AjsAbweichungstanz> taenze; // in Reihenfolge der Runden und Tänze
};
struct AjsAbweichungsrichter {
    int wertungsrichterId = 0;
    std::string nation;
    std::vector<std::string> gruppen;       // je Runde aus `runden`; leer = in der Runde nicht dabei
    int niveau = 0;                         // Hundertstel, Mittel über die Wertungen (differenz − bereinigt)
    std::vector<AjsAbweichungspaar> paare;  // bester Platz zuerst
    int auffaellig = 0;                     // Paare mit stufe > 0
    int groesste = -1;                      // Index des Paares mit der größten bereinigten Differenz (Betrag)
    int eigenePaare = 0;                    // vergleichbare Paare der eigenen Nation
    int eigeneDifferenz = 0;                // deren bereinigte Differenz im Mittel, Hundertstel
    int wertungen = 0, gestrichen = 0;      // abgegebene Werte, davon außerhalb der Toleranz
};
struct AjsAbweichungen {
    std::vector<int> runden;                // ausgewertete AJS-Runden (Index in Turnier::runden)
    std::vector<int> offen;                 // AJS-Runden ohne Auswertung, nicht enthalten
    std::vector<AjsAbweichungsrichter> richter; // nach Kennung
    bool nationFehlt = false;               // bei einem Paar oder Wertungsrichter keine Nation erfasst
};

AjsAbweichungen ajsAbweichungen(const Veranstaltung &v, const Turnier &t, const AjsAbweichungsschwellen &s = {});
// 0 = unauffällig, 1 leicht, 2 deutlich, 3 stark.
int ajsAbweichungsstufe(int hundertstel, const AjsAbweichungsschwellen &s = {});
// Mit Vorzeichen: "+0,25", "−0,50", "0,00".
std::string ajsDifferenzText(int hundertstel);

} // namespace tz
