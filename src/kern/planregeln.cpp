#include "planregeln.h"

#include "kern/regelfassung.h"
#include "kern/uebersicht.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <map>

namespace tz {

namespace {

long long sek(const std::string &iso)
{
    long long s = 0;
    return zeitpunktInSekunden(iso, &s) ? s : -1;
}
std::string uhr(const std::string &iso) { return iso.size() >= 16 ? iso.substr(11, 5) : std::string(); }

enum class Altersgruppe { Andere, Kinder, Junioren1, Junioren2, Jugend };
Altersgruppe altersgruppe(const std::string &g)
{
    auto beginnt = [&](const char *s) { return g.rfind(s, 0) == 0; };
    if (beginnt("Juv") || beginnt("Kin"))
        return Altersgruppe::Kinder;
    if (beginnt("Jun"))
        return g.size() >= 2 && (g.ends_with("II") || g.ends_with("2")) ? Altersgruppe::Junioren2 : Altersgruppe::Junioren1;
    if (beginnt("Jug") || beginnt("Youth"))
        return Altersgruppe::Jugend;
    return Altersgruppe::Andere;
}

bool enthaelt(const std::string &s, const char *teil) { return s.find(teil) != std::string::npos; }
// „Meisterschaften und Cups“ der WDSF-Organisationshinweise.
bool wdsfMeisterschaftOderCup(const Turnier &t)
{
    return verbandDesTurniers(t) == Verband::WDSF
           && (t.turnierform == "WDSF WM" || enthaelt(t.turnierform, "KM") || enthaelt(t.turnierform, "Cup"));
}

} // namespace

std::string endzeitDesTurniers(const Turnier &t)
{
    if (verbandDesTurniers(t) != Verband::WDSF)
        return {};
    switch (altersgruppe(t.startgruppe)) {
    case Altersgruppe::Kinder: return "21:00";
    case Altersgruppe::Junioren1: return "22:00";
    case Altersgruppe::Junioren2: return "23:00";
    default: return {};
    }
}

Befundzahl zaehleBefunde(const std::vector<Regelergebnis> &l)
{
    Befundzahl z;
    for (const Regelergebnis &r : l)
        for (const Planbefund &b : r.befunde)
            ++(b.verstoss ? z.verstoesse : z.hinweise);
    return z;
}

std::vector<Regelergebnis> pruefePlanregeln(const Veranstaltung &v)
{
    std::vector<Regelergebnis> l{
        {Planregel::Reihenfolge, "Reihenfolge der Runden", "", 0, {}},
        {Planregel::Rundenpause, "Pause zwischen den Runden", "WDSF Rules E.9.1; TSO F I 6.5.1.4 und 6.5.5", 0, {}},
        {Planregel::Umziehpause, "Umziehpause zwischen Standard und Latein", "Zeitvorgabe, für Amateure ohne Minutenangabe in den Regeln", 0, {}},
        {Planregel::Endzeit, "Finale und Siegerehrung der Kinder und Junioren rechtzeitig zu Ende", "WDSF Rules E.9.2", 0, {}},
        {Planregel::Teilung, "Kinder, Junioren und Jugend nicht geteilt", "TSO C 17.2", 0, {}},
        {Planregel::Ankuendigung, "Beginn nicht vor der angekündigten Zeit", "TSO C 17.1", 0, {}},
        {Planregel::FesteZeit, "Eingetragene Uhrzeiten eingehalten", "„Nicht vor“ im Zeitplan", 0, {}},
        {Planregel::WdsfTag, "Meisterschaften und Cups: nicht vor 9 Uhr, höchstens 4 Stunden zwischen zwei Runden", "WDSF-Organisationshinweise", 0, {}},
        {Planregel::Gleichzeitig, "Paare und Wertungsrichter nicht gleichzeitig auf zwei Flächen", "", 0, {}},
    };
    auto regel = [&](Planregel r) -> Regelergebnis & { return l[static_cast<std::size_t>(r)]; };
    auto befund = [&](Planregel r, int position, int turnier, bool verstoss, std::string text) {
        regel(r).befunde.push_back({position, turnier, verstoss, std::move(text)});
    };
    const Zeitplanrechnung e = berechneZeitplan(v);

    // Blöcke je Turnier in Zeitfolge; ohne Uhrzeit (Tag ohne Beginn) nicht prüfbar.
    struct Block {
        const Zeitplantag *tag;
        const Zeitplanposition *p;
        const Planzeit *z;
        long long start, ende;
    };
    std::map<int, std::vector<Block>> bloecke;
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            const Planzeit *z = e.zeit(p.id);
            if (z->ohneRunde || z->start.empty())
                continue;
            if (p.art != Positionsart::FreierBlock)
                bloecke[p.turnierId].push_back({&tag, &p, z, sek(z->start), sek(z->ende)});
            const long long soll = p.nichtVor.empty() ? -1 : sek(tag.tag + "T" + p.nichtVor);
            if (soll < 0)
                continue;
            ++regel(Planregel::FesteZeit).geprueft;
            if (const long long zuSpaet = sek(z->start) - soll; zuSpaet >= 60)
                befund(Planregel::FesteZeit, p.id, p.turnierId, false,
                       "eingetragen ist " + p.nichtVor + " Uhr, nach dem Plan beginnt der Block erst um " + uhr(z->start) + " Uhr ("
                           + std::to_string(zuSpaet / 60) + " min später)");
        }

