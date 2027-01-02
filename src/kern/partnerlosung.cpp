#include "kern/partnerlosung.h"
#include "kern/satz.h"

#include "kern/ablaufdefinition.h"
#include "kern/auslosung.h"
#include "kern/engine.h"
#include "kern/regelwerk.h"
#include "kern/verfahren.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <set>

namespace tz {
namespace {

const std::string &partnerart(const Turnier &t, const Regelwerk &regeln)
{
    static const std::string leer;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    return b.art ? b.art->partner : leer;
}

using Plan = std::vector<std::vector<Partnerzuteilung>>; // je Tanz, Startnummer = größere Seite

// Vor- und Zwischenrunde: die größere Seite der Reihe nach gegen die kleinere, die je Tanz um einen Platz weiterrückt.
// So trifft niemand in zwei Tänzen denselben, solange die kleinere Seite mindestens so viele hat, wie es Tänze gibt.
Plan rundenplan(const std::vector<int> &viele, const std::vector<int> &wenige, int taenze, int jeGruppe)
{
    const int m = static_cast<int>(wenige.size()), n = static_cast<int>(viele.size());
    Plan plan;
    for (int d = 0; d < taenze; ++d) {
        std::vector<Partnerzuteilung> l;
        for (int k = 0; k < n; ++k) // die ersten m sind der erste Durchgang der kleineren Seite
            l.push_back({viele[static_cast<std::size_t>(k)], wenige[static_cast<std::size_t>((k + d) % m)], 0, k < m});
        const int je = std::max(1, std::min(jeGruppe, m)); // niemand zweimal in derselben Gruppe
        int gruppe = 0, darin = je;
        for (int k = 0; k < n; ++k) {
            if (darin == je || k % m == 0) {
                ++gruppe;
                darin = 0;
            }
            ++darin;
            l[static_cast<std::size_t>(k)].gruppe = gruppe;
        }
        plan.push_back(std::move(l));
    }
    return plan;
}

// Finale: jeder mit jedem, je Durchgang alle gleichzeitig; bei ungleicher Zahl setzt die größere Seite aus.
Plan finalplan(const std::vector<int> &viele, const std::vector<int> &wenige, int taenze)
{
    std::vector<Partnerzuteilung> l;
    const std::size_t n = viele.size();
    for (std::size_t k = 0; k < n; ++k)
        for (std::size_t i = 0; i < wenige.size(); ++i)
            l.push_back({viele[(i + k) % n], wenige[i], static_cast<int>(k) + 1, true});
    return Plan(static_cast<std::size_t>(taenze), l);
}

// Wer schon zusammen getanzt hat: (größere Seite, kleinere Seite).
using Paarungen = std::set<std::pair<int, int>>;

int wiederholungen(const Plan &plan, const Paarungen &frueher)
{
    int n = 0;
    for (const auto &tanz : plan)
        for (const Partnerzuteilung &p : tanz)
            n += static_cast<int>(frueher.count({p.startnummer, p.partner}));
    return n;
}

void mische(std::vector<int> &l, Zufall &z)
{
    for (std::size_t i = l.size(); i > 1; --i)
        std::swap(l[i - 1], l[z.unter(i)]);
}

// Tauscht in der gelosten Reihenfolge der kleineren Seite, bis sich möglichst kein Partner einer früheren Runde
// wiederholt; hilft das nicht, wird neu gemischt. Alles aus demselben Zufall: gleicher Startwert, gleiche Losung.
void meideFruehere(std::vector<int> &viele, std::vector<int> &wenige, int taenze, const Paarungen &frueher, Zufall &z)
{
    std::vector<int> x = viele, y = wenige;
    const auto kosten = [&] { return wiederholungen(rundenplan(x, y, taenze, 1), frueher); };
    int bestes = kosten();
    for (int versuch = 0; versuch < 30 && bestes > 0; ++versuch) {
        int k = kosten();
        for (bool besser = true; besser && k > 0;) {
            besser = false;
            for (std::size_t i = 0; i < y.size() && k > 0; ++i)
                for (std::size_t j = i + 1; j < y.size() && k > 0; ++j) {
                    std::swap(y[i], y[j]);
                    if (const int neu = kosten(); neu < k) {
                        k = neu;
                        besser = true;
                    } else {
                        std::swap(y[i], y[j]);
                    }
                }
        }
        if (k < bestes) {
            bestes = k;
            viele = x;
            wenige = y;
        }
        mische(x, z);
        mische(y, z);
    }
}

Plan umgedreht(Plan plan)
{
    for (auto &tanz : plan)
        for (Partnerzuteilung &p : tanz)
            std::swap(p.startnummer, p.partner);
    return plan;
}

// Runde der anderen Seite, die mit Runde `ri` zusammen getanzt wird; -1 = noch keine. `nurPartner`: Drüben steht schon
// das Finale, hier noch nicht (viel weniger Starter); dann tanzen die Finalisten nur als Partner mit.
int gegenrunde(const Turnier &t, const Turnier &p, int ri, bool *nurPartner = nullptr)
{
    if (nurPartner)
        *nurPartner = false;
    const Runde &a = t.runden[static_cast<std::size_t>(ri)];
    const int n = static_cast<int>(p.runden.size());
    if (istPlatzierungsrunde(a)) {
        for (int i = 0; i < n; ++i) // Kleines Finale zu Kleinem Finale
            if (istPlatzierungsrunde(p.runden[static_cast<std::size_t>(i)]) && p.runden[static_cast<std::size_t>(i)].phase == a.phase)
                return i;
        return n > 0 && istPlatzierungsrunde(p.runden.back()) ? n - 1 : -1;
    }
    if (ri < n && !istPlatzierungsrunde(p.runden[static_cast<std::size_t>(ri)]))
        return ri;
    if (n == 0 || !istPlatzierungsrunde(p.runden.back()))
        return -1;
    if (nurPartner)
        *nurPartner = true;
    return n - 1;
}

// Gruppen eines Turniers: Wer im gewerteten Durchgang in welcher Gruppe tanzt.
void setzeGruppen(Runde &r, const Plan &plan, std::uint64_t startwert, const std::string &zeitpunkt)
{
    r.partner = plan;
    if (istPlatzierungsrunde(r))
        return; // im Finale tanzen alle
    std::vector<std::vector<std::vector<int>>> jeTanz;
    for (const auto &tanz : plan) {
        std::vector<std::vector<int>> gruppen;
        for (const Partnerzuteilung &p : tanz) {
            if (!p.gewertet)
                continue;
            if (gruppen.size() < static_cast<std::size_t>(p.gruppe))
                gruppen.resize(static_cast<std::size_t>(p.gruppe));
            gruppen[static_cast<std::size_t>(p.gruppe) - 1].push_back(p.startnummer);
        }
        std::erase_if(gruppen, [](const auto &g) { return g.empty(); });
        jeTanz.push_back(std::move(gruppen));
    }
    r.auslosung = {};
    r.auslosung.gruppen = std::move(jeTanz);
    sortiereGruppen(r.auslosung.gruppen);
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    r.auslosung.startwert = static_cast<int>(startwert % 1000000);
    r.auslosung.zeitpunkt = zeitpunkt;
}

} // namespace

bool mitPartnerlosung(const Turnier &t, const Regelwerk &regeln) { return !partnerart(t, regeln).empty(); }

int partnerturnier(const Veranstaltung &v, int ti, const Regelwerk &regeln)
{
    if (ti < 0 || ti >= static_cast<int>(v.turniere.size()))
        return -1;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    const std::string &art = partnerart(t, regeln);
    for (std::size_t i = 0; i < v.turniere.size() && !art.empty(); ++i) {
        const Turnier &x = v.turniere[i];
        if (static_cast<int>(i) != ti && x.wettbewerbsart == art && x.startgruppe == t.startgruppe && x.startklasse == t.startklasse && x.turnierform == t.turnierform)
            return static_cast<int>(i);
    }
    return -1;
}

std::string partnerlosungHindernis(const Veranstaltung &v, int ti, int ri, const Regelwerk &regeln)
{
    const int pi = partnerturnier(v, ti, regeln);
    if (pi < 0)
        return ti >= 0 && ti < static_cast<int>(v.turniere.size())
                   ? satz("Das Turnier der Partner fehlt: Wettbewerbsart „%1“ mit derselben Startgruppe, Klasse und Form anlegen.", partnerart(v.turniere[static_cast<std::size_t>(ti)], regeln))
                   : satz("Das Turnier fehlt.");
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)], &p = v.turniere[static_cast<std::size_t>(pi)];
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return satz("Die Runde gibt es nicht.");
    const int gi = gegenrunde(t, p, ri);
    if (gi < 0)
        return satz("Das Turnier der Partner ist noch nicht so weit. Dort zuerst bis zu dieser Runde gehen.");
    const Runde &a = t.runden[static_cast<std::size_t>(ri)], &b = p.runden[static_cast<std::size_t>(gi)];
    if (antretendePaare(a).empty() || antretendePaare(b).empty())
        return satz("Auf einer Seite tritt niemand an.");
    if (effektiveTaenze(t, a).size() != effektiveTaenze(p, b).size())
        return satz("Beide Runden brauchen dieselben Tänze.");
    return {};
}

