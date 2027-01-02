#include "planstand.h"

#include <utility>

namespace tz {

Planstand planstandVon(const Veranstaltung &v)
{
    Planstand s{v.zeitplan, {}, {}, {}};
    for (const Turnier &t : v.turniere) {
        s.vorgaben[t.id] = t.zeitvorgaben;
        s.flaechen[t.id] = t.flaecheId;
        std::vector<Istzeit> ist{t.siegerehrungIst};
        for (const Runde &r : t.runden)
            ist.insert(ist.end(), r.istzeiten.begin(), r.istzeiten.end());
        s.istzeiten[t.id] = std::move(ist);
    }
    return s;
}

} // namespace tz
