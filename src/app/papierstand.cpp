#include "papierstand.h"

#include "kern/auswertung.h"

#include <algorithm>

namespace tz {

std::optional<bool> Papierstand::stehtDrauf(const Turnier &t, int startnummer) const
{
    const auto it = m_antworten.find({t.id, t.ablauf.runde, startnummer});
    return it == m_antworten.end() ? std::nullopt : std::optional(it->second);
}

void Papierstand::setze(const Turnier &t, int startnummer, std::optional<bool> steht)
{
    if (steht)
        m_antworten[{t.id, t.ablauf.runde, startnummer}] = *steht;
    else
        m_antworten.erase({t.id, t.ablauf.runde, startnummer});
}

std::vector<int> Papierstand::nichtDabei(const Runde &r)
{
    std::vector<int> l;
    for (int s = 0; s < static_cast<int>(r.startnummern.size()); ++s)
        if (feldDurchAusfall(r, 0, s))
            l.push_back(r.startnummern[static_cast<std::size_t>(s)]);
    return l;
}

int Papierstand::frage(const Turnier &t, const Runde &r) const
{
    for (int nr : nichtDabei(r))
        if (!stehtDrauf(t, nr))
            return nr;
    return 0;
}

std::vector<int> Papierstand::ohneZeile(const Turnier &t, const Runde &r) const
{
    std::vector<int> l = nichtDabei(r);
    std::erase_if(l, [&](int nr) { return stehtDrauf(t, nr).value_or(true); });
    return l;
}

bool Papierstand::ohneZeile(const Turnier &t, const Runde &r, int starter) const
{
    return feldDurchAusfall(r, 0, starter) && !stehtDrauf(t, r.startnummern[static_cast<std::size_t>(starter)]).value_or(true);
}

bool Papierstand::zeileFehlt(const Turnier &t, const Runde &r, const std::vector<int> &verschiedene) const
{
    const std::vector<int> ohne = ohneZeile(t, r);
    return std::ranges::any_of(verschiedene, [&](int nr) { return std::ranges::find(ohne, nr) != ohne.end(); });
}

void Papierstand::vergissAntworten(const Turnier &t)
{
    std::erase_if(m_antworten, [&](const auto &x) { return std::get<0>(x.first) == t.id; });
}

void Papierstand::raeumeAuf(const Turnier &t, const Runde &r)
{
    const std::vector<int> fehlen = nichtDabei(r);
    std::erase_if(m_antworten, [&](const auto &x) {
        const auto &[turnier, runde, nr] = x.first;
        return turnier == t.id && runde == t.ablauf.runde && std::find(fehlen.begin(), fehlen.end(), nr) == fehlen.end();
    });
}

void Papierstand::zeileGetippt(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz)
{
    m_spalten[{t.id, t.ablauf.runde, wertungsrichterId, tanz}] = {false, ohneZeile(t, r)};
}

void Papierstand::nummerGetippt(const Turnier &t, int wertungsrichterId, int tanz, bool leer)
{
    if (leer)
        m_spalten[{t.id, t.ablauf.runde, wertungsrichterId, tanz}] = {true, {}};
}

void Papierstand::uebernommen(const Turnier &t, int wertungsrichterId, int tanz)
{
    m_spalten[{t.id, t.ablauf.runde, wertungsrichterId, tanz}] = {true, {}};
}

void Papierstand::vergissSpalten(const Turnier &t)
{
    std::erase_if(m_spalten, [&](const auto &x) { return std::get<0>(x.first) == t.id && std::get<1>(x.first) == t.ablauf.runde; });
}

bool Papierstand::getippt(const Turnier &t, int wertungsrichterId, int tanz) const
{
    return m_spalten.contains({t.id, t.ablauf.runde, wertungsrichterId, tanz});
}

bool Papierstand::zeilenEgal(const Turnier &t, int wertungsrichterId, int tanz) const
{
    const auto it = m_spalten.find({t.id, t.ablauf.runde, wertungsrichterId, tanz});
    return it != m_spalten.end() && it->second.egal;
}

bool Papierstand::veraltet(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz, bool belegt) const
{
    const auto it = m_spalten.find({t.id, t.ablauf.runde, wertungsrichterId, tanz});
    if (it == m_spalten.end())
        return belegt && !nichtDabei(r).empty();
    return !it->second.egal && it->second.ohne != ohneZeile(t, r);
}

} // namespace tz
