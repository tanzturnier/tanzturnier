// Innenleben des AJS-Verfahrens mit Skating ("ajs-skating@1", „AJS 24“), nur für
// kern/ajs.cpp. Nach außen gilt kern/ajs.h.
#pragma once

#include "kern/ajs.h"

#include <map>
#include <set>

namespace tz {

// -1 im Finale, sonst die verlangten Kreuze der Runde (0 = nicht festgelegt).
int verlangteKreuze(const Runde &r);

// Rechnet die Paare aus. Festlegung, Vollständigkeit und Wertebereich hat werteAjs
// schon geprüft. `abTanz`: Startnummer → erster nicht mehr gewerteter Tanz.
// Unklare Werte (im Finale doppelt, sonst gleich an der Grenze) stehen danach in
// `e.fehler`; solange dort etwas steht, wird nicht gerechnet.
void werteAjsMitSkating(const AjsRunde &a, const std::vector<int> &nummern, int anzahlTaenze, const std::map<int, int> &abTanz,
                        const std::set<int> &disqualifiziert, int verlangt, AjsAuswertung &e);

} // namespace tz