    // Reihenfolge und Pausen: dieselbe Rechnung wie beim Ziehen.
    std::vector<int> hart;
    for (const Planverstoss &x : planverstoesse(v)) {
        hart.push_back(x.positionId);
        if (x.art == Planverstoss::Art::Reihenfolge)
            befund(Planregel::Reihenfolge, x.positionId, x.turnierId, true, "beginnt, bevor die Runde davor zu Ende ist");
        else
            befund(Planregel::Rundenpause, x.positionId, x.turnierId, true,
                   "davor nur " + std::to_string(x.istMinuten) + " von " + std::to_string(x.sollMinuten) + " Minuten Pflichtpause");
    }
    for (const Pausenwarnung &w : e.warnungen)
        if (std::find(hart.begin(), hart.end(), w.positionId) == hart.end())
            befund(Planregel::Rundenpause, w.positionId, findePosition(v.zeitplan, w.positionId)->turnierId, false,
                   "davor nur " + std::to_string(std::max(0, w.istMinuten)) + " von " + std::to_string(w.sollMinuten)
                       + " empfohlenen Minuten Pause");

    // Geteilt über Tage: braucht keine Uhrzeiten.
    for (const Turnier &t : v.turniere) {
        if (verbandDesTurniers(t) != Verband::DTV || altersgruppe(t.startgruppe) == Altersgruppe::Andere)
            continue;
        std::string erster, letzter;
        int position = 0; // erster Block des späteren Tages
        for (const Zeitplantag &tag : v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen) {
                if (p.art == Positionsart::FreierBlock || p.turnierId != t.id)
                    continue;
                if (erster.empty() || tag.tag < erster)
                    erster = tag.tag;
                if (tag.tag > letzter) {
                    letzter = tag.tag;
                    position = p.id;
                }
            }
        if (erster.empty())
            continue;
        ++regel(Planregel::Teilung).geprueft;
        if (erster != letzter)
            befund(Planregel::Teilung, position, t.id, true, "liegt an einem anderen Tag als die erste Runde");
    }

