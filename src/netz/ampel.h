// Verbindungsanzeige an jedem Rechner: grün / gelb / rot.
// Reine Funktion der Eingaben; Schwellen aus Zeiten.
//   rot  : Konflikt, nicht verbunden, oder letzte Antwort >= rotAbMs alt
//   gelb : verbunden, aber Stand wird nachgeholt (lokal < Hauptrechner)
//          oder letzte Antwort >= gelbAbMs alt (Wackler)
//   grün : verbunden, Antwort frisch, Stand gleich; Hauptrechner selbst
//          ist grün, solange kein Konflikt besteht
#pragma once

#include "netz/protokoll.h"

namespace tz::netz {

enum class Ampelfarbe { Gruen, Gelb, Rot };
QString ampelText(Ampelfarbe f);

struct AmpelEingabe {
    bool istHauptrechner = false;
    bool konflikt = false;
    bool verbunden = false;
    qint64 msSeitLetzterAntwort = 0;
    quint64 lokalerStand = 0;
    quint64 standHauptrechner = 0;
};

Ampelfarbe ampel(const AmpelEingabe &e, const Zeiten &z);

} // namespace tz::netz
