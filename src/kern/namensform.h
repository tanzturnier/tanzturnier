// Kürzere Fassungen von Namen, für Ausgaben mit wenig Platz. Nur Text, keine
// Breiten: Was passt, misst die Ausgabe selbst.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// "Anna-Maria" → "A.-M.", "Anna Maria" → "A. M."
std::string initialen(const std::string &vorname);

// Kürzere Fassungen von anzeigename(), ausführlichste zuerst: Vornamen als
// Initialen, dann nur die Nachnamen. Bei Teams ohne „e. V.“, der Teambuchstabe
// bleibt stehen; leer, wenn es beim Teamnamen nichts zu kürzen gibt.
std::vector<std::string> kurznamen(const Starter &s);

} // namespace tz
