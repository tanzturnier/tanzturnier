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

namespace {

// Regeln 9 bis 11: Endplätze aus den Tanzplätzen.
class Summenwertung
{
public:
    Summenwertung(const std::vector<std::vector<double>> &tanzplaetze, const std::vector<TanzWertungen> &wertungen, int starter,
                  std::vector<Skatingschritt> *schritte)
        : m_tanzplaetze(tanzplaetze), m_alleWertungen(starter), m_schritte(schritte), m_plaetze(starter), m_maxPlatz11(starter)
    {
        for (const auto &tanz : tanzplaetze)
            for (int s = 0; s < starter; ++s)
                m_plaetze[s].summe += tanz[s];
        for (const auto &tanz : wertungen)
            for (int s = 0; s < starter && s < static_cast<int>(tanz.size()); ++s)
                m_alleWertungen[s].insert(m_alleWertungen[s].end(), tanz[s].begin(), tanz[s].end());
        if (starter)
            m_majoritaet11 = static_cast<int>(m_alleWertungen.front().size()) / 2 + 1;
        for (const auto &zeile : m_alleWertungen)
            for (int w : zeile)
                m_maxPlatz11 = std::max(m_maxPlatz11, w);
    }

    // Regel 9: nach Summe ordnen, Gruppen gleicher Summe gemeinsam behandeln.
    std::vector<Endplatz> werte()
    {
        std::vector<int> reihenfolge(m_plaetze.size());
        for (std::size_t i = 0; i < reihenfolge.size(); ++i)
            reihenfolge[i] = static_cast<int>(i);
        std::stable_sort(reihenfolge.begin(), reihenfolge.end(),
                         [&](int a, int b) { return m_plaetze[a].summe < m_plaetze[b].summe; });
        for (auto von = reihenfolge.begin(); von != reihenfolge.end();) {
            const auto bis = std::find_if(von, reihenfolge.end(), [&](int s) { return m_plaetze[s].summe != m_plaetze[*von].summe; });
            verteile({von, bis}, static_cast<int>(von - reihenfolge.begin()) + 1, 9);
            von = bis;
        }
        return std::move(m_plaetze);
    }

private:
    struct R10 {
        int anzahl = 0;
        double summe = 0;
        bool operator==(const R10 &) const = default;
    };

    // Halbe Plätze zählen erst beim nächsten ganzen Platz mit (2,5 gilt als
    // "3. und besser"), gehen aber mit ihrem Wert in die Summe ein.
    R10 r10(int s, int platz) const
    {
        R10 r;
        for (const auto &tanz : m_tanzplaetze) {
            if (tanz[s] <= platz) {
                ++r.anzahl;
                r.summe += tanz[s];
            }
        }
        return r;
    }

    static bool besser10(const R10 &a, const R10 &b)
    {
        if (a.anzahl != b.anzahl)
            return a.anzahl > b.anzahl;
        return a.summe < b.summe;
    }

    void vergib(const std::vector<int> &starter, int platz, int regel)
    {
        const int k = static_cast<int>(starter.size());
        for (int s : starter) {
            m_plaetze[s].platz = platz + (k - 1) / 2.0;
            m_plaetze[s].regel = regel;
            m_plaetze[s].geteilt = k > 1;
        }
    }

    // Verteilt die Plätze ab `platz` an eine Gruppe mit gleicher Summe.
    // `regel` ist die Regel, die die Gruppe von den anderen getrennt hat.
    void verteile(std::vector<int> gruppe, int platz, int regel)
    {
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
            if (m_schritte)
                m_schritte->push_back(schritt10(gruppe, beste, platz));
            if (beste.size() == 1)
                vergib(beste, platz, 10);
            else
                trenneNachRegel11(beste, platz);
            platz += static_cast<int>(beste.size());
            gruppe = std::move(rest);
        }
    }

    Skatingschritt schritt10(const std::vector<int> &gruppe, const std::vector<int> &beste, int platz) const
    {
        Skatingschritt x;
        x.platz = platz;
        x.starter = gruppe;
        x.sieger = beste;
        x.spalten.push_back({platz, {}, {}});
        for (int s : gruppe) {
            x.spalten[0].anzahl.push_back(r10(s, platz).anzahl);
            x.spalten[0].summe.push_back(r10(s, platz).summe);
        }
        return x;
    }

