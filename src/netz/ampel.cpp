#include "netz/ampel.h"

#include "kern/qsatz.h"

namespace tz::netz {

QString ampelText(Ampelfarbe f)
{
    switch (f) {
    case Ampelfarbe::Gruen: return QSATZ("verbunden");
    case Ampelfarbe::Gelb: return QSATZ("holt Stand nach");
    case Ampelfarbe::Rot: return QSATZ("keine Verbindung");
    }
    return {};
}

Ampelfarbe ampel(const AmpelEingabe &e, const Zeiten &z)
{
    if (e.konflikt)
        return Ampelfarbe::Rot;
    if (e.istHauptrechner)
        return Ampelfarbe::Gruen;
    if (!e.verbunden || e.msSeitLetzterAntwort >= z.rotAbMs)
        return Ampelfarbe::Rot;
    if (e.lokalerStand < e.standHauptrechner || e.msSeitLetzterAntwort >= z.gelbAbMs)
        return Ampelfarbe::Gelb;
    return Ampelfarbe::Gruen;
}

} // namespace tz::netz
