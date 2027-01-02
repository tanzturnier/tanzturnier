// Alles, was die Seite „Zeitplan“ ändert; Grundlage von Widerrufen und Wiederholen. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <map>
#include <vector>

namespace tz {

struct Planstand {
    Zeitplan plan;
    std::map<int, ZeitvorgabenTurnier> vorgaben; // je Turnier-ID
    // Nur zum Vergleich: Mit jedem Start beginnt der Verlauf neu, Widerrufen
    // könnte sonst einen laufenden Block verschieben.
    std::map<int, std::vector<Istzeit>> istzeiten;
    std::map<int, int> flaechen; // je Turnier-ID, nach ihr richtet sich der Saalmonitor
    bool operator==(const Planstand &) const = default;
};

Planstand planstandVon(const Veranstaltung &v);

} // namespace tz