bool partnerrundeGewertet(const Veranstaltung &v, int ti, int ri, const Regelwerk &regeln)
{
    if (ti < 0 || ti >= static_cast<int>(v.turniere.size()))
        return false;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    if (erfassteWertungen(t.runden[static_cast<std::size_t>(ri)]) > 0)
        return true;
    const int pi = partnerturnier(v, ti, regeln);
    if (pi < 0)
        return false;
    const Turnier &p = v.turniere[static_cast<std::size_t>(pi)];
    bool nurPartner = false; // dort bleibt die Runde, wie sie ist
    const int gi = gegenrunde(t, p, ri, &nurPartner);
    return gi >= 0 && !nurPartner && erfassteWertungen(p.runden[static_cast<std::size_t>(gi)]) > 0;
}

// Paarungen der Runden vor `bis`, immer als (größere Seite, kleinere Seite)
static void sammlePaarungen(Paarungen &frueher, const Turnier &u, int bis, bool groesser)
{
    for (int i = 0; i < bis; ++i)
        for (const auto &tanz : u.runden[static_cast<std::size_t>(i)].partner)
            for (const Partnerzuteilung &q : tanz)
                frueher.insert(groesser ? std::pair{q.startnummer, q.partner} : std::pair{q.partner, q.startnummer});
}

