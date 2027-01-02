// Rückzug und Disqualifikation in einer absolut gewerteten Runde: eintragen, ersetzen, zurücknehmen (Chairperson's
// Handbook 1.2, 1.11, 1.22, 1.23). Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <optional>
#include <string>

namespace tz {

// Beide liefern den Vermerk für den Turnierbericht; nullopt: abgelehnt, nichts geändert.
// abTanz 0 = vor der Runde, sonst ab diesem Tanz. Ersetzt einen vorhandenen Eintrag des Paares.
std::optional<std::string> trageAjsAusfallEin(const Turnier &t, Runde &r, int nr, int abTanz, Ausfallart art, const std::string &begruendung);
// Eine Disqualifikation nur mit Begründung
std::optional<std::string> nimmAjsAusfallZurueck(Runde &r, int nr, const std::string &begruendung);

} // namespace tz
