#include "ablaufwdsfwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "hauptfenster.h"

#include <QPushButton>

namespace tz {

void ablaufWdsfEinzelTest(Hauptfenster &f, const std::function<void(bool, const QString &)> &pruefe)
{
    using namespace ablauf;
    using enum Feld;
    Buehne b(f, pruefe, QStringLiteral("wdsf-einzel"));
    WdsfGegenstelle wdsf(b);
    wdsf.wettbewerb(1000, {{"type", "OPEN"}, {"discipline", "Standard"}, {"age", "Adult"}, {"name", "WDSF Open Standard Adult"}});
    wdsf.wettbewerb(1001, {{"type", "WORLD OPEN"}, {"discipline", "Latin"}, {"age", "Adult"}, {"name", "WDSF World Open Latin Adult"}});
    for (const char *x : {"A", "B", "C", "D", "E", "", "F", "G", "H"}) {
        if (*x < 'F')
            wdsf.offizieller(1000, x);
        wdsf.offizieller(1001, x);
    }
    for (int nr = 101; nr <= 115; ++nr)
        wdsf.paar(1000, nr);
    for (int nr = 201; nr <= 212; ++nr)
        wdsf.paar(1001, nr);
    const QString pfad = wdsf.lade(f);
    if (pfad.isEmpty())
        return;
    b.oeffne(pfad, 0);
    b.vergleiche({.name = "geladen", .runde = kGesamt});
    b.weiter("Turnier beginnen");
    for (int nr = 101; nr <= 115; ++nr)
        b.anwesend(nr, nr != 115);
    wdsf.paar(1000, 116);
    wdsf.uebernimm(f, 0, false, true);
    b.anwesend(116, true);
    b.vergleiche({.name = "Check-in", .runde = kGesamt});
    b.weiter("Vorrunde anlegen");
    b.a()->losKnopf()->click();
    b.weiter("Vorrunde: zur Wertung");
    const QString feld1("101-114 116");
    for (const char *x : {"A", "B", "C", "D", "E"})
        b.papier(x, kreuzeOhne(feld1, {"109 111 116", "109 112 116", "109 111 116", "109 112 116", "109 112 116"}));
    b.weiter("Vorrunde auswerten");
    b.weiter("Zwischenrunde anlegen");
    wdsf.melde(f, 0);
    b.vergleiche({.name = "Vorrunde entschieden", .runde = 0});
    b.vergleiche({.name = "gesamt", .runde = kGesamt});
}

} // namespace tz