std::string losePartner(Veranstaltung &v, int ti, int ri, int jeGruppe, std::uint64_t startwert, const std::string &zeitpunkt, const Regelwerk &regeln)
{
    if (std::string h = partnerlosungHindernis(v, ti, ri, regeln); !h.empty())
        return h;
    Turnier &t = v.turniere[static_cast<std::size_t>(ti)];
    Turnier &p = v.turniere[static_cast<std::size_t>(partnerturnier(v, ti, regeln))];
    bool nurPartner = false;
    const int gi = gegenrunde(t, p, ri, &nurPartner);
    Runde &a = t.runden[static_cast<std::size_t>(ri)], &b = p.runden[static_cast<std::size_t>(gi)];
    std::vector<int> x = antretendePaare(a), y = antretendePaare(b);
    const bool aIstGroesser = x.size() >= y.size();
    if (!aIstGroesser)
        std::swap(x, y);
    const int taenze = static_cast<int>(effektiveTaenze(t, a).size());
    Zufall z(startwert);
    std::sort(x.begin(), x.end());
    std::sort(y.begin(), y.end());
    mische(x, z);
    mische(y, z);
    if (!istPlatzierungsrunde(a)) { // im Finale tanzt ohnehin jeder mit jedem
        Paarungen frueher;
        sammlePaarungen(frueher, t, ri, aIstGroesser);
        sammlePaarungen(frueher, p, gi, !aIstGroesser); // die andere Seite kann eine Runde mehr haben
        meideFruehere(x, y, taenze, frueher, z);
    }
    Plan plan = istPlatzierungsrunde(a) ? finalplan(x, y, taenze) : rundenplan(x, y, taenze, jeGruppe);
    const Plan wenige = umgedreht(plan);
    for (auto &tanz : plan) // auf der größeren Seite tanzt jeder einmal je Tanz, das zählt immer
        for (Partnerzuteilung &z1 : tanz)
            z1.gewertet = true;
    setzeGruppen(a, aIstGroesser ? plan : wenige, startwert, zeitpunkt);
    if (!nurPartner)
        setzeGruppen(b, aIstGroesser ? wenige : plan, startwert, zeitpunkt);
    return {};
}

bool partnerlosungPasst(const Veranstaltung &v, int ti, int ri, const Regelwerk &regeln)
{
    if (!partnerlosungHindernis(v, ti, ri, regeln).empty())
        return false;
    const Turnier &t = v.turniere[static_cast<std::size_t>(ti)], &p = v.turniere[static_cast<std::size_t>(partnerturnier(v, ti, regeln))];
    const Runde &a = t.runden[static_cast<std::size_t>(ri)], &b = p.runden[static_cast<std::size_t>(gegenrunde(t, p, ri))];
    std::set<int> eigene, andere;
    if (a.partner.size() != effektiveTaenze(t, a).size())
        return false;
    for (const Partnerzuteilung &x : a.partner.front()) {
        eigene.insert(x.startnummer);
        andere.insert(x.partner);
    }
    const std::vector<int> x = antretendePaare(a), y = antretendePaare(b);
    return eigene == std::set<int>(x.begin(), x.end()) && andere == std::set<int>(y.begin(), y.end());
}

} // namespace tz
