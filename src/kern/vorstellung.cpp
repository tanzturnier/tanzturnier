#include "vorstellung.h"

#include "kern/auslosung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {

// Startreihenfolge des ersten Tanzes, wenn die gespeicherte Auslosung eine ist
// (jede Gruppe genau eine Startnummer) und zum Starterfeld passt.
bool reihenfolgeAusAuslosung(const Turnier &t, const Runde &r, std::vector<int> &nummern)
{
    if (!hatAuslosung(r) || !auslosungPasst(t, r) || r.auslosung.gruppen.empty() || hatSolotaenze(t, r))
        return false; // die Startfolge eines Solotanzes ist keine Aufrufreihenfolge
    const auto &ersterTanz = r.auslosung.gruppen.front();
    std::vector<int> folge;
    for (const auto &g : ersterTanz) {
        if (g.size() != 1)
            return false;
        folge.push_back(g.front());
    }
    if (folge.size() != nummern.size())
        return false;
    nummern = folge;
    return true;
}

} // namespace

Vorstellung vorstellung(const Turnier &t, int rundenIndex)
{
    Vorstellung v;
    const Runde *r = nullptr;
    if (rundenIndex >= 0) {
        if (rundenIndex >= static_cast<int>(t.runden.size()))
            return v;
        r = &t.runden[static_cast<std::size_t>(rundenIndex)];
        v.rundenIndex = rundenIndex;
    } else {
        for (std::size_t i = 0; i < t.runden.size(); ++i)
            if (istPlatzierungsrunde(t.runden[i]) && !t.runden[i].startnummern.empty()) {
                r = &t.runden[i];
                v.rundenIndex = static_cast<int>(i);
            }
    }
    if (r) {
        v.endrunde = istPlatzierungsrunde(*r);
        v.startnummern = r->startnummern;
        for (const Rundenausfall &a : r->ausfaelle) // tritt nicht an: nicht ansagen
            if (a.abTanz <= 0 && a.art != Ausfallart::Disqualifikation)
                std::erase(v.startnummern, a.startnummer);
    } else {
        for (const Meldung &m : t.meldungen)
            if (startet(m))
                v.startnummern.push_back(m.startnummer);
    }
    std::sort(v.startnummern.begin(), v.startnummern.end());
    if (r)
        v.aufrufreihenfolge = reihenfolgeAusAuslosung(t, *r, v.startnummern);
    return v;
}

} // namespace tz
