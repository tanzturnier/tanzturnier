#include "kern/solofinale.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {
bool enthaelt(const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); }
} // namespace

bool solofinaleVorgesehen(const Turnier &t, const Regelwerk &regeln)
{
    const Solofinalregeln &s = regeln.regeln.solofinale;
    return s.vorhanden && (t.wettbewerbsart.empty() || t.wettbewerbsart == kArtOhneAngabe) && enthaelt(s.formen, t.turnierform)
           && enthaelt(s.startgruppen, t.startgruppe);
}

bool solofinaleMoeglich(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (!regeln.regeln.solofinale.vorhanden || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    return istPlatzierungsrunde(r) && !istAjsRunde(r) && !r.einzelvortrag && effektiveTaenze(t, r).size() > 1;
}

std::vector<std::string> solotaenzeVorgabe(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<std::string> l;
    for (const Klassentaenze &k : regeln.regeln.solofinale.taenze)
        if (k.turnierart == t.turnierart)
            for (const std::string &tanz : k.ohne)
                if (enthaelt(t.taenze, tanz))
                    l.push_back(tanz);
    return l;
}

bool setzeSolotaenze(Turnier &t, int ri, const std::vector<std::string> &taenze, const Regelwerk &regeln, std::string *fehler)
{
    const auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (!solofinaleMoeglich(t, ri, regeln))
        return nicht(satz("In dieser Runde gibt es keine Solotänze."));
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<std::string> &alle = effektiveTaenze(t, r);
    std::vector<std::string> l;
    for (const std::string &tanz : alle)
        if (enthaelt(taenze, tanz))
            l.push_back(tanz);
    for (const std::string &tanz : taenze)
        if (!enthaelt(alle, tanz))
            return nicht(satz("%1 wird in dieser Runde nicht getanzt.", tanz));
    r.solotaenze = std::move(l);
    return true;
}

bool istSolotanz(const Turnier &t, const Runde &r, int tanz)
{
    const std::vector<std::string> &alle = effektiveTaenze(t, r);
    return tanz >= 0 && tanz < static_cast<int>(alle.size()) && enthaelt(r.solotaenze, alle[static_cast<std::size_t>(tanz)]);
}

std::vector<std::pair<std::string, bool>> auftritteDerRunde(const Turnier &t, const Runde &r)
{
    std::vector<std::pair<std::string, bool>> l;
    for (const std::string &tanz : effektiveTaenze(t, r)) {
        if (enthaelt(r.solotaenze, tanz))
            l.push_back({tanz, true});
        l.push_back({tanz, false});
    }
    return l;
}

} // namespace tz
