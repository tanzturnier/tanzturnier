#include "skating.h"
#include "kern/satz.h"

#include <algorithm>
#include <string>

namespace tz {
namespace {

struct Spalte {
    int anzahl = 0; // wie viele Wertungen "Platz p und besser"
    int summe = 0;  // Summe dieser Wertungen
    bool operator==(const Spalte &) const = default;
};

Spalte spalte(const std::vector<int> &wertungen, int platz)
{
    Spalte s;
    for (int w : wertungen) {
        if (w >= 1 && w <= platz) {
            ++s.anzahl;
            s.summe += w;
        }
    }
    return s;
}

// Besser ist: mehr Wertungen (Regel 6), bei gleicher Anzahl kleinere Summe (Regel 7).
bool besser(const Spalte &a, const Spalte &b)
{
    if (a.anzahl != b.anzahl)
        return a.anzahl > b.anzahl;
    return a.summe < b.summe;
}

using Gruppen = std::vector<std::vector<int>>; // jede Gruppe = gleichplatzierte Starter

// Regel 8: Starter mit gleicher Majorität und gleicher Summe werden über die
// folgenden Plätze verglichen, bis sie sich trennen oder die Plätze ausgehen.
void loeseAuf(const std::vector<std::vector<int>> &wertungen, std::vector<int> gleiche,
              int platz, int maxPlatz, Gruppen &ziel)
{
    if (gleiche.size() == 1 || platz > maxPlatz) {
        ziel.push_back(std::move(gleiche));
        return;
    }
    std::stable_sort(gleiche.begin(), gleiche.end(), [&](int a, int b) {
        return besser(spalte(wertungen[a], platz), spalte(wertungen[b], platz));
    });
    for (size_t i = 0; i < gleiche.size();) {
        size_t j = i + 1;
        while (j < gleiche.size()
               && spalte(wertungen[gleiche[j]], platz) == spalte(wertungen[gleiche[i]], platz))
            ++j;
        loeseAuf(wertungen, {gleiche.begin() + i, gleiche.begin() + j}, platz + 1, maxPlatz, ziel);
        i = j;
    }
}

// Regeln 5–8 für eine beliebige Menge von Startern, beginnend bei `abPlatz`.
// Liefert die Starter in Platzreihenfolge, Gleichplatzierte in einer Gruppe.
Gruppen ordne(const std::vector<std::vector<int>> &wertungen, std::vector<int> offen,
              int abPlatz, int maxPlatz, int majoritaet)
{
    Gruppen ergebnis;
    for (int platz = abPlatz; !offen.empty(); ++platz) {
        if (platz > maxPlatz) { // unvollständige Eingabe: Rest bleibt gleichauf
            ergebnis.push_back(offen);
            break;
        }
        std::vector<int> mitMajoritaet;
        std::vector<int> rest;
        for (int s : offen)
            (spalte(wertungen[s], platz).anzahl >= majoritaet ? mitMajoritaet : rest).push_back(s);
        if (!mitMajoritaet.empty())
            loeseAuf(wertungen, std::move(mitMajoritaet), platz, maxPlatz, ergebnis);
        offen = std::move(rest);
    }
    return ergebnis;
}

// Spalten der Regel 11, wie `ordne` sie durchgeht: ab der ersten Mehrheit, bis nur noch `sieger` vorn liegt.
Skatingschritt schritt11(const std::vector<std::vector<int>> &wertungen, const std::vector<int> &starter,
                         const std::vector<int> &sieger, int abPlatz, int maxPlatz, int majoritaet)
{
    Skatingschritt x;
    x.regel = 11;
    x.platz = abPlatz;
    x.starter = starter;
    x.sieger = sieger;
    std::vector<int> vorn;
    for (int platz = abPlatz; platz <= maxPlatz; ++platz) {
        if (vorn.empty())
            for (int s : starter)
                if (spalte(wertungen[s], platz).anzahl >= majoritaet)
                    vorn.push_back(s);
        if (vorn.empty())
            continue;
        Spalte beste = spalte(wertungen[vorn.front()], platz);
        for (int s : vorn)
            if (besser(spalte(wertungen[s], platz), beste))
                beste = spalte(wertungen[s], platz);
        std::erase_if(vorn, [&](int s) { return spalte(wertungen[s], platz) != beste; });
        Skatingschritt::Spalte sp{platz, {}, {}};
        for (int s : starter) {
            sp.anzahl.push_back(spalte(wertungen[s], platz).anzahl);
            sp.summe.push_back(spalte(wertungen[s], platz).summe);
        }
        x.spalten.push_back(std::move(sp));
        if (vorn.size() == 1)
            break;
    }
    return x;
}

} // namespace

std::vector<double> werteTanz(const TanzWertungen &wertungen)
{
    const int n = static_cast<int>(wertungen.size());
    std::vector<double> plaetze(n, 0.0);
    if (n == 0)
        return plaetze;

    const int wr = static_cast<int>(wertungen.front().size());
    std::vector<int> alle(n);
    for (int i = 0; i < n; ++i)
        alle[i] = i;

    int naechster = 1;
    for (const auto &gruppe : ordne(wertungen, alle, 1, n, wr / 2 + 1)) {
        const int k = static_cast<int>(gruppe.size());
        const double platz = naechster + (k - 1) / 2.0;
        for (int s : gruppe)
            plaetze[s] = platz;
        naechster += k;
    }
    return plaetze;
}

std::vector<Endplatz> werteSumme(const std::vector<std::vector<double>> &tanzplaetze,
                                 const std::vector<TanzWertungen> &wertungen,
                                 std::vector<Skatingschritt> *schritte)
{
    const int taenze = static_cast<int>(tanzplaetze.size());
    const int n = taenze ? static_cast<int>(tanzplaetze.front().size()) : 0;
    // Uneinheitliche Paarzahl je Tanz: nicht auswertbar (pruefeEndrunde meldet es).
    for (const auto &tanz : tanzplaetze)
        if (static_cast<int>(tanz.size()) != n)
            return {};
    std::vector<Endplatz> plaetze(n);
    for (int s = 0; s < n; ++s)
        for (int t = 0; t < taenze; ++t)
            plaetze[s].summe += tanzplaetze[t][s];

    // Für Regel 11: alle Wertungen eines Starters über alle Tänze hintereinander.
    std::vector<std::vector<int>> alleWertungen(n);
    int wertungenJeStarter = 0;
    for (const auto &tanz : wertungen) {
        for (int s = 0; s < n && s < static_cast<int>(tanz.size()); ++s)
            alleWertungen[s].insert(alleWertungen[s].end(), tanz[s].begin(), tanz[s].end());
    }
    if (n)
        wertungenJeStarter = static_cast<int>(alleWertungen.front().size());
    const int majoritaet11 = wertungenJeStarter / 2 + 1;
    // In einer Rangliste über Turniere kann eine Wertung schlechter sein als der letzte Rang.
    int maxPlatz11 = n;
    for (const auto &zeile : alleWertungen)
        for (int w : zeile)
            maxPlatz11 = std::max(maxPlatz11, w);

    auto vergib = [&](const std::vector<int> &starter, int platz, int regel) {
        const int k = static_cast<int>(starter.size());
        for (int s : starter) {
            plaetze[s].platz = platz + (k - 1) / 2.0;
            plaetze[s].regel = regel;
            plaetze[s].geteilt = k > 1;
        }
    };

    struct R10 {
        int anzahl = 0;
        double summe = 0;
        bool operator==(const R10 &) const = default;
    };
    // Halbe Plätze zählen erst beim nächsten ganzen Platz mit (2,5 gilt als
    // "3. und besser"), gehen aber mit ihrem Wert in die Summe ein.
    auto r10 = [&](int s, int platz) {
        R10 r;
        for (int t = 0; t < taenze; ++t) {
            if (tanzplaetze[t][s] <= platz) {
                ++r.anzahl;
                r.summe += tanzplaetze[t][s];
            }
        }
        return r;
    };
    auto besser10 = [](const R10 &a, const R10 &b) {
        if (a.anzahl != b.anzahl)
            return a.anzahl > b.anzahl;
        return a.summe < b.summe;
    };

    // Verteilt die Plätze ab `platz` an eine Gruppe mit gleicher Summe.
    // `regel` ist die Regel, die die Gruppe von den anderen getrennt hat.
    auto verteile = [&](auto &&selbst, std::vector<int> gruppe, int platz, int regel) -> void {
        while (!gruppe.empty()) {
            if (gruppe.size() == 1) {
                vergib(gruppe, platz, regel);
                return;
            }
            // Regel 10: Anzahl und Summe der Tanzplätze "platz und besser".
            R10 bestwert = r10(gruppe.front(), platz);
            for (int s : gruppe)
                if (besser10(r10(s, platz), bestwert))
                    bestwert = r10(s, platz);
            std::vector<int> beste, rest;
            for (int s : gruppe)
                (r10(s, platz) == bestwert ? beste : rest).push_back(s);

            regel = 10;
            const int k = static_cast<int>(beste.size());
            if (schritte) {
                Skatingschritt x;
                x.platz = platz;
                x.starter = gruppe;
                x.sieger = beste;
                x.spalten.push_back({platz, {}, {}});
                for (int s : gruppe) {
                    x.spalten[0].anzahl.push_back(r10(s, platz).anzahl);
                    x.spalten[0].summe.push_back(r10(s, platz).summe);
                }
                schritte->push_back(std::move(x));
            }
            if (k == 1) {
                vergib(beste, platz, 10);
            } else {
                // Regel 10 trennt `beste` nicht: Regel 11 nur für diese Paare,
                // beginnend beim umstrittenen Platz. Das beste Paar erhält den
                // Platz, die übrigen gehen für den nächsten Platz zurück zu
                // Regel 10 (Regel 11d). Paare, die nach Regel 10 schlechter
                // sind (`rest`), liegen in jedem Fall dahinter.
                std::vector<int> sieger = ordne(alleWertungen, beste, platz, maxPlatz11, majoritaet11).front();
                if (schritte)
                    schritte->push_back(schritt11(alleWertungen, beste, sieger, platz, maxPlatz11, majoritaet11));
                vergib(sieger, platz, 11);
                std::erase_if(beste, [&](int s) {
                    return std::find(sieger.begin(), sieger.end(), s) != sieger.end();
                });
                selbst(selbst, beste, platz + static_cast<int>(sieger.size()), 11);
            }
            platz += k;
            gruppe = std::move(rest);
        }
    };

    // Regel 9: nach Summe ordnen, Gruppen gleicher Summe gemeinsam behandeln.
    std::vector<int> reihenfolge(n);
    for (int i = 0; i < n; ++i)
        reihenfolge[i] = i;
    std::stable_sort(reihenfolge.begin(), reihenfolge.end(),
                     [&](int a, int b) { return plaetze[a].summe < plaetze[b].summe; });
    for (size_t i = 0; i < reihenfolge.size();) {
        size_t j = i + 1;
        while (j < reihenfolge.size()
               && plaetze[reihenfolge[j]].summe == plaetze[reihenfolge[i]].summe)
            ++j;
        verteile(verteile, {reihenfolge.begin() + i, reihenfolge.begin() + j},
                 static_cast<int>(i) + 1, 9);
        i = j;
    }
    return plaetze;
}

Endergebnis werteEndrunde(const std::vector<TanzWertungen> &wertungen)
{
    Endergebnis e;
    for (const auto &tanz : wertungen)
        e.tanzplaetze.push_back(werteTanz(tanz));
    e.plaetze = werteSumme(e.tanzplaetze, wertungen);
    return e;
}

std::vector<std::string> pruefeEndrunde(const std::vector<TanzWertungen> &wertungen)
{
    std::vector<std::string> hinweise;
    // Alle Tänze brauchen dieselbe Paarzahl, alle Zeilen dieselbe WR-Zahl.
    const std::size_t paare = wertungen.empty() ? 0 : wertungen.front().size();
    const std::size_t richter = paare ? wertungen.front().front().size() : 0;
    for (size_t t = 0; t < wertungen.size(); ++t) {
        bool passt = wertungen[t].size() == paare;
        for (const auto &zeile : wertungen[t])
            passt = passt && zeile.size() == richter;
        if (!passt) {
            hinweise.push_back(satz("Tanz %1: unvollständig (Zahl der Paare oder Wertungen passt nicht zum ersten Tanz)", t + 1));
            return hinweise;
        }
    }
    for (size_t t = 0; t < wertungen.size(); ++t) {
        const auto &tanz = wertungen[t];
        const int n = static_cast<int>(tanz.size());
        const int wr = n ? static_cast<int>(tanz.front().size()) : 0;
        for (int w = 0; w < wr; ++w) {
            std::vector<int> vergeben(n + 1, 0);
            bool gueltig = true;
            for (int s = 0; s < n && gueltig; ++s) {
                const int p = tanz[s][w];
                if (p < 1 || p > n) {
                    hinweise.push_back(satz("Tanz %1, WR %2: Wertung fehlt oder ungültig", t + 1, w + 1));
                    gueltig = false;
                } else {
                    ++vergeben[p];
                }
            }
            for (int p = 1; gueltig && p <= n; ++p) {
                if (vergeben[p] > 1)
                    hinweise.push_back(satz("Tanz %1, WR %2: Platz %3 mehrfach vergeben", t + 1, w + 1, p));
            }
        }
    }
    return hinweise;
}

} // namespace tz