    for (const Turnier &t : v.turniere) {
        const auto it = bloecke.find(t.id);
        if (it == bloecke.end())
            continue;
        std::vector<Block> &b = it->second;
        std::stable_sort(b.begin(), b.end(), [](const Block &x, const Block &y) { return x.start < y.start; });
        const auto runden = planrunden(v, t);
        int belegt = 0;
        for (const Planrunde &r : runden)
            belegt += std::any_of(b.begin(), b.end(), [&](const Block &x) { return x.p->runde == r.kennung; });
        regel(Planregel::Reihenfolge).geprueft += std::max(0, belegt - 1);
        regel(Planregel::Rundenpause).geprueft += std::max(0, belegt - 1);

        // Umziehpause: In einer ungeteilten Runde steckt sie in der Dauer, in
        // einer aufgeteilten muss zwischen den Blöcken Platz sein.
        const int umziehen = zeitvorgabenDesTurniers(v, t).umziehpause;
        for (const Planrunde &r : runden) {
            if (umziehen <= 0)
                break;
            const Block *davor = nullptr;
            for (const Block &x : b) {
                if (x.p->runde != r.kennung || x.p->art == Positionsart::Siegerehrung)
                    continue;
                if (x.p->art == Positionsart::Runde) {
                    regel(Planregel::Umziehpause).geprueft += hatSektionswechsel(x.z->taenze);
                    continue;
                }
                if (davor && istLateintanz(davor->z->taenze.front()) != istLateintanz(x.z->taenze.front())) {
                    ++regel(Planregel::Umziehpause).geprueft;
                    if (const long long ist = x.start - davor->ende; ist < umziehen)
                        befund(Planregel::Umziehpause, x.p->id, t.id, false,
                               "zum Umziehen bleiben nur " + std::to_string(std::max(0LL, ist / 60)) + " von "
                                   + std::to_string(umziehen / 60) + " Minuten");
                }
                davor = &x;
            }
        }

        if (const std::string bis = endzeitDesTurniers(t); !bis.empty()) {
            const std::string finale = runden.empty() ? std::string() : runden.back().kennung;
            for (const Block &x : b) {
                if (x.p->art != Positionsart::Siegerehrung && x.p->runde != finale)
                    continue;
                ++regel(Planregel::Endzeit).geprueft;
                // „before 21:00“: Ende genau um 21:00 gilt als eingehalten.
                if (x.ende > sek(x.tag->tag + "T" + bis))
                    befund(Planregel::Endzeit, x.p->id, t.id, true, "endet um " + uhr(x.z->ende) + " Uhr, erlaubt ist bis " + bis + " Uhr");
            }
        }
        if (!t.uhrzeit.empty() && t.datum == b.front().tag->tag) {
            ++regel(Planregel::Ankuendigung).geprueft;
            if (const long long soll = sek(t.datum + "T" + t.uhrzeit); soll >= 0 && b.front().start < soll)
                befund(Planregel::Ankuendigung, b.front().p->id, t.id, false,
                       "beginnt um " + uhr(b.front().z->start) + " Uhr, angekündigt ist " + t.uhrzeit
                           + " Uhr; vorverlegen nur, wenn alle startbereit sind");
        }
        if (wdsfMeisterschaftOderCup(t))
            for (std::size_t i = 0; i < b.size(); ++i) {
                ++regel(Planregel::WdsfTag).geprueft;
                const bool neuerTag = i == 0 || b[i].tag->tag != b[i - 1].tag->tag;
                if (neuerTag && b[i].start < sek(b[i].tag->tag + "T09:00"))
                    befund(Planregel::WdsfTag, b[i].p->id, t.id, false, "beginnt um " + uhr(b[i].z->start) + " Uhr, empfohlen ist nicht vor 9 Uhr");
                if (!neuerTag && b[i].p->art != Positionsart::Siegerehrung && b[i].start - b[i - 1].ende > 4 * 3600)
                    befund(Planregel::WdsfTag, b[i].p->id, t.id, false,
                           "davor " + std::to_string((b[i].start - b[i - 1].ende) / 60) + " Minuten Pause, empfohlen sind höchstens 240");
            }
    }

    auto &gleich = regel(Planregel::Gleichzeitig);
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplantag &andere : v.zeitplan.tage)
            gleich.geprueft += tag.tag == andere.tag && tag.flaecheId < andere.flaecheId && !tag.positionen.empty() && !andere.positionen.empty();
    std::map<std::pair<int, int>, bool> genannt;
    for (const Planueberschneidung &u : pruefeUeberschneidungen(v)) {
        const int a = findePosition(v.zeitplan, u.positionA)->turnierId, b = findePosition(v.zeitplan, u.positionB)->turnierId;
        if (!genannt.emplace(std::minmax(a, b), true).second)
            continue; // je Turnierpaar einmal
        const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == b; });
        std::string wer;
        if (!u.starterIds.empty())
            wer = std::to_string(u.starterIds.size()) + (u.starterIds.size() == 1 ? " Paar" : " Paare");
        if (!u.wertungsrichterIds.empty())
            wer += (wer.empty() ? "" : " und ") + std::to_string(u.wertungsrichterIds.size()) + " Wertungsrichter";
        befund(Planregel::Gleichzeitig, u.positionA, a, false, "läuft gleichzeitig mit „" + t->titel + "“, beide brauchen " + wer);
    }
    return l;
}

} // namespace tz