    // Regel 10 trennt `beste` nicht: Regel 11 nur für diese Paare,
    // beginnend beim umstrittenen Platz. Das beste Paar erhält den
    // Platz, die übrigen gehen für den nächsten Platz zurück zu
    // Regel 10 (Regel 11d). Paare, die nach Regel 10 schlechter
    // sind, liegen in jedem Fall dahinter.
    void trenneNachRegel11(std::vector<int> beste, int platz)
    {
        const std::vector<int> sieger = ordne(m_alleWertungen, beste, platz, m_maxPlatz11, m_majoritaet11).front();
        if (m_schritte)
            m_schritte->push_back(schritt11(m_alleWertungen, beste, sieger, platz, m_maxPlatz11, m_majoritaet11));
        vergib(sieger, platz, 11);
        std::erase_if(beste, [&](int s) { return std::find(sieger.begin(), sieger.end(), s) != sieger.end(); });
        verteile(std::move(beste), platz + static_cast<int>(sieger.size()), 11);
    }

    const std::vector<std::vector<double>> &m_tanzplaetze;
    std::vector<std::vector<int>> m_alleWertungen; // für Regel 11: je Starter über alle Tänze hintereinander
    std::vector<Skatingschritt> *m_schritte;
    std::vector<Endplatz> m_plaetze;
    int m_majoritaet11 = 1;
    int m_maxPlatz11; // in einer Rangliste über Turniere kann eine Wertung schlechter sein als der letzte Rang
};

} // namespace

std::vector<Endplatz> werteSumme(const std::vector<std::vector<double>> &tanzplaetze,
                                 const std::vector<TanzWertungen> &wertungen,
                                 std::vector<Skatingschritt> *schritte)
{
    const std::size_t n = tanzplaetze.empty() ? 0 : tanzplaetze.front().size();
    // Uneinheitliche Paarzahl je Tanz: nicht auswertbar (pruefeEndrunde meldet es).
    for (const auto &tanz : tanzplaetze)
        if (tanz.size() != n)
            return {};
    return Summenwertung(tanzplaetze, wertungen, static_cast<int>(n), schritte).werte();
}

Endergebnis werteEndrunde(const std::vector<TanzWertungen> &wertungen)
{
    Endergebnis e;
    for (const auto &tanz : wertungen)
        e.tanzplaetze.push_back(werteTanz(tanz));
    e.plaetze = werteSumme(e.tanzplaetze, wertungen);
    return e;
}

// Die Plätze eines Wertungsrichters (Spalte `w`) im Tanz `t`.
static void pruefeSpalte(const TanzWertungen &tanz, std::size_t t, std::size_t w, std::vector<std::string> &hinweise)
{
    const int n = static_cast<int>(tanz.size());
    std::vector<int> vergeben(tanz.size() + 1, 0);
    for (const auto &zeile : tanz) {
        const int p = zeile[w];
        if (p < 1 || p > n) {
            hinweise.push_back(satz("Tanz %1, WR %2: Wertung fehlt oder ungültig", t + 1, w + 1));
            return;
        }
        ++vergeben[p];
    }
    for (int p = 1; p <= n; ++p)
        if (vergeben[p] > 1)
            hinweise.push_back(satz("Tanz %1, WR %2: Platz %3 mehrfach vergeben", t + 1, w + 1, p));
}

std::vector<std::string> pruefeEndrunde(const std::vector<TanzWertungen> &wertungen)
{
    // Alle Tänze brauchen dieselbe Paarzahl, alle Zeilen dieselbe WR-Zahl.
    const std::size_t paare = wertungen.empty() ? 0 : wertungen.front().size();
    const std::size_t richter = paare ? wertungen.front().front().size() : 0;
    for (size_t t = 0; t < wertungen.size(); ++t) {
        bool passt = wertungen[t].size() == paare;
        for (const auto &zeile : wertungen[t])
            passt = passt && zeile.size() == richter;
        if (!passt)
            return {satz("Tanz %1: unvollständig (Zahl der Paare oder Wertungen passt nicht zum ersten Tanz)", t + 1)};
    }
    std::vector<std::string> hinweise;
    for (size_t t = 0; t < wertungen.size(); ++t)
        for (std::size_t w = 0; w < richter; ++w)
            pruefeSpalte(wertungen[t], t, w, hinweise);
    return hinweise;
}

} // namespace tz
