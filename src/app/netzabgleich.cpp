#include "netzabgleich.h"

#include "kern/stammdaten.h"

namespace tz {

bool verliertWertungen(const Turnier &hier, const Turnier &neu)
{
    for (size_t i = 0; i < hier.runden.size(); ++i)
        if (erfassteWertungen(hier.runden[i]) > 0
            && (i >= neu.runden.size() || erfassteWertungen(neu.runden[i]) == 0 || neu.runden[i].startnummern.size() < hier.runden[i].startnummern.size()))
            return true;
    return false;
}

bool rundeBeendet(const Turnierablauf &vorher, const Turnierablauf &jetzt)
{
    return jetzt.runde > vorher.runde || (jetzt.schritt > Ablaufschritt::Endrundenergebnis && vorher.schritt <= Ablaufschritt::Endrundenergebnis)
           || (jetzt.zustand == Ablaufzustand::Abgeschlossen && vorher.zustand != Ablaufzustand::Abgeschlossen);
}

} // namespace tz
