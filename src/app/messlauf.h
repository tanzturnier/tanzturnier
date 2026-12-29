// Messlauf „große Veranstaltung“ (tanzturnier --messlauf): öffnet eine erfundene Veranstaltung in der
// Größe eines internationalen Wochenendes, bedient sie und misst, wie lange die Oberfläche dabei steht.
#pragma once

#include "kern/modell.h"

namespace tz {

// Rund 800 Paare mit je zwei Meldungen, gut 100 Turniere, teils getanzt, Startnummern je Turnier, WDSF und TSO.
Veranstaltung messVeranstaltung();

// Exit-Code 0: Kein Schritt hielt die Oberfläche länger an als erlaubt.
int starteMesslauf();

} // namespace tz
