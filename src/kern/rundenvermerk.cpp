#include "kern/rundenvermerk.h"

#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/trickbegrenzung.h"

#include <algorithm>

namespace tz {

const char *ausfallName(Ausfallart a)
{
    static const char *arten[] = {"nicht angetreten", "Aufgabe", "Verletzung", "Disqualifikation"};
    return arten[static_cast<int>(a)];
}

std::string ausfalltext(const Turnier &t, const Runde &r, const Rundenausfall &x)
{
    const auto &taenze = effektiveTaenze(t, r);
    const auto d = static_cast<std::size_t>(std::max(0, x.abTanz));
    return (d < taenze.size() ? satz("%1 ab %2", ausfallName(x.art), taenze[d]) : satz("%1 nach der Runde", ausfallName(x.art)))
           + (x.entschuldigt ? ", " + satz("entschuldigt") : std::string()) + (x.begruendung.empty() ? "" : " (" + x.begruendung + ")");
}

const Rundenausfall *vermerkterAusfall(const Runde &r, int startnummer)
{
    const auto it = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &x) { return x.startnummer == startnummer; });
    return it == r.ausfaelle.end() ? nullptr : &*it;
}

bool gleicherAusfall(const Rundenausfall &a, const Rundenausfall &b)
{
    return a.abTanz == b.abTanz && a.art == b.art && a.entschuldigt == b.entschuldigt && a.begruendung == b.begruendung;
}

std::string ausfallErsetzt(const Turnier &t, const Runde &r, const Rundenausfall &alt, const Rundenausfall &neu)
{
    return satz("%1, Nr. %2: Vermerk „%3“ ersetzt durch „%4“.", rundenName(t, t.ablauf.runde), neu.startnummer, ausfalltext(t, r, alt), ausfalltext(t, r, neu));
}

void setzeAusfall(Runde &r, const Rundenausfall &a)
{
    std::erase_if(r.ausfaelle, [nr = a.startnummer](const Rundenausfall &x) { return x.startnummer == nr; });
    r.ausfaelle.push_back(a);
}

std::string vermerkeSchritt(const Veranstaltung &v, const Turnier &t, Runde &r, int startnummer, bool disqualifikation)
{
    setzeSchrittvermerk(r, startnummer, disqualifikation);
    const std::string stelle = mitFundstellen("TSO F I 10", starterbezeichnung(t, regelnDesTurniers(v, t)).fundstellenErsatz);
    return disqualifikation ? satz("Nr. %1: Disqualifikation wegen Schrittbegrenzung (%2)", startnummer, stelle)
                            : satz("Nr. %1: Verwarnung wegen Schrittbegrenzung (%2)", startnummer, stelle);
}

std::string nimmSchrittvermerkZurueck(Runde &r, int startnummer)
{
    entferneSchrittvermerk(r, startnummer);
    return satz("Nr. %1: Vermerk wegen Schrittbegrenzung zurückgenommen", startnummer);
}

std::string vermerkeTrick(Turnier &t, int ri, int startnummer, bool disqualifikation)
{
    disqualifikation = disqualifikation && ri != kTrickProbe;
    setzeTrickvermerk(t, ri, startnummer, disqualifikation);
    return disqualifikation ? satz("%1, Nr. %2: Disqualifikation wegen Trickbegrenzung (TSO G I 8.3.1)", trickOrt(t, ri), startnummer)
                            : satz("%1, Nr. %2: Verwarnung wegen Trickbegrenzung (TSO G I 8.3.1)", trickOrt(t, ri), startnummer);
}

std::string nimmTrickvermerkZurueck(Turnier &t, int ri, int startnummer)
{
    entferneTrickvermerk(t, ri, startnummer);
    return satz("%1, Nr. %2: Vermerk wegen Trickbegrenzung zurückgenommen", trickOrt(t, ri), startnummer);
}

std::string vermerkeVerwarnung(Runde &r, const Verwarnung &x)
{
    r.verwarnungen.push_back(x);
    return satz("Nr. %1: Verwarnung (%2)", x.startnummer, x.grund);
}

} // namespace tz
