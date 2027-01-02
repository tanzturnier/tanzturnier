// Farben zu den Bedeutungen im Zeitplan (zeitplanstand.h, zeitplantexte.h).
#pragma once

#include "systemfarben.h"
#include "zeitplanstand.h"

namespace tz {

inline Farbrolle rolle(Planton t)
{
    switch (t) {
    case Planton::Erfolg: return Farbrolle::Erfolg;
    case Planton::Wartet: return Farbrolle::Wartet;
    case Planton::Fehler: return Farbrolle::Fehler;
    case Planton::Gedaempft: break;
    }
    return Farbrolle::Gedaempft;
}
inline Farbrolle ernstrolle(int art) { return art == Planhinweis::Hart ? Farbrolle::Fehler : Farbrolle::Wartet; }

} // namespace tz
