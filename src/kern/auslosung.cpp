#include "auslosung.h"

#include <algorithm>

namespace tz {

// SplitMix64 (gemeinfreier Standardalgorithmus, feste 64-Bit-Arithmetik).
std::uint64_t Zufall::naechste()
{
    std::uint64_t z = (m_zustand += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::uint64_t Zufall::unter(std::uint64_t grenze)
{
    if (grenze <= 1)
        return 0;
    // Werte oberhalb des größten Vielfachen von `grenze` verwerfen.
    const std::uint64_t schwelle = (0 - grenze) % grenze; // = 2^64 mod grenze
    for (;;) {
        const std::uint64_t r = naechste();
        if (r >= schwelle)
            return r % grenze;
    }
}

namespace {

std::vector<std::vector<int>> teile(std::vector<int> folge, int gruppen, Zufall &zufall)
{
    // Fisher-Yates, eigene Umsetzung (std::shuffle ist nicht plattformgleich).
    for (std::size_t i = folge.size(); i > 1; --i) {
        const std::size_t j = static_cast<std::size_t>(zufall.unter(i));
        std::swap(folge[i - 1], folge[j]);
    }
    const int n = static_cast<int>(folge.size());
    std::vector<std::vector<int>> ergebnis(gruppen);
    const int basis = n / gruppen;
    const int rest = n % gruppen;
    int pos = 0;
    for (int g = 0; g < gruppen; ++g) {
        const int groesse = basis + (g < rest ? 1 : 0);
        ergebnis[g].assign(folge.begin() + pos, folge.begin() + pos + groesse);
        std::sort(ergebnis[g].begin(), ergebnis[g].end());
        pos += groesse;
    }
    return ergebnis;
}

} // namespace

Auslosung loseGruppen(const std::vector<int> &startnummern, int taenze, int gruppen,
                      std::uint64_t startwert, bool jeTanzNeu)
{
    Auslosung a(std::max(taenze, 0));
    const int n = static_cast<int>(startnummern.size());
    if (n == 0)
        return a;
    gruppen = std::clamp(gruppen, 1, n);
    Zufall zufall(startwert);
    for (std::size_t t = 0; t < a.size(); ++t)
        a[t] = (t == 0 || jeTanzNeu) ? teile(startnummern, gruppen, zufall) : a[0];
    return a;
}

bool hatAuslosung(const Runde &r)
{
    return r.auslosung.herkunft != Losherkunft::Keine && !r.auslosung.gruppen.empty();
}

std::vector<std::string> pruefeAuslosung(const Auslosung &a, const std::vector<int> &startnummern, int taenze,
                                         const std::vector<std::string> &taenzeNamen)
{
    std::vector<std::string> h;
    if (static_cast<int>(a.size()) != taenze) {
        h.push_back("Einteilung für " + std::to_string(a.size()) + " Tänze, die Runde hat "
                    + std::to_string(taenze) + ".");
        return h;
    }
    for (std::size_t t = 0; t < a.size(); ++t) {
        const std::string tanz = t < taenzeNamen.size() ? taenzeNamen[t] : "Tanz " + std::to_string(t + 1);
        std::vector<int> gesehen;
        for (std::size_t g = 0; g < a[t].size(); ++g) {
            if (a[t][g].empty())
                h.push_back(tanz + ": Gruppe " + std::to_string(g + 1) + " ist leer.");
            for (int nr : a[t][g]) {
                if (std::find(startnummern.begin(), startnummern.end(), nr) == startnummern.end())
                    h.push_back(tanz + ": Nr. " + std::to_string(nr) + " tanzt in dieser Runde nicht.");
                else if (std::find(gesehen.begin(), gesehen.end(), nr) != gesehen.end())
                    h.push_back(tanz + ": Nr. " + std::to_string(nr) + " ist mehrfach eingeteilt.");
                gesehen.push_back(nr);
            }
        }
        for (int nr : startnummern)
            if (std::find(gesehen.begin(), gesehen.end(), nr) == gesehen.end())
                h.push_back(tanz + ": Nr. " + std::to_string(nr) + " fehlt.");
    }
    return h;
}

bool auslosungPasst(const Turnier &t, const Runde &r)
{
    if (!hatAuslosung(r))
        return false;
    const int taenze = static_cast<int>((r.taenze.empty() ? t.taenze : r.taenze).size());
    return pruefeAuslosung(r.auslosung.gruppen, r.startnummern, taenze).empty();
}

Auslosung passeAuslosungAn(const Auslosung &alt, const std::vector<int> &startnummern, int taenze)
{
    Auslosung a = alt;
    if (taenze <= 0)
        return {};
    if (a.empty())
        a.push_back({});
    while (static_cast<int>(a.size()) < taenze)
        a.push_back(a.front());
    a.resize(static_cast<std::size_t>(taenze));
    for (auto &tanz : a) {
        std::vector<int> gesehen;
        for (auto &gruppe : tanz) {
            std::vector<int> bleibt;
            for (int nr : gruppe)
                if (std::find(startnummern.begin(), startnummern.end(), nr) != startnummern.end()
                    && std::find(gesehen.begin(), gesehen.end(), nr) == gesehen.end()) {
                    bleibt.push_back(nr);
                    gesehen.push_back(nr);
                }
            gruppe = std::move(bleibt);
        }
        tanz.erase(std::remove_if(tanz.begin(), tanz.end(), [](const auto &g) { return g.empty(); }), tanz.end());
        for (int nr : startnummern) {
            if (std::find(gesehen.begin(), gesehen.end(), nr) != gesehen.end())
                continue;
            if (tanz.empty())
                tanz.push_back({});
            std::size_t kleinste = tanz.size() - 1;
            for (std::size_t g = tanz.size(); g-- > 0;)
                if (tanz[g].size() < tanz[kleinste].size())
                    kleinste = g;
            tanz[kleinste].push_back(nr);
            gesehen.push_back(nr);
        }
    }
    return a;
}

std::vector<std::vector<int>> leseGruppenZeilen(const std::vector<std::string> &zeilen,
                                                std::vector<std::string> *fehler)
{
    std::vector<std::vector<int>> gruppen;
    for (std::size_t z = 0; z < zeilen.size(); ++z) {
        std::vector<int> gruppe;
        std::string wort;
        auto nimm = [&] {
            if (wort.empty())
                return;
            bool ziffern = wort.size() <= 6;
            for (char c : wort)
                ziffern = ziffern && c >= '0' && c <= '9';
            if (!ziffern || std::stoi(wort) <= 0) {
                if (fehler)
                    fehler->push_back("Zeile " + std::to_string(z + 1) + ": „" + wort + "“ ist keine Startnummer.");
            } else {
                gruppe.push_back(std::stoi(wort));
            }
            wort.clear();
        };
        for (char c : zeilen[z]) {
            if (c == ' ' || c == ',' || c == ';' || c == '\t' || c == '\r')
                nimm();
            else
                wort += c;
        }
        nimm();
        if (!gruppe.empty())
            gruppen.push_back(std::move(gruppe));
    }
    return gruppen;
}

Auslosung baueAuslosung(const std::vector<std::vector<std::vector<int>>> &jeTanz, int taenze, bool alleGleich)
{
    Auslosung a;
    if (taenze <= 0)
        return a;
    if (alleGleich) {
        a.assign(static_cast<std::size_t>(taenze), jeTanz.empty() ? std::vector<std::vector<int>>{} : jeTanz.front());
        return a;
    }
    a = jeTanz;
    return a;
}

} // namespace tz
