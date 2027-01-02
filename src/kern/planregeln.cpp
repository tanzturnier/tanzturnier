#include "planregeln.h"
#include "kern/satz.h"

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
           && (enthaelt(t.turnierform, " WM") || enthaelt(t.turnierform, "KM") || enthaelt(t.turnierform, "Cup"));
}

} // namespace

std::string endzeitDesTurniers(const Turnier &t)
{
    if (verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return {};
    switch (altersgruppe(t.startgruppe)) {
    case Altersgruppe::Kinder: return "21:00";
    case Altersgruppe::Junioren1: return "22:00";
    case Altersgruppe::Junioren2: return "23:00";
    default: return {};
    }
}

bool nichtSchachteln(const Turnier &t) { return verbandDesTurniers(t) == Verband::DTV && t.wettbewerbsart == "FormationJMC"; }

Befundzahl zaehleBefunde(const std::vector<Regelergebnis> &l)
{
    Befundzahl z;
    for (const Regelergebnis &r : l)
        for (const Planbefund &b : r.befunde)
            ++(b.verstoss ? z.verstoesse : z.hinweise);
    return z;
}

namespace {

std::vector<Regelergebnis> alleRegeln()
{
    return {
        {Planregel::Reihenfolge, satz("Reihenfolge der Runden"), "", 0, {}},
        {Planregel::Rundenpause, satz("Pause zwischen den Runden"), satz("WDSF Rules E.9.1; TSO F I 6.5.1.4 und 6.5.5"), 0, {}},
        {Planregel::Umziehpause,
         satz("Umziehpause zwischen Standard und Latein"),
         satz("Zeitvorgabe, für Amateure ohne Minutenangabe in den Regeln"),
         0,
         {}},
        {Planregel::Endzeit,
         satz("Finale und Siegerehrung der Kinder und Junioren rechtzeitig zu Ende"),
         "WDSF Rules E.9.2",
         0,
         {}},
        {Planregel::Teilung, satz("Kinder, Junioren und Jugend nicht geteilt"), "TSO C 17.2", 0, {}},
        {Planregel::Ankuendigung, satz("Beginn nicht vor der angekündigten Zeit"), "TSO C 17.1", 0, {}},
        {Planregel::FesteZeit, satz("Eingetragene Uhrzeiten eingehalten"), satz("„Nicht vor“ im Zeitplan"), 0, {}},
        {Planregel::WdsfTag,
         satz("Meisterschaften und Cups: nicht vor 9 Uhr, höchstens 4 Stunden zwischen zwei Runden"),
         "WDSF-Organisationshinweise",
         0,
         {}},
        {Planregel::Gleichzeitig, satz("Paare und Wertungsrichter nicht gleichzeitig auf zwei Flächen"), "", 0, {}},
        {Planregel::Schachtelung, satz("Formationsturniere JMC nicht mit anderen Turnieren geschachtelt"), "TSO I 16.2", 0, {}},
    };
}

class Planpruefung
{
public:
    explicit Planpruefung(const Veranstaltung &v) : m_v(v), m_l(alleRegeln()), m_zeiten(berechneZeitplan(v)) {}

    std::vector<Regelergebnis> pruefe()
    {
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                nimmBlock(tag, p);
        pruefeReihenfolge();
        for (const Turnier &t : m_v.turniere)
            if (verbandDesTurniers(t) == Verband::DTV && altersgruppe(t.startgruppe) != Altersgruppe::Andere)
                pruefeTeilung(t);
        for (const Turnier &t : m_v.turniere)
            if (const auto it = m_bloecke.find(t.id); it != m_bloecke.end())
                pruefeTurnier(t, it->second);
        for (const Turnier &t : m_v.turniere)
            if (nichtSchachteln(t))
                for (const Zeitplantag &tag : m_v.zeitplan.tage)
                    pruefeSchachtelung(t, tag);
        pruefeGleichzeitig();
        return std::move(m_l);
    }

private:
    struct Block {
        const Zeitplantag *tag;
        const Zeitplanposition *p;
        const Planzeit *z;
        long long start, ende;
    };
    using Bloecke = std::vector<Block>;

    Regelergebnis &regel(Planregel r) { return m_l[static_cast<std::size_t>(r)]; }
    void befund(Planregel r, int position, int turnier, bool verstoss, std::string text)
    {
        regel(r).befunde.push_back({position, turnier, verstoss, std::move(text)});
    }

    // Sammelt die Blöcke je Turnier; ohne Uhrzeit (Tag ohne Beginn) nicht prüfbar.
    void nimmBlock(const Zeitplantag &tag, const Zeitplanposition &p)
    {
        const Planzeit *z = m_zeiten.zeit(p.id);
        if (z->ohneRunde || z->start.empty())
            return;
        if (p.art != Positionsart::FreierBlock)
            m_bloecke[p.turnierId].push_back({&tag, &p, z, sek(z->start), sek(z->ende)});
        const long long soll = p.nichtVor.empty() ? -1 : sek(tag.tag + "T" + p.nichtVor);
        if (soll < 0)
            return;
        ++regel(Planregel::FesteZeit).geprueft;
        if (const long long zuSpaet = sek(z->start) - soll; zuSpaet >= 60)
            befund(Planregel::FesteZeit, p.id, p.turnierId, false,
                   satz("eingetragen ist %1 Uhr, nach dem Plan beginnt der Block erst um %2 Uhr (%3 min später)", p.nichtVor,
                        uhr(z->start), zuSpaet / 60));
    }

    // Reihenfolge und Pausen: dieselbe Rechnung wie beim Ziehen.
    void pruefeReihenfolge()
    {
        std::vector<int> hart;
        for (const Planverstoss &x : planverstoesse(m_v)) {
            hart.push_back(x.positionId);
            if (x.art == Planverstoss::Art::Reihenfolge)
                befund(Planregel::Reihenfolge, x.positionId, x.turnierId, true, satz("beginnt, bevor die Runde davor zu Ende ist"));
            else
                befund(Planregel::Rundenpause, x.positionId, x.turnierId, true,
                       satz("davor nur %1 von %2 Minuten Pflichtpause", x.istMinuten, x.sollMinuten));
        }
        for (const Pausenwarnung &w : m_zeiten.warnungen)
            if (std::find(hart.begin(), hart.end(), w.positionId) == hart.end())
                befund(Planregel::Rundenpause, w.positionId, findePosition(m_v.zeitplan, w.positionId)->turnierId, false,
                       satz("davor nur %1 von %2 empfohlenen Minuten Pause", std::max(0, w.istMinuten), w.sollMinuten));
    }

    // Geteilt über Tage: braucht keine Uhrzeiten.
    void pruefeTeilung(const Turnier &t)
    {
        std::string erster, letzter;
        int position = 0; // erster Block des späteren Tages
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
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
            return;
        ++regel(Planregel::Teilung).geprueft;
        if (erster != letzter)
            befund(Planregel::Teilung, position, t.id, true, satz("liegt an einem anderen Tag als die erste Runde"));
    }

    void pruefeTurnier(const Turnier &t, Bloecke &b)
    {
        std::stable_sort(b.begin(), b.end(), [](const Block &x, const Block &y) { return x.start < y.start; });
        const auto runden = planrunden(m_v, t);
        int belegt = 0;
        for (const Planrunde &r : runden)
            belegt += std::any_of(b.begin(), b.end(), [&](const Block &x) { return x.p->runde == r.kennung; });
        regel(Planregel::Reihenfolge).geprueft += std::max(0, belegt - 1);
        regel(Planregel::Rundenpause).geprueft += std::max(0, belegt - 1);

        if (const int umziehen = zeitvorgabenDesTurniers(m_v, t).umziehpause; umziehen > 0)
            for (const Planrunde &r : runden)
                pruefeUmziehpause(t, b, r.kennung, umziehen);
        if (const std::string bis = endzeitDesTurniers(t); !bis.empty())
            pruefeEndzeit(t, b, runden.empty() ? std::string() : runden.back().kennung, bis);
        if (!t.uhrzeit.empty() && t.datum == b.front().tag->tag)
            pruefeAnkuendigung(t, b.front());
        if (wdsfMeisterschaftOderCup(t))
            pruefeWdsfTag(t, b);
    }

    // Umziehpause: In einer ungeteilten Runde steckt sie in der Dauer, in
    // einer aufgeteilten muss zwischen den Blöcken Platz sein.
    void pruefeUmziehpause(const Turnier &t, const Bloecke &b, const std::string &runde, int umziehen)
    {
        const Block *davor = nullptr;
        for (const Block &x : b) {
            if (x.p->runde != runde || x.p->art == Positionsart::Siegerehrung)
                continue;
            if (x.p->art == Positionsart::Runde) {
                regel(Planregel::Umziehpause).geprueft += hatSektionswechsel(x.z->taenze);
                continue;
            }
            if (davor && istLateintanz(davor->z->taenze.front()) != istLateintanz(x.z->taenze.front())) {
                ++regel(Planregel::Umziehpause).geprueft;
                if (const long long ist = x.start - davor->ende; ist < umziehen)
                    befund(Planregel::Umziehpause, x.p->id, t.id, false,
                           satz("zum Umziehen bleiben nur %1 von %2 Minuten", std::max(0LL, ist / 60), umziehen / 60));
            }
            davor = &x;
        }
    }

    void pruefeEndzeit(const Turnier &t, const Bloecke &b, const std::string &finale, const std::string &bis)
    {
        for (const Block &x : b) {
            if (x.p->art != Positionsart::Siegerehrung && x.p->runde != finale)
                continue;
            ++regel(Planregel::Endzeit).geprueft;
            // „before 21:00“: Ende genau um 21:00 gilt als eingehalten.
            if (x.ende > sek(x.tag->tag + "T" + bis))
                befund(Planregel::Endzeit, x.p->id, t.id, true,
                       satz("endet um %1 Uhr, erlaubt ist bis %2 Uhr", uhr(x.z->ende), bis));
        }
    }

    void pruefeAnkuendigung(const Turnier &t, const Block &erster)
    {
        ++regel(Planregel::Ankuendigung).geprueft;
        if (const long long soll = sek(t.datum + "T" + t.uhrzeit); soll >= 0 && erster.start < soll)
            befund(Planregel::Ankuendigung, erster.p->id, t.id, false,
                   satz("beginnt um %1 Uhr, angekündigt ist %2 Uhr; vorverlegen nur, wenn alle startbereit sind",
                        uhr(erster.z->start), t.uhrzeit));
    }

    void pruefeWdsfTag(const Turnier &t, const Bloecke &b)
    {
        for (std::size_t i = 0; i < b.size(); ++i) {
            ++regel(Planregel::WdsfTag).geprueft;
            const bool neuerTag = i == 0 || b[i].tag->tag != b[i - 1].tag->tag;
            if (neuerTag && b[i].start < sek(b[i].tag->tag + "T09:00"))
                befund(Planregel::WdsfTag, b[i].p->id, t.id, false,
                       satz("beginnt um %1 Uhr, empfohlen ist nicht vor 9 Uhr", uhr(b[i].z->start)));
            if (!neuerTag && b[i].p->art != Positionsart::Siegerehrung && b[i].start - b[i - 1].ende > 4 * 3600)
                befund(Planregel::WdsfTag, b[i].p->id, t.id, false,
                       satz("davor %1 Minuten Pause, empfohlen sind höchstens 240", (b[i].start - b[i - 1].ende) / 60));
        }
    }

    const Turnier *turnier(int id) const
    {
        const auto x = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &y) { return y.id == id; });
        return x == m_v.turniere.end() ? nullptr : &*x;
    }

    // Ein Hinweis je Turnier und Fläche: Eine Ausnahme kann genehmigt sein. Siegerehrungen und freie Blöcke zählen nicht.
    void pruefeSchachtelung(const Turnier &t, const Zeitplantag &tag)
    {
        const Zeitplanposition *fremd = nullptr;
        bool begonnen = false, mehrere = false, gemeldet = false;
        for (const Zeitplanposition &p : tag.positionen) {
            if (p.art == Positionsart::FreierBlock || p.art == Positionsart::Siegerehrung || m_zeiten.zeit(p.id)->ohneRunde)
                continue;
            if (p.turnierId != t.id) {
                if (begonnen && !fremd)
                    fremd = &p;
                continue;
            }
            mehrere = mehrere || begonnen;
            begonnen = true;
            const Turnier *x = fremd && !gemeldet ? turnier(fremd->turnierId) : nullptr;
            if (!x)
                continue;
            gemeldet = true;
            befund(Planregel::Schachtelung, p.id, t.id, false,
                   satz("zwischen den Runden tanzt „%1“; Ausnahmen entscheidet der Gebietsbeauftragte, bei Bundesligaturnieren der DTV-Beauftragte JMC",
                        x->titel));
        }
        regel(Planregel::Schachtelung).geprueft += mehrere;
    }

    static std::string werBeideBraucht(const Planueberschneidung &u)
    {
        const std::string paare = u.starterIds.size() == 1 ? satz("%1 Paar", 1) : satz("%1 Paare", u.starterIds.size());
        const std::string richter = satz("%1 Wertungsrichter", u.wertungsrichterIds.size());
        if (u.wertungsrichterIds.empty())
            return u.starterIds.empty() ? std::string() : paare;
        return u.starterIds.empty() ? richter : satz("%1 und %2", paare, richter);
    }

    void pruefeGleichzeitig()
    {
        auto &gleich = regel(Planregel::Gleichzeitig);
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
            for (const Zeitplantag &andere : m_v.zeitplan.tage)
                gleich.geprueft += tag.tag == andere.tag && tag.flaecheId < andere.flaecheId && !tag.positionen.empty() && !andere.positionen.empty();
        std::map<std::pair<int, int>, bool> genannt;
        for (const Planueberschneidung &u : pruefeUeberschneidungen(m_v)) {
            const int a = findePosition(m_v.zeitplan, u.positionA)->turnierId, b = findePosition(m_v.zeitplan, u.positionB)->turnierId;
            if (genannt.emplace(std::minmax(a, b), true).second) // je Turnierpaar einmal
                befund(Planregel::Gleichzeitig, u.positionA, a, false,
                       satz("läuft gleichzeitig mit „%1“, beide brauchen %2", turnier(b)->titel, werBeideBraucht(u)));
        }
    }

    const Veranstaltung &m_v;
    std::vector<Regelergebnis> m_l;
    const Zeitplanrechnung m_zeiten;
    std::map<int, Bloecke> m_bloecke; // je Turnier, ab pruefeTurnier in Zeitfolge
};

} // namespace

std::vector<Regelergebnis> pruefePlanregeln(const Veranstaltung &v)
{
    return Planpruefung(v).pruefe();
}

} // namespace tz
