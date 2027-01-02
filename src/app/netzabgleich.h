// Vergleich eines Turniers von einem anderen Rechner mit dem Stand hier.
#pragma once

#include "kern/modell.h"

namespace tz {

// Fallen mit dem neuen Stand erfasste Wertungen weg? Dann vorher sichern.
bool verliertWertungen(const Turnier &hier, const Turnier &neu);
// Nächste Runde, Ergebnis oder Abschluss erreicht: Zeit zu veröffentlichen.
bool rundeBeendet(const Turnierablauf &vorher, const Turnierablauf &jetzt);

} // namespace tz
