// Prüfsumme der WDSF („Scoring checksum“, WDSF-Zertifizierung 3.14 und 7.22): für
// das Wertungsgerät aus dem Bogen, für den Ausdruck aus der Runde im Turnier.
#pragma once

#include "kern/modell.h"

#include <string>
#include <utility>
#include <vector>

namespace tz {

// Prüfsumme der WDSF („Scoring checksum“): je Tanz SHA-1 über den Text der
// Wertung, dann SHA-1 über die Einzelwerte in der Reihenfolge der englischen
// Tanznamen; die letzten zwei Byte modulo 10000. `taenze`: Tanzname → Text.
int wdsfPruefsumme(std::vector<std::pair<std::string, std::string>> taenze);
// Text eines Tanzes dafür: angekreuzte Startnummern aufsteigend, Startnummern
// nach vergebenem Platz bzw. (AJS) aufsteigend je Startnummer und Wert(e).
std::string wdsfTextKreuze(const std::vector<int> &startnummern, const std::vector<int> &werte);
std::string wdsfTextPlaetze(const std::vector<int> &startnummern, const std::vector<int> &werte);
std::string wdsfTextAjs(const std::vector<int> &startnummern, const std::vector<int> &wert1, const std::vector<int> &wert2);
// Dasselbe mit beliebig vielen Werten je Paar (AJS 24: bis zu vier), spalten[i] zu Wert i.
std::string wdsfTextAjs(const std::vector<int> &startnummern, const std::vector<std::vector<int>> &spalten);

// Prüfsumme eines Wertungsrichters für eine Runde des Turniers, aus den Wertungen
// im Modell: gilt auch für Papierzettel. Durch die Sternchenregel gesetzte Paare
// stehen nicht in der Runde und zählen nicht. -1: nicht (vollständig) gewertet
// oder nur Summen erfasst.
int wdsfPruefsummeDerRunde(const Turnier &t, int rundenIndex, int wertungsrichterId);
// Rundenname der WDSF: 1, R (Redance), 2 … 9, F.
std::string wdsfRundenkuerzel(const Turnier &t, int rundenIndex);

} // namespace tz
