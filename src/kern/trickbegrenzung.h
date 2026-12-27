// Trickbegrenzung bei Formationen (TSO 2027 G I 8.3, 8.3.1; additiv 2026-12-27).
//
// Erster Verstoß im Turnier, auch in der Probe: Verwarnung durch die
// Turnierleitung. Zweiter Verstoß im selben Turnier oder Verstoß in einer
// Platzierungsrunde: Disqualifikation. In welchen Ligen Figuren begrenzt sind,
// steht im Regelwerk (Artablauf::trickbegrenzung). Die Vermerke stehen an der
// Runde (Runde::trickvermerke), die der Probe am Turnier (Turnier::trickProbe).
// Eine Disqualifikation wirkt wie jede andere (disqualifizierte, C 19); der
// ESV-Wert `vd` ist 3, nicht der für Schrittbegrenzung.
#pragma once

#include "kern/ablaufdefinition.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"
#include "kern/sonderfaelle.h"

#include <string>
#include <vector>

namespace tz {

inline constexpr int kTrickProbe = -1; // statt eines Rundenindex: Verstoß in der Probe

// Regel für das Turnier; nullptr = in dieser Liga und Wettbewerbsart nichts begrenzt.
const Trickregel *trickregel(const Turnier &t, const Regelwerk &regeln);

struct Trickverstoss {
    int runde = kTrickProbe;
    bool disqualifikation = false;
};
// Vermerkte Verstöße der Startnummer, die Probe zuerst.
std::vector<Trickverstoss> trickverstoesse(const Turnier &t, int startnummer);
// Ist für einen Verstoß in `runde` die Disqualifikation vorgesehen (G I 8.3.1)?
// Ein schon vorhandener Vermerk in derselben Runde zählt nicht mit.
bool trickDisqualifikationVorgesehen(const Turnier &t, int runde, int startnummer);

// Setzen ersetzt einen vorhandenen Vermerk derselben Runde. In der Probe gibt es
// nur die Verwarnung, `disqualifikation` wird dort nicht beachtet.
void setzeTrickvermerk(Turnier &t, int runde, int startnummer, bool disqualifikation);
void entferneTrickvermerk(Turnier &t, int runde, int startnummer);

std::string trickOrt(const Turnier &t, int runde); // „Probe“ oder Name der Runde

// Vermerke, die nicht zur Regel passen: zweiter Verstoß oder Verstoß in einer
// Platzierungsrunde ohne Disqualifikation, Disqualifikation beim ersten
// Verstoß, Vermerk in einer Liga ohne Trickbegrenzung.
std::vector<Pruefhinweis> pruefeTrickbegrenzung(const Turnier &t, const Regelwerk &regeln);

} // namespace tz
