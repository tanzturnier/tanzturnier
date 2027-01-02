// Vermerke zu einzelnen Paaren einer Runde (Ausfall, Schritt- und Trickbegrenzung, Verwarnung): ändern die Runde und
// liefern den Text für den Turnierbericht. Rückfragen und Anzeige macht die Ablaufseite (app/ablaufseite.h).
#pragma once

#include "kern/modell.h"

#include <string>

namespace tz {

const char *ausfallName(Ausfallart a); // Kernsatz, anzeigen mit kernText

// „Verletzung ab Tango, entschuldigt (Knie)“
std::string ausfalltext(const Turnier &t, const Runde &r, const Rundenausfall &a);
// Schon vermerkter Ausfall der Startnummer; nullptr = keiner.
const Rundenausfall *vermerkterAusfall(const Runde &r, int startnummer);
// Steht derselbe Ausfall schon da (Tanz, Art, entschuldigt, Begründung)?
bool gleicherAusfall(const Rundenausfall &a, const Rundenausfall &b);
// Ein Vermerk verschwindet nie stillschweigend: Text, wenn `neu` den Vermerk `alt` der laufenden Runde ersetzt.
std::string ausfallErsetzt(const Turnier &t, const Runde &r, const Rundenausfall &alt, const Rundenausfall &neu);
// Höchstens ein Ausfall je Startnummer: ersetzt den vorhandenen.
void setzeAusfall(Runde &r, const Rundenausfall &a);

// Schrittbegrenzung (TSO F I 10), Vermerk der Kontrollkommission.
std::string vermerkeSchritt(const Veranstaltung &v, const Turnier &t, Runde &r, int startnummer, bool disqualifikation);
std::string nimmSchrittvermerkZurueck(Runde &r, int startnummer);
// Trickbegrenzung (TSO G I 8.3.1); `runde` wie in kern/trickbegrenzung.h. In der Probe gibt es nur die Verwarnung.
std::string vermerkeTrick(Turnier &t, int runde, int startnummer, bool disqualifikation);
std::string nimmTrickvermerkZurueck(Turnier &t, int runde, int startnummer);
// Verwarnung durch den Supervisor (TAF H.9); die Wertung bleibt unberührt.
std::string vermerkeVerwarnung(Runde &r, const Verwarnung &x);

} // namespace tz
