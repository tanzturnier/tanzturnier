#include "punktzettel.h"

#include "kern/ajs.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/regelwerk.h"
#include "kern/satz.h"

#include <algorithm>
#include <utility>

namespace tz {

std::vector<std::string> wertungsgebiete(const Runde &r, int wrId)
{
    if (istAjsRunde(r))
        return {};
    if (!r.gebiete.empty()) // JMC: alle Wertungsrichter in allen Gebieten (TSO D 12.2)
        return r.gebiete;
    const Wrgruppe *g = wrGruppe(r, wrId);
    return g ? g->gebiete : std::vector<std::string>{};
}

std::string gebietsname(const std::string &k)
{
    static const std::pair<const char *, const char *> namen[] = {{"TQ", "Technical Quality"}, {"MM", "Movement to Music"},
                                                                  {"TS", "Team Skills"}, {"CP", "Choreography and Presentation"}};
    for (const auto &[kuerzel, name] : namen)
        if (k == kuerzel)
            return name;
    return k;
}

bool nullErlaubt(const std::string &gebiet, const Turnier &t, const Regelwerk &regeln)
{
    if (gebiet != "TQ" || regeln.ablaeufe.implizit)
        return false;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf)
        return false;
    // Den Lift nennt nur das Schema der Platzrunden; er gilt in allen Runden des Ablaufs.
    return std::any_of(b.ablauf->phasen.begin(), b.ablauf->phasen.end(), [&](const Phase &p) {
        const auto l = phasenvarianten(p);
        return std::any_of(l.begin(), l.end(), [&](const Phase *v) {
            const Wertungsschema *w = regeln.ablaeufe.wertung(v->wertung);
            return w && std::find(w->sonderfaelle.begin(), w->sonderfaelle.end(), "lift") != w->sonderfaelle.end();
        });
    });
}

bool punkteGueltig(const Punktmatrix &p, const std::vector<bool> &null, int starter)
{
    if (p.size() != null.size())
        return false;
    for (std::size_t g = 0; g < p.size(); ++g) {
        if (static_cast<int>(p[g].size()) != starter)
            return false;
        for (int x : p[g])
            if (x < -1 || x > kPunkteMax || (x == 0 && !null[g]))
                return false;
    }
    return true;
}

std::vector<int> punktsummen(const Punktmatrix &p, int starter)
{
    std::vector<int> summen(static_cast<std::size_t>(std::max(0, starter)), p.empty() ? -1 : 0);
    for (const auto &zeile : p)
        for (std::size_t s = 0; s < summen.size(); ++s)
            summen[s] = summen[s] < 0 || s >= zeile.size() || zeile[s] < 0 ? -1 : summen[s] + zeile[s];
    return summen;
}

namespace {

struct Punktzeile { int nr, summe, wert; };

// Schlechterer Platz trotz mehr Punkten
void vergleichePlaetze(std::vector<Punktzeile> l, std::vector<std::string> &befunde)
{
    std::erase_if(l, [](const Punktzeile &z) { return z.wert <= 0; });
    std::stable_sort(l.begin(), l.end(), [](const Punktzeile &a, const Punktzeile &b) { return a.wert < b.wert; });
    for (std::size_t i = 1; i < l.size(); ++i)
        if (l[i].summe > l[i - 1].summe && l[i].wert > l[i - 1].wert)
            befunde.push_back(satz("Nr. %1 hat %2 Punkte und Platz %3, Nr. %4 hat %5 Punkte und Platz %6.", l[i - 1].nr,
                                   l[i - 1].summe, l[i - 1].wert, l[i].nr, l[i].summe, l[i].wert));
}

// Ein Kreuz trotz weniger Punkten als das beste Paar ohne Kreuz
void vergleicheKreuze(const std::vector<Punktzeile> &l, std::vector<std::string> &befunde)
{
    const Punktzeile *beste = nullptr; // höchste Summe ohne Kreuz
    for (const Punktzeile &z : l)
        if (!z.wert && (!beste || z.summe > beste->summe))
            beste = &z;
    for (const Punktzeile &z : l)
        if (z.wert && beste && z.summe < beste->summe)
            befunde.push_back(satz("Nr. %1 hat %2 Punkte und ein Kreuz, Nr. %3 hat %4 Punkte und keines.", z.nr, z.summe, beste->nr,
                                   beste->summe));
}

} // namespace

std::vector<std::string> pruefePunktzettel(const std::vector<int> &nummern, const std::set<int> &aus, const Punktmatrix &punkte,
                                           const std::vector<int> &werte, bool plaetze)
{
    const std::vector<int> summen = punktsummen(punkte, static_cast<int>(nummern.size()));
    std::vector<Punktzeile> l;
    std::string offen;
    for (std::size_t s = 0; s < nummern.size() && s < werte.size(); ++s) {
        if (aus.count(nummern[s]))
            continue;
        if (summen[s] < 0)
            offen += (offen.empty() ? "" : ", ") + std::to_string(nummern[s]);
        else
            l.push_back({nummern[s], summen[s], werte[s]});
    }
    std::vector<std::string> befunde;
    if (!offen.empty())
        befunde.push_back(satz("Punkte je Wertungsgebiet fehlen bei Nr. %1.", offen));
    if (plaetze)
        vergleichePlaetze(std::move(l), befunde);
    else
        vergleicheKreuze(l, befunde);
    return befunde;
}

} // namespace tz
