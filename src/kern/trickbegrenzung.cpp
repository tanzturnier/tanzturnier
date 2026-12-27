#include "kern/trickbegrenzung.h"

#include "kern/verfahren.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <set>

namespace tz {

namespace {
Runde *rundeVon(Turnier &t, int runde)
{
    return runde >= 0 && runde < static_cast<int>(t.runden.size()) ? &t.runden[static_cast<std::size_t>(runde)] : nullptr;
}

int starterVon(const Turnier &t, int startnummer)
{
    for (const Meldung &m : t.meldungen)
        if (m.startnummer == startnummer)
            return m.starterId;
    return 0;
}
} // namespace

const Trickregel *trickregel(const Turnier &t, const Regelwerk &regeln)
{
    const Artablauf *a = regeln.ablaeufe.art(t.wettbewerbsart);
    const bool gilt = a && std::find(a->trickbegrenzung.startklassen.begin(), a->trickbegrenzung.startklassen.end(), t.startklasse)
                               != a->trickbegrenzung.startklassen.end();
    return gilt ? &a->trickbegrenzung : nullptr;
}

std::vector<Trickverstoss> trickverstoesse(const Turnier &t, int startnummer)
{
    std::vector<Trickverstoss> l;
    if (const int id = starterVon(t, startnummer); id != 0 && std::count(t.trickProbe.begin(), t.trickProbe.end(), id))
        l.push_back({kTrickProbe, false});
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        for (const Trickvermerk &x : t.runden[i].trickvermerke)
            if (x.startnummer == startnummer)
                l.push_back({static_cast<int>(i), x.disqualifikation});
    return l;
}

bool trickDisqualifikationVorgesehen(const Turnier &t, int runde, int startnummer)
{
    if (runde < 0 || runde >= static_cast<int>(t.runden.size()))
        return false;
    if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(runde)]))
        return true;
    const auto l = trickverstoesse(t, startnummer);
    return std::any_of(l.begin(), l.end(), [runde](const Trickverstoss &x) { return x.runde < runde; });
}

void setzeTrickvermerk(Turnier &t, int runde, int startnummer, bool disqualifikation)
{
    entferneTrickvermerk(t, runde, startnummer);
    if (runde == kTrickProbe) {
        if (const int id = starterVon(t, startnummer); id != 0)
            t.trickProbe.push_back(id);
    } else if (Runde *r = rundeVon(t, runde)) {
        r->trickvermerke.push_back({startnummer, disqualifikation});
    }
}

void entferneTrickvermerk(Turnier &t, int runde, int startnummer)
{
    if (runde == kTrickProbe)
        std::erase(t.trickProbe, starterVon(t, startnummer));
    else if (Runde *r = rundeVon(t, runde))
        std::erase_if(r->trickvermerke, [startnummer](const Trickvermerk &x) { return x.startnummer == startnummer; });
}

std::string trickOrt(const Turnier &t, int runde)
{
    return runde == kTrickProbe ? satz("Probe") : rundenName(t, runde);
}

std::vector<Pruefhinweis> pruefeTrickbegrenzung(const Turnier &t, const Regelwerk &regeln)
{
    using S = Pruefhinweis::Schwere;
    std::vector<Pruefhinweis> h;
    std::set<int> nummern;
    for (const Meldung &m : t.meldungen)
        if (std::count(t.trickProbe.begin(), t.trickProbe.end(), m.starterId))
            nummern.insert(m.startnummer);
    for (const Runde &r : t.runden)
        for (const Trickvermerk &x : r.trickvermerke)
            nummern.insert(x.startnummer);
    if (nummern.empty())
        return h;
    const Trickregel *regel = trickregel(t, regeln);
    if (!regel) {
        h.push_back({S::Warnung, satz("Verstöße gegen die Trickbegrenzung sind vermerkt, in dieser Liga sind die Figuren aber nicht begrenzt")});
        return h;
    }
    for (int nr : nummern) {
        const auto l = trickverstoesse(t, nr);
        const auto dq = std::find_if(l.begin(), l.end(), [](const Trickverstoss &x) { return x.disqualifikation; });
        if (dq != l.end()) {
            if (!trickDisqualifikationVorgesehen(t, dq->runde, nr))
                h.push_back({S::Warnung, satz("Startnummer %1: Disqualifikation wegen Trickbegrenzung schon beim ersten Verstoß (%2), vorgesehen ist "
                                              "eine Verwarnung (%3)", nr, trickOrt(t, dq->runde), regel->fundstelle)});
            continue;
        }
        const auto offen = std::find_if(l.begin(), l.end(), [&](const Trickverstoss &x) { return trickDisqualifikationVorgesehen(t, x.runde, nr); });
        if (offen == l.end())
            continue;
        if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(offen->runde)]))
            h.push_back({S::Warnung, satz("Startnummer %1: Verstoß gegen die Trickbegrenzung in einer Platzierungsrunde (%2), nach %3 ist die "
                                          "Formation zu disqualifizieren", nr, trickOrt(t, offen->runde), regel->fundstelle)});
        else
            h.push_back({S::Warnung, satz("Startnummer %1: zweiter Verstoß gegen die Trickbegrenzung im selben Turnier (%2), nach %3 ist die "
                                          "Formation zu disqualifizieren", nr, trickOrt(t, offen->runde), regel->fundstelle)});
    }
    return h;
}

} // namespace tz
