#include "seitenwahl.h"

#include <algorithm>

namespace tz {

Seitenwahl seitenwahlFuer(const Veranstaltung &v, Seitenart art, int turnier)
{
    const bool gueltig = turnier >= 0 && turnier < static_cast<int>(v.turniere.size());
    return {art, gueltig ? v.turniere[static_cast<size_t>(turnier)].id : 0, turnier};
}

Seitenwahl wiedergefunden(const Veranstaltung &v, Seitenwahl w, bool *turnierWeg)
{
    *turnierWeg = false;
    if (w.turnierId > 0) {
        const auto it = std::ranges::find(v.turniere, w.turnierId, &Turnier::id);
        *turnierWeg = it == v.turniere.end();
        w.index = *turnierWeg ? -1 : static_cast<int>(it - v.turniere.begin());
        if (*turnierWeg)
            w.art = Seitenart::Uebersicht;
    }
    if (w.art == Seitenart::Uebersicht && v.turniere.empty())
        w.art = Seitenart::Veranstaltung;
    return w;
}

bool turnierVerschoben(const Veranstaltung &v, const Seitenwahl &w)
{
    return w.turnierId > 0
           && (w.index >= static_cast<int>(v.turniere.size()) || v.turniere[static_cast<size_t>(w.index)].id != w.turnierId);
}

QList<int> turnierIds(const Veranstaltung &v)
{
    QList<int> l;
    for (const Turnier &t : v.turniere)
        l << t.id;
    return l;
}

} // namespace tz
