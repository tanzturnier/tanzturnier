#pragma once

// Finale mit Solotänzen unter Skating („Revised Format“ der WDSF, seit
// 2026-12-26). Regeldatei: `regeln.solofinale`.
// Belegt: Competition System Overview 2026 (zwei Solotänze, auf jeden folgt
// derselbe Tanz in der Gruppe), Chairperson's Reference Handbook 1.8/1.9
// (Solo und Gruppe eines Tanzes sind eine Wertung; wer das Solo abbricht, ist in
// diesem Tanz Letzter) und 3.1. An der Rechnung ändert sich dadurch nichts.
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>
#include <utility>
#include <vector>

namespace tz {

// Sieht die Regeldatei für dieses Turnier Solotänze im Finale vor? (Turnierform und Startgruppe)
bool solofinaleVorgesehen(const Turnier &t, const Regelwerk &regeln);
// Kann die Runde Solotänze haben? Nur ein Paar-, Solo-, Duo- oder Triofinale mit
// Plätzen; bei absoluter Wertung stehen sie in Runde::ajs.
bool solofinaleMoeglich(const Turnier &t, int ri, const Regelwerk &regeln);
// Übliche Solotänze zur Turnierart, soweit das Turnier sie tanzt.
std::vector<std::string> solotaenzeVorgabe(const Turnier &t, const Regelwerk &regeln);
// Legt sie an der Runde fest (Reihenfolge wie in der Runde); leer = keine.
bool setzeSolotaenze(Turnier &t, int ri, const std::vector<std::string> &taenze, const Regelwerk &regeln, std::string *fehler = nullptr);
bool istSolotanz(const Turnier &t, const Runde &r, int tanz);
// Auftritte der Runde in Reihenfolge: Tanz und ob er solo getanzt wird.
std::vector<std::pair<std::string, bool>> auftritteDerRunde(const Turnier &t, const Runde &r);

} // namespace tz
