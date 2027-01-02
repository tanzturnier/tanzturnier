// Beispielveranstaltungen mit erfundenen Namen, ohne Oberfläche.
#pragma once

#include "kern/modell.h"

namespace tz {

// Zwei Turniere aus zentralen Listen (12 Paare, 7 Wertungsrichter, 3
// Offizielle, 1 Fläche). Turnier 1: 9 Paare, 5 Wertungsrichter, Vorrunde (6
// kommen weiter) und vollständig gewertete Endrunde (5 Tänze) mit einem
// Gleichstand, den Regel 10 auflöst. Turnier 2: Nr. 11 und 12 aus Turnier 1
// plus 3 weitere Paare, 3 Wertungsrichter, noch keine Runde.
Veranstaltung demoVeranstaltung();

// Demo für die Druck- und Videobeispiele (--video-beispiele, schreibeVideoBeispiele
// in videoausgabe.h): demoVeranstaltung mit gespeicherter Auslosung
// der Vorrunde (2 Gruppen) und einem Wertungsrichter-Panel.
Veranstaltung druckDemo();

} // namespace tz
