#include "zettelausdrucke.h"

#include <algorithm>

namespace tz {

Zettelausdrucke &Zettelausdrucke::hier()
{
    static Zettelausdrucke alle;
    return alle;
}

void Zettelausdrucke::merke(const QList<Dokument> &dokumente)
{
    for (const Dokument &d : dokumente) {
        if (!d.zettelrunde || !d.fehler.isEmpty())
            continue;
        const Zettelrunde &z = *d.zettelrunde;
        Stapel &s = m_stapel[{z.turnierId, z.runde}];
        if (s.startnummern != z.startnummern)
            s = {z.startnummern, {}};
        s.ohne.insert(z.ohne);
        emit gedruckt(z.turnierId, z.runde);
    }
}

void Zettelausdrucke::vergiss() { m_stapel.clear(); }

std::vector<int> Zettelausdrucke::verschieden(const Turnier &t, const Runde &r) const
{
    const auto it = m_stapel.find({t.id, t.ablauf.runde});
    if (it == m_stapel.end() || it->second.startnummern != r.startnummern)
        return {};
    std::vector<int> l;
    for (int nr : r.startnummern) {
        const auto fehlt = std::ranges::count_if(it->second.ohne, [nr](const auto &x) { return std::ranges::find(x, nr) != x.end(); });
        if (fehlt > 0 && fehlt < static_cast<std::ptrdiff_t>(it->second.ohne.size()))
            l.push_back(nr);
    }
    return l;
}

bool Zettelausdrucke::zeileFehlt(const Turnier &t, const Runde &r, const Papierstand &papier) const
{
    const std::vector<int> ohne = papier.ohneZeile(t, r);
    return std::ranges::any_of(verschieden(t, r), [&](int nr) { return std::ranges::find(ohne, nr) != ohne.end(); });
}

} // namespace tz
