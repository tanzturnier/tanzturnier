#include "kern/ajsskating.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <numeric>

namespace tz {

namespace {

bool offen(const std::vector<int> &werte)
{
    return std::any_of(werte.begin(), werte.end(), [](int w) { return w < 0; });
}

// Starter nach Wert, höchster zuerst; bei gleichem Wert nach Index.
std::vector<int> nachWert(const std::vector<int> &werte)
{
    std::vector<int> l(werte.size());
    std::iota(l.begin(), l.end(), 0);
    std::stable_sort(l.begin(), l.end(), [&](int a, int b) { return werte[a] > werte[b]; });
    return l;
}

} // namespace

std::vector<std::vector<int>> ajsGleicheWerte(const std::vector<int> &werte)
{
    std::vector<std::vector<int>> gruppen;
    const std::vector<int> l = nachWert(werte);
    for (std::size_t i = 0; i < l.size();) {
        std::size_t j = i + 1;
        while (j < l.size() && werte[l[j]] == werte[l[i]])
            ++j;
        if (j - i > 1 && werte[l[i]] >= 0)
            gruppen.emplace_back(l.begin() + i, l.begin() + j);
        i = j;
    }
    return gruppen;
}

std::vector<int> ajsPlaetzeAusWerten(const std::vector<int> &werte)
{
    if (offen(werte) || !ajsGleicheWerte(werte).empty())
        return {};
    std::vector<int> plaetze(werte.size());
    int platz = 0;
    for (int s : nachWert(werte))
        plaetze[s] = ++platz;
    return plaetze;
}

AjsKreuze ajsKreuzeAusWerten(const std::vector<int> &werte, int verlangt)
{
    AjsKreuze k;
    if (offen(werte))
        return k;
    const int n = static_cast<int>(werte.size());
    verlangt = std::clamp(verlangt, 0, n);
    const std::vector<int> l = nachWert(werte);
    if (verlangt > 0 && verlangt < n && werte[l[verlangt - 1]] == werte[l[verlangt]]) {
        const int grenze = werte[l[verlangt]];
        for (int s : l)
            if (werte[s] > grenze)
                k.sicher.push_back(s);
            else if (werte[s] == grenze)
                k.grenzgleich.push_back(s);
        k.zuWaehlen = verlangt - static_cast<int>(k.sicher.size());
        return k;
    }
    k.sicher.assign(l.begin(), l.begin() + verlangt);
    k.fertig = true;
    k.kreuze.assign(werte.size(), 0);
    for (int s : k.sicher)
        k.kreuze[s] = 1;
    return k;
}

std::vector<int> ajsWaehleAnGrenze(const std::vector<int> &werte, int verlangt, const std::vector<int> &gewaehlt, int schritt, int wertMax)
{
    const AjsKreuze k = ajsKreuzeAusWerten(werte, verlangt);
    std::vector<int> wahl = gewaehlt;
    std::sort(wahl.begin(), wahl.end());
    wahl.erase(std::unique(wahl.begin(), wahl.end()), wahl.end());
    const auto gleich = [&](int s) { return std::find(k.grenzgleich.begin(), k.grenzgleich.end(), s) != k.grenzgleich.end(); };
    if (k.zuWaehlen == 0 || static_cast<int>(wahl.size()) != k.zuWaehlen || !std::all_of(wahl.begin(), wahl.end(), gleich))
        return {};
    std::vector<int> neu = werte;
    if (werte[wahl.front()] + schritt <= wertMax)
        for (int s : wahl)
            neu[s] += schritt;
    else
        for (int s : k.grenzgleich)
            if (!std::binary_search(wahl.begin(), wahl.end(), s))
                neu[s] -= schritt;
    return neu;
}

std::vector<int> ajsAusreisser(const std::vector<int> &werte, int abstand)
{
    std::vector<int> da, l;
    std::copy_if(werte.begin(), werte.end(), std::back_inserter(da), [](int w) { return w >= 0; });
    if (da.size() < 3)
        return l;
    std::sort(da.begin(), da.end());
    const int mitte2 = da[(da.size() - 1) / 2] + da[da.size() / 2]; // doppelter Median
    for (std::size_t i = 0; i < werte.size(); ++i)
        if (werte[i] >= 0 && std::abs(2 * werte[i] - mitte2) >= 2 * abstand)
            l.push_back(static_cast<int>(i));
    return l;
}

std::vector<TanzWertungen> ajsGleichesGewicht(const std::vector<TanzWertungen> &plaetze)
{
    std::size_t ziel = 1;
    for (const TanzWertungen &t : plaetze)
        if (!t.empty() && !t.front().empty())
            ziel = std::lcm(ziel, t.front().size());
    std::vector<TanzWertungen> l = plaetze;
    for (TanzWertungen &t : l)
        for (std::vector<int> &zeile : t) {
            const std::vector<int> einmal = zeile;
            while (!einmal.empty() && zeile.size() < ziel)
                zeile.insert(zeile.end(), einmal.begin(), einmal.end());
        }
    return l;
}

Endergebnis werteAjsSkating(const std::vector<TanzWertungen> &plaetze)
{
    return werteEndrunde(ajsGleichesGewicht(plaetze));
}

} // namespace tz
