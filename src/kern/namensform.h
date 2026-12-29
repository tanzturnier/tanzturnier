// Kürzere Fassungen von Namen, für Ausgaben mit wenig Platz. Nur Text, keine
// Breiten: Was passt, misst die Ausgabe selbst.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// "Anna-Maria" → "A.-M.", "Anna Maria" → "A. M."
std::string initialen(const std::string &vorname);

// Kürzere Fassungen von anzeigename(), ausführlichste zuerst; jede ist kürzer als
// die davor, leer heißt: nichts zu kürzen.
// - Eigener Kurzname (Starter::kurzname): nur dieser.
// - Personen: Vornamen als Initialen, nur Nachnamen, Doppelnamen kurz
//   („Probst-M.“), Nachnamen auf 10 Zeichen („Beispielh.“). Beide Partner auf
//   derselben Stufe. Wären sie dort gleich, bleiben die Initialen stehen.
// - Team: ohne „e. V.“, der Teambuchstabe bleibt.
std::vector<std::string> kurznamen(const Starter &s);

// Eine feste Fassung für schmale Spalten, die niemand ausmisst: eigener Kurzname,
// sonst nur Nachnamen. Team und unvollständige Namen wie anzeigename().
std::string schmalerName(const Starter &s);

} // namespace tz
