#include "netz/ampel.h"

namespace tz::netz {

QString ampelText(Ampelfarbe f)
{
    switch (f) {
    case Ampelfarbe::Gruen: return QStringLiteral("verbunden");
    case Ampelfarbe::Gelb: return QStringLiteral("holt Stand nach");
    case Ampelfarbe::Rot: return QStringLiteral("keine Verbindung");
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
