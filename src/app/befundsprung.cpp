#include "befundsprung.h"

#include "freiesfenster.h"
#include "hauptfenster.h"
#include "kern/veranstaltungspruefung.h"
#include "seiten.h"
#include "stammseiten.h"
#include "turnierfenster.h"
#include "zeitplanseite.h"

#include <algorithm>

namespace tz {

void springeZumBefund(Hauptfenster &f, const Veranstaltungsbefund &b)
{
    const auto &ts = f.veranstaltung().turniere;
    const auto t = std::ranges::find(ts, b.turnierId, &Turnier::id);
    const int i = t == ts.end() ? -1 : static_cast<int>(t - ts.begin());
    if (b.turnierId != 0 && i < 0)
        return; // inzwischen gelöscht
    switch (b.stelle) {
    case Pruefstelle::Veranstaltung: f.zeigeSeite(Seitenart::Veranstaltung); break;
    case Pruefstelle::Turnierdaten:
        f.zeigeSeite(Seitenart::Turnier, i);
        f.turnierSeite()->zeigeTurnierdaten();
        break;
    case Pruefstelle::Wertungsrichter:
        f.zeigeSeite(Seitenart::Turnier, i);
        f.turnierSeite()->zeigeWertungsrichter();
        break;
    case Pruefstelle::Turnierleitung:
        f.zeigeSeite(Seitenart::Turnier, i);
        f.turnierSeite()->zeigeTurnierleitung();
        break;
    case Pruefstelle::Startgeld:
        f.zeigeSeite(Seitenart::Turnier, i);
        f.turnierSeite()->zeigeStartgeld();
        break;
    case Pruefstelle::Startliste: f.zeigeSeite(Seitenart::Startliste, i); return; // eigenes Fenster
    case Pruefstelle::Turnierfenster:
        if (TurnierFenster *fenster = f.oeffneTurnierfenster(i))
            fenster->waehleReiter(0);
        return;
    case Pruefstelle::Starter:
        f.zeigeSeite(Seitenart::Starter);
        f.starterSeite()->waehleStarter(b.id);
        break;
    case Pruefstelle::Zeitplan:
        f.zeigeSeite(Seitenart::Zeitplan);
        if (b.id)
            f.zeitplanSeite()->zeigePosition(b.id);
        break;
    case Pruefstelle::Personalplanung: f.zeigeSeite(Seitenart::Personalplan); break;
    }
    holeNachVorn(&f);
}

} // namespace tz
