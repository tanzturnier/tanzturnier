#include "esvnachlauf.h"

#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"

#include <algorithm>
#include <utility>

namespace tz {

namespace {

Turnier *zuId(Veranstaltung &v, int id)
{
    const auto it = std::ranges::find(v.turniere, id, &Turnier::id);
    return it == v.turniere.end() ? nullptr : &*it;
}

Turnier *zuIndex(Veranstaltung &v, int i)
{
    return i >= 0 && i < static_cast<int>(v.turniere.size()) ? &v.turniere[static_cast<std::size_t>(i)] : nullptr;
}

} // namespace

EsvVorgang beginneEsvVorgang(Veranstaltung &v, int turnier, bool ausfall, const QDateTime &jetzt)
{
    Turnier *t = zuIndex(v, turnier);
    if (!t)
        return {};
    const bool ausgefallen = t->ablauf.zustand == Ablaufzustand::Ausgefallen; // auch neben einem gewerteten führenden Turnier
    if (!ausfall) // den Ausfall meldet jedes Turnier für sich
        if (const Turnier *f = fuehrendesTurnier(v, *t))
            t = zuId(v, f->id);
    EsvVorgang e;
    e.turnierId = t->id;
    e.endergebnis = !ausfall && !ausgefallen && endergebnisFuerUnterlagen(*t);
    if (e.endergebnis && t->ablauf.ende.empty() && t->ablauf.zustand == Ablaufzustand::Laeuft) {
        e.endzeitId = t->id;
        t->ablauf.ende = jetzt.toString(Qt::ISODate).toStdString();
    }
    return e;
}

void nimmEndzeitZurueck(Veranstaltung &v, const EsvVorgang &e)
{
    if (Turnier *t = e.endzeitId ? zuId(v, e.endzeitId) : nullptr; t && t->ablauf.zustand == Ablaufzustand::Laeuft)
        t->ablauf.ende.clear();
}

bool vermerkeAusfallmeldung(Veranstaltung &v, const EsvVorgang &e)
{
    Turnier *t = zuId(v, e.turnierId);
    if (!t || t->ablauf.zustand != Ablaufzustand::Ausgefallen)
        return false;
    t->ablauf.esvErstellt = true;
    return true;
}

bool vermerkeStichrunden(Veranstaltung &v, const EsvVorgang &e)
{
    Turnier *t = e.endergebnis ? zuId(v, e.turnierId) : nullptr;
    if (!t)
        return false;
    t->ablauf.esvStichrunden = ausgewerteteStichrunden(*t, regelnDesTurniers(v, *t));
    return true;
}

bool vermerkeAnnahme(Veranstaltung &v, int turnier, bool angenommen)
{
    Turnier *t = zuIndex(v, turnier);
    return t && std::exchange(t->ablauf.esvAngenommen, angenommen) != angenommen;
}

bool vermerkeErgebnisdatei(Veranstaltung &v, int turnier)
{
    Turnier *t = zuIndex(v, turnier);
    return t && !std::exchange(t->ablauf.esvErstellt, true);
}

} // namespace tz
