#include "layout.h"

#include <set>
#include <utility>

namespace tz {

void layoutSeitenmass(const Layout &l, double &breite, double &hoehe)
{
    switch (l.format) {
    case Seitenformat::A4:
        breite = 210;
        hoehe = 297;
        break;
    case Seitenformat::A5:
        breite = 148;
        hoehe = 210;
        break;
    case Seitenformat::Eigen:
        breite = l.breiteMm > 0 ? l.breiteMm : 210;
        hoehe = l.hoeheMm > 0 ? l.hoeheMm : 297;
        return; // eigene Maße gelten so, wie eingegeben
    }
    if (l.quer)
        std::swap(breite, hoehe);
}

const Layout *findeLayout(const std::vector<Layout> &layouts, const std::string &kennung)
{
    if (kennung.empty())
        return nullptr;
    for (const Layout &l : layouts)
        if (l.kennung == kennung)
            return &l;
    return nullptr;
}

bool istStartnummernVorlage(const std::string &kennung)
{
    return kennung == kNummerStandard || istWdsfVorlage(kennung);
}

bool istWdsfVorlage(const std::string &kennung)
{
    return kennung == kNummerWdsf || kennung == kNummerWdsfKinder || hatWerbeflaeche(kennung);
}

bool hatWerbeflaeche(const std::string &kennung)
{
    return kennung == kNummerWdsfWerbung || kennung == kNummerWdsfKinderWerbung;
}

bool gueltigeStartnummernWahl(const std::vector<Layout> &layouts, const std::string &kennung)
{
    if (kennung == kNummerFest || istStartnummernVorlage(kennung))
        return true;
    const Layout *l = findeLayout(layouts, kennung);
    return l && l->art == LayoutArt::Startnummer;
}

const LayoutBild *findeLayoutBild(const std::vector<LayoutBild> &bilder, const std::string &kennung)
{
    if (kennung.empty())
        return nullptr;
    for (const LayoutBild &b : bilder)
        if (b.kennung == kennung)
            return &b;
    return nullptr;
}

std::vector<LayoutBild> benutzteLayoutBilder(const std::vector<Layout> &layouts, const std::vector<LayoutBild> &bilder,
                                             const std::string &werbebild)
{
    std::set<std::string> benutzt;
    if (!werbebild.empty())
        benutzt.insert(werbebild);
    for (const Layout &l : layouts) {
        if (!l.hintergrund.empty())
            benutzt.insert(l.hintergrund);
        for (const LayoutObjekt &o : l.objekte)
            if (o.art == LayoutObjektArt::Bild && !o.bild.empty())
                benutzt.insert(o.bild);
    }
    std::vector<LayoutBild> ergebnis;
    std::set<std::string> schon;
    for (const LayoutBild &b : bilder)
        if (benutzt.count(b.kennung) && schon.insert(b.kennung).second)
            ergebnis.push_back(b);
    return ergebnis;
}

} // namespace tz
