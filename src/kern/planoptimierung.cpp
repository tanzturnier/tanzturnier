#include "planoptimierung.h"
#include "kern/satz.h"

#include "kern/planregeln.h"
#include "kern/regelfassung.h"
#include "kern/uebersicht.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <set>

namespace tz {

namespace {

using Sek = long long;
constexpr Sek kNie = std::numeric_limits<Sek>::max() / 4;

Sek sek(const std::string &iso)
{
    long long s = 0;
    return zeitpunktInSekunden(iso, &s) ? s : -1;
}

// Pausen, die nur der Abstand zwischen Runden sind.
bool istFueller(const Zeitplanposition &p)
{
    return p.art == Positionsart::FreierBlock && p.nichtVor.empty() && (p.titel == "Pause" || p.titel == "Umziehpause");
}

// Was zusammenbleibt: eine Runde, die Tänze einer Sektion, ein freier Block.
struct Auftrag {
    std::vector<int> ids;
    std::size_t flaeche = 0;     // Index in `Aufgabe::tage`
    int turnierId = 0;
    std::pair<int, int> rang{-1, 0}; // Runde und Tanz, für die Reihenfolge im Turnier
    bool runde = false;          // sonst Siegerehrung oder freier Block
    Sek dauer = 0;
    Sek eigen = 0;               // davon bis zum Ende des Turnierteils (ohne angehängte freie Blöcke)
    Sek ehrung = 0;              // Siegerehrung direkt nach dem Finale
    Sek fest = -1;               // eingetragene Uhrzeit
    Sek frei = 0;                // frühester Beginn (Ankündigung)
    Sek bis = kNie;              // Schutzzeit
    int davor = -1;              // Auftrag desselben Turniers davor
    Sek abstand = 0;             // zu `davor`
    bool umziehen = false;       // der Abstand ist eine Umziehpause
    bool hoechstens4h = false;
    Sek block = 0;               // Runde eines Turniers, das nicht geschachtelt wird: Dauer ab hier bis zu seiner letzten Runde
    Sek alt = 0;                 // bisheriger Beginn
};
struct Lauf {
    std::vector<Sek> start;
    std::vector<std::vector<int>> folge; // je Fläche
    double kosten = 0;
    Sek leer = 0, zuSpaet = 0;
};
struct Aufgabe {
    std::vector<const Zeitplantag *> tage;
    std::vector<Sek> beginn;
    std::vector<Auftrag> auftraege;
    // Turnierpaare: Abstand zwischen ihren Blöcken in Sekunden, -1 = dürfen gleichzeitig laufen.
    std::map<std::pair<int, int>, Sek> paare;
    Sek paar(int a, int b) const
    {
        const auto it = paare.find(std::minmax(a, b));
        return it == paare.end() ? -1 : it->second;
    }
};

void bewerte(const Aufgabe &a, Lauf &l)
{
    l.leer = l.zuSpaet = 0;
    double harte = 0, laenge = 0, weiche = 0;
    for (std::size_t f = 0; f < l.folge.size(); ++f) {
        Sek uhr = a.beginn[f];
        for (int i : l.folge[f]) {
            const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
            const Sek s = l.start[static_cast<std::size_t>(i)];
            l.leer += std::max<Sek>(0, s - uhr);
            uhr = std::max(uhr, s + x.dauer);
            if (x.fest >= 0)
                l.zuSpaet += std::max<Sek>(0, s - x.fest);
            harte += static_cast<double>(std::max<Sek>(0, s + x.eigen + x.ehrung - x.bis));
            if (x.davor >= 0) {
                const Sek pause = s - (l.start[static_cast<std::size_t>(x.davor)] + a.auftraege[static_cast<std::size_t>(x.davor)].eigen);
                laenge += static_cast<double>(std::max<Sek>(0, pause - x.abstand)); // Wartezeit der Paare
                if (x.hoechstens4h && x.runde && pause > 4 * 3600)
                    weiche += static_cast<double>(pause - 4 * 3600);
            }
        }
    }
    // Schutzzeit vor fester Uhrzeit vor Leerlauf; Wartezeit entscheidet bei Gleichstand.
    l.kosten = harte * 1e4 + static_cast<double>(l.zuSpaet) * 1e2 + weiche + static_cast<double>(l.leer) + laenge * 0.02;
}

// Baut den Tag der Reihe nach auf. `wunsch` je Auftrag (Sekunden): Wer kleiner
// ist, kommt bei gleicher Wartezeit zuerst dran.
class Tagesbau
{
public:
    Tagesbau(const Aufgabe &a, const std::vector<double> &wunsch, Lauf &l)
        : m_a(a), m_wunsch(wunsch), m_l(l), m_uhr(a.beginn), m_gebunden(a.tage.size(), 0), m_offen(a.tage.size())
    {
        l.start.assign(a.auftraege.size(), -1);
        l.folge.assign(a.tage.size(), {});
        for (std::size_t i = 0; i < a.auftraege.size(); ++i)
            m_offen[a.auftraege[i].flaeche].push_back(static_cast<int>(i));
    }

    bool baue()
    {
        for (std::size_t fertig = 0; fertig < m_a.auftraege.size(); ++fertig) {
            const Wahl w = waehle();
            if (w.auftrag < 0)
                return false;
            uebernimm(w);
        }
        return true;
    }

private:
    struct Wahl {
        int auftrag = -1;
        Sek start = 0;
        double wert = 0;
    };

    const Auftrag &auftrag(int i) const { return m_a.auftraege[static_cast<std::size_t>(i)]; }
    Sek start(int i) const { return m_l.start[static_cast<std::size_t>(i)]; }

    Sek frueheste(int i) const // -1: Vorgänger fehlt noch
    {
        const Auftrag &x = auftrag(i);
        Sek s = std::max({m_uhr[x.flaeche], x.frei, x.fest});
        if (x.davor >= 0) {
            const Sek d = start(x.davor);
            if (d < 0)
                return -1;
            s = std::max(s, d + auftrag(x.davor).eigen + x.abstand);
        }
        if (x.turnierId != 0 && x.runde)
            while (weicheAus(x, s)) { }
        // Gewartet wird bis zur vollen Minute.
        return s > m_uhr[x.flaeche] && s != x.fest ? (s + 59) / 60 * 60 : s;
    }

    // Verschiebt `s` hinter Runden anderer Turniere, die nicht gleichzeitig laufen dürfen.
    bool weicheAus(const Auftrag &x, Sek &s) const
    {
        bool weiter = false;
        for (const auto &folge : m_l.folge)
            for (auto it = folge.rbegin(); it != folge.rend(); ++it) {
                const Auftrag &y = auftrag(*it);
                if (y.turnierId == 0 || y.turnierId == x.turnierId || !y.runde)
                    continue;
                const Sek abstand = m_a.paar(x.turnierId, y.turnierId);
                const Sek ys = start(*it);
                if (abstand >= 0 && s < ys + y.eigen + abstand && ys < s + x.eigen + abstand) {
                    s = ys + y.eigen + abstand;
                    weiter = true;
                }
            }
        return weiter;
    }

    // Die Fläche, die als Nächste frei ist und etwas tun kann.
    Wahl waehle() const
    {
        std::vector<std::size_t> flaechen(m_a.tage.size());
        for (std::size_t f = 0; f < flaechen.size(); ++f)
            flaechen[f] = f;
        std::stable_sort(flaechen.begin(), flaechen.end(), [&](std::size_t x, std::size_t y) { return m_uhr[x] < m_uhr[y]; });
        for (std::size_t f : flaechen)
            if (const Wahl w = waehleAuf(f); w.auftrag >= 0)
                return w;
        return {};
    }

    // Nächste feste Uhrzeit der Fläche, davor muss alles andere fertig sein.
    int naechsterFester(std::size_t f) const
    {
        int fest = -1;
        for (int i : m_offen[f])
            if (const Auftrag &x = auftrag(i); x.fest >= 0 && (fest < 0 || x.fest < auftrag(fest).fest))
                fest = i;
        return fest;
    }

    Wahl waehleAuf(std::size_t f) const
    {
        const int fest = naechsterFester(f);
        const Sek grenze = fest < 0 ? kNie : auftrag(fest).fest;
        Wahl wahl, ersatz;
        for (int i : m_offen[f]) {
            const Auftrag &x = auftrag(i);
            const bool fremd = m_gebunden[f] != 0 && x.runde && x.turnierId != m_gebunden[f];
            const Sek s = fremd ? -1 : frueheste(i);
            if (s < 0)
                continue;
            const double wert = static_cast<double>(s - m_uhr[f]) + m_wunsch[static_cast<std::size_t>(i)];
            const bool eigene = fest >= 0 && auftrag(fest).turnierId == x.turnierId;
            const bool passt = i == fest || s + (eigene ? x.dauer : std::max(x.dauer, x.block)) <= grenze;
            // Fällig: die feste Uhrzeit geht allem vor.
            if (i == fest && m_uhr[f] >= grenze)
                return {i, s, wert};
            if (passt && (wahl.auftrag < 0 || wert < wahl.wert))
                wahl = {i, s, wert};
            if (ersatz.auftrag < 0 || wert < ersatz.wert)
                ersatz = {i, s, wert};
        }
        return wahl.auftrag < 0 ? ersatz : wahl;
    }

    void uebernimm(const Wahl &w)
    {
        const Auftrag &x = auftrag(w.auftrag);
        const std::size_t f = x.flaeche;
        m_l.start[static_cast<std::size_t>(w.auftrag)] = w.start;
        m_uhr[f] = w.start + x.dauer;
        m_l.folge[f].push_back(w.auftrag);
        std::erase(m_offen[f], w.auftrag);
        if (x.block > 0)
            m_gebunden[f] = std::any_of(m_offen[f].begin(), m_offen[f].end(), [&](int i) {
                                const Auftrag &y = auftrag(i);
                                return y.runde && y.turnierId == x.turnierId;
                            }) ? x.turnierId : 0;
    }

    const Aufgabe &m_a;
    const std::vector<double> &m_wunsch;
    Lauf &m_l;
    std::vector<Sek> m_uhr;
    std::vector<int> m_gebunden; // Turnier, das die Fläche bis zu seiner letzten Runde behält
    std::vector<std::vector<int>> m_offen;
};

bool baue(const Aufgabe &a, const std::vector<double> &wunsch, Lauf &l)
{
    if (!Tagesbau(a, wunsch, l).baue())
        return false;
    bewerte(a, l);
    return true;
}

bool lateinisch(const Turnier &t) { return !t.taenze.empty() && std::all_of(t.taenze.begin(), t.taenze.end(), istLateintanz); }
bool standard(const Turnier &t) { return !t.taenze.empty() && std::none_of(t.taenze.begin(), t.taenze.end(), istLateintanz); }

std::set<int> gemeldeteStarter(const Turnier &t)
{
    std::set<int> s;
    for (const Meldung &m : t.meldungen)
        if (m.status != Meldestatus::Abgemeldet)
            s.insert(m.starterId);
    return s;
}

class Aufgabenstellung
{
public:
    Aufgabenstellung(const Veranstaltung &v, const std::string &tag, const Zeitplanrechnung &e) : m_v(v), m_tag(tag), m_e(e)
    {
        for (const Turnier &t : m_v.turniere) {
            m_turniere[t.id] = &t;
            int n = 0;
            for (const Planrunde &r : planrunden(m_v, t))
                m_rang[t.id][r.kennung] = n++;
        }
    }

    Aufgabe stelleAuf()
    {
        for (const Zeitplantag &z : m_v.zeitplan.tage)
            if (z.tag == m_tag && !z.positionen.empty())
                nimmAuf(z);
        for (std::size_t i = 0; i < m_a.auftraege.size(); ++i)
            if (m_a.auftraege[i].turnierId != 0)
                m_je[m_a.auftraege[i].turnierId].push_back(static_cast<int>(i));
        for (auto &[id, l] : m_je)
            ordne(id, l);
        for (const auto &[id, l] : m_je)
            if (nichtSchachteln(*m_turniere[id]))
                halteZusammen(id, l);
        for (auto i = m_je.begin(); i != m_je.end(); ++i)
            for (auto k = std::next(i); k != m_je.end(); ++k)
                trenne(*i, *k);
        return std::move(m_a);
    }

private:
    using Turnierauftraege = std::map<int, std::vector<int>>;

    Auftrag &auftrag(int i) { return m_a.auftraege[static_cast<std::size_t>(i)]; }

    void nimmAuf(const Zeitplantag &z)
    {
        m_a.tage.push_back(&z);
        m_a.beginn.push_back(sek(z.tag + "T" + z.beginn));
        const std::size_t erster = m_a.auftraege.size();
        const Zeitplanposition *vorige = nullptr; // Tanzblock direkt davor
        for (const Zeitplanposition &p : z.positionen) {
            if (istFueller(p))
                continue; // zwischen Tänzen derselben Sektion braucht es keine Pause
            const Planzeit &pz = *m_e.zeit(p.id);
            const Sek fest = p.nichtVor.empty() || pz.ohneRunde ? -1 : sek(z.tag + "T" + p.nichtVor);
            const bool mitDavor = m_a.auftraege.size() > erster;
            if (mitDavor && fest < 0 && haengeAn(p, pz)) {
                vorige = nullptr;
                continue;
            }
            const bool tanz = p.art == Positionsart::Tanz && !pz.ohneRunde;
            if (mitDavor && tanz && vorige && fest < 0 && gleicheSektion(*vorige, p, pz)) {
                Auftrag &x = m_a.auftraege.back();
                x.ids.push_back(p.id);
                x.dauer += pz.dauer;
                x.eigen = x.dauer;
                vorige = &p;
                continue;
            }
            neuerAuftrag(p, pz, fest, mitDavor);
            vorige = tanz ? &p : nullptr;
        }
    }

    bool haengeAn(const Zeitplanposition &p, const Planzeit &pz)
    {
        Auftrag &x = m_a.auftraege.back();
        // Entfallene Runden und freie Blöcke ohne Uhrzeit bleiben hinter ihrem Vorgänger.
        const bool ohneTurnierteil = p.art == Positionsart::FreierBlock || pz.ohneRunde;
        // Gleich nach dem Finale bleibt die Siegerehrung gleich nach dem Finale.
        const bool ehrung = !ohneTurnierteil && p.art == Positionsart::Siegerehrung && x.turnierId == p.turnierId && x.runde
                            && x.rang.first + 1 == static_cast<int>(m_rang[p.turnierId].size()) && x.dauer == x.eigen;
        if (!ohneTurnierteil && !ehrung)
            return false;
        x.ids.push_back(p.id);
        x.dauer += pz.dauer;
        if (ehrung)
            x.ehrung = pz.dauer;
        return true;
    }

    bool gleicheSektion(const Zeitplanposition &vorige, const Zeitplanposition &p, const Planzeit &pz) const
    {
        return vorige.turnierId == p.turnierId && vorige.runde == p.runde && vorige.tanz + 1 == p.tanz
               && istLateintanz(m_e.zeit(vorige.id)->taenze.front()) == istLateintanz(pz.taenze.front());
    }

    void neuerAuftrag(const Zeitplanposition &p, const Planzeit &pz, Sek fest, bool mitDavor)
    {
        const std::size_t f = m_a.tage.size() - 1;
        const bool frei = p.art == Positionsart::FreierBlock;
        Auftrag x;
        x.ids = {p.id};
        x.flaeche = f;
        x.dauer = x.eigen = pz.dauer;
        x.fest = fest;
        x.alt = sek(pz.start);
        if (!frei && !pz.ohneRunde) {
            x.turnierId = p.turnierId;
            x.runde = p.art != Positionsart::Siegerehrung;
            x.rang = {x.runde ? m_rang[p.turnierId][p.runde] : 1000, std::max(0, p.tanz)};
        }
        // Freier Block ganz am Anfang (Eintanzen, Eröffnung) bleibt dort.
        if (!mitDavor && frei && fest < 0)
            x.fest = m_a.beginn[f];
        m_a.auftraege.push_back(std::move(x));
    }

    // Reihenfolge und Abstände innerhalb der Turniere, auch über Flächen.
    void ordne(int id, std::vector<int> &l)
    {
        const Turnier &t = *m_turniere[id];
        std::stable_sort(l.begin(), l.end(), [&](int x, int y) { return auftrag(x).rang < auftrag(y).rang; });
        const auto runden = planrunden(m_v, t);
        const std::string ende = endzeitDesTurniers(t);
        const Sek umziehen = zeitvorgabenDesTurniers(m_v, t).umziehpause;
        for (std::size_t k = 0; k < l.size(); ++k) {
            Auftrag &x = auftrag(l[k]);
            x.hoechstens4h = verbandDesTurniers(t) == Verband::WDSF;
            if (!ende.empty() && (!x.runde || x.rang.first == static_cast<int>(runden.size()) - 1))
                x.bis = sek(m_tag + "T" + ende);
            if (k == 0) {
                // Angekündigter Beginn: nicht früher, als er schon im Plan steht.
                if (x.fest < 0 && t.datum == m_tag && !t.uhrzeit.empty())
                    x.frei = std::min(x.alt, sek(m_tag + "T" + t.uhrzeit));
                continue;
            }
            const Auftrag &y = auftrag(l[k - 1]);
            x.davor = l[k - 1];
            if (x.runde)
                setzeAbstand(t, runden, umziehen, y, x);
        }
    }

    void setzeAbstand(const Turnier &t, const std::vector<Planrunde> &runden, Sek umziehen, const Auftrag &y, Auftrag &x) const
    {
        const Sek bisher = std::max<Sek>(0, x.alt - (y.alt + y.eigen));
        if (x.rang.first != y.rang.first) {
            const Rundenpause p = pauseZwischen(m_v, t, runden[static_cast<std::size_t>(y.rang.first)], runden[static_cast<std::size_t>(x.rang.first)]);
            // Eine Empfehlung, die der Plan schon unterschreitet, wird nicht erzwungen.
            x.abstand = p.pflicht ? p.minuten * 60 : std::min<Sek>(p.minuten * 60, bisher);
        } else if (istLateintanz(m_e.zeit(y.ids.front())->taenze.front()) != istLateintanz(m_e.zeit(x.ids.front())->taenze.front())) {
            x.abstand = umziehen;
            x.umziehen = true;
        }
    }

    // TSO I 16.2: Formationsturniere JMC bleiben beieinander. Was heute geschachtelt ist, kann genehmigt sein und bleibt frei.
    void halteZusammen(int id, const std::vector<int> &l)
    {
        std::vector<int> runden;
        std::copy_if(l.begin(), l.end(), std::back_inserter(runden), [&](int i) { return auftrag(i).runde; });
        if (runden.size() < 2)
            return;
        const bool zusammen = std::all_of(runden.begin(), runden.end(), [&](int i) { return auftrag(i).flaeche == auftrag(runden.front()).flaeche; });
        const auto [von, bis] = std::minmax_element(runden.begin(), runden.end());
        bool frei = zusammen;
        for (int i = *von; i <= *bis; ++i)
            frei = frei && !(auftrag(i).runde && auftrag(i).turnierId != id);
        if (!frei)
            return;
        Sek rest = 0;
        for (auto i = runden.rbegin(); i != runden.rend(); ++i) {
            rest += auftrag(*i).dauer;
            auftrag(*i).block = rest;
            rest += auftrag(*i).abstand;
        }
    }

    // Turniere mit gemeinsamen Paaren oder Wertungsrichtern: nicht neu
    // gleichzeitig, und wer die Sektion wechselt, behält Zeit zum Umziehen.
    void trenne(const Turnierauftraege::value_type &i, const Turnierauftraege::value_type &k)
    {
        const Turnier &s = *m_turniere[i.first], &t = *m_turniere[k.first];
        const std::set<int> ps = gemeldeteStarter(s), pt = gemeldeteStarter(t);
        const bool paare = std::any_of(ps.begin(), ps.end(), [&](int x) { return pt.contains(x); });
        const bool wr = std::any_of(s.wertungsrichterIds.begin(), s.wertungsrichterIds.end(), [&](int x) {
            return std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), x) != t.wertungsrichterIds.end();
        });
        if (!paare && !wr)
            return;
        Sek kleinster = kNie; // kleinster Abstand im heutigen Plan; negativ = gleichzeitig
        for (int x : i.second)
            for (int y : k.second) {
                const Auftrag &ax = auftrag(x), &ay = auftrag(y);
                if (ax.runde && ay.runde)
                    kleinster = std::min(kleinster, std::max(ay.alt - ax.alt - ax.eigen, ax.alt - ay.alt - ay.eigen));
            }
        if (kleinster < 0)
            return; // läuft heute schon gleichzeitig, wohl mit Absicht
        const bool wechsel = paare && ((lateinisch(s) && standard(t)) || (standard(s) && lateinisch(t)));
        m_a.paare[std::minmax(s.id, t.id)] = wechsel ? std::min<Sek>(kleinster, m_v.zeitplan.vorgaben.umziehpause) : 0;
    }

    const Veranstaltung &m_v;
    const std::string &m_tag;
    const Zeitplanrechnung &m_e;
    Aufgabe m_a;
    std::map<int, std::map<std::string, int>> m_rang; // Turnier → Runde → Stelle
    std::map<int, const Turnier *> m_turniere;
    Turnierauftraege m_je;
};

// Heutiger Stand mit demselben Maß.
Lauf heutigerLauf(const Aufgabe &a)
{
    Lauf alt;
    alt.folge.resize(a.tage.size());
    for (std::size_t i = 0; i < a.auftraege.size(); ++i) {
        alt.start.push_back(a.auftraege[i].alt);
        alt.folge[a.auftraege[i].flaeche].push_back(static_cast<int>(i));
    }
    bewerte(a, alt);
    return alt;
}

// Suche: Wünsche nach heutigem Beginn, dann in kleinen Schritten verändert. false: keine Reihenfolge.
bool sucheBesten(const Aufgabe &a, Lauf &bester)
{
    std::vector<double> wunsch;
    for (const Auftrag &x : a.auftraege)
        wunsch.push_back(static_cast<double>(x.alt - *std::min_element(a.beginn.begin(), a.beginn.end())) / 20);
    Lauf jetzt;
    if (!baue(a, wunsch, jetzt))
        return false;
    bester = jetzt;
    std::mt19937 zufall(20271);
    // Eigene Verteilung: std::uniform_* rechnet je Bibliothek anders.
    auto anteil = [&] { return static_cast<double>(zufall()) / 4294967296.0; };
    const double n = static_cast<double>(a.auftraege.size());
    const int schritte = static_cast<int>(std::clamp(4e7 / (n * n * static_cast<double>(a.tage.size())), 400.0, 6000.0));
    std::vector<double> besterWunsch = wunsch;
    Lauf probe;
    for (int i = 0; i < schritte; ++i) {
        const double rest = 1.0 - static_cast<double>(i) / schritte;
        if (i % 500 == 499) { // vom besten Stand aus weiter
            wunsch = besterWunsch;
            jetzt = bester;
        }
        auto neu = wunsch;
        for (int k = 0; k < 1 + static_cast<int>(anteil() * 3); ++k) {
            const std::size_t x = static_cast<std::size_t>(anteil() * n);
            if (anteil() < 0.4)
                std::swap(neu[x], neu[static_cast<std::size_t>(anteil() * n)]);
            else
                neu[x] += (anteil() - 0.5) * 3600 * (0.2 + rest);
        }
        if (!baue(a, neu, probe))
            continue;
        if (probe.kosten <= jetzt.kosten || anteil() < std::exp((jetzt.kosten - probe.kosten) / (1200 * rest * rest + 1))) {
            wunsch = std::move(neu);
            jetzt = probe;
            if (jetzt.kosten < bester.kosten) {
                bester = jetzt;
                besterWunsch = wunsch;
            }
        }
    }
    return true;
}

class Optimierung
{
public:
    Optimierung(const Veranstaltung &v, const std::string &tag) : m_v(v), m_tag(tag), m_e(berechneZeitplan(v)) {}

    Planoptimierung optimiere()
    {
        if (const std::string grund = hindernis(); !grund.empty())
            return ohne(grund);
        m_a = Aufgabenstellung(m_v, m_tag, m_e).stelleAuf();
        if (m_a.auftraege.size() < 2)
            return ohne(satz("An diesem Tag gibt es nichts umzuordnen."));
        const Lauf alt = heutigerLauf(m_a);
        Lauf bester;
        if (!sucheBesten(m_a, bester))
            return ohne(satz("Für diesen Plan findet sich keine Reihenfolge."));
        // Lohnt es sich? Mindestens eine Minute, sonst bleibt der Plan, wie er ist.
        if (bester.kosten > alt.kosten - 60) {
            nenneWarten(alt);
            return ohne(satz("Der Plan lässt sich nicht weiter verdichten, ohne Pausen oder eingetragene Uhrzeiten zu verletzen."));
        }
        nenneWarten(bester);
        schreibePlan(bester);
        Veranstaltung w = m_v;
        w.zeitplan = m_erg.plan;
        if (verletztRegeln(w)) {
            m_erg.plan = {};
            m_erg.warten.clear();
            return ohne(satz("Kein Vorschlag gefunden, der alle Regeln einhält."));
        }
        vergleiche(w, alt, bester);
        m_erg.besser = true;
        return std::move(m_erg);
    }

private:
    Planoptimierung ohne(const std::string &grund)
    {
        m_erg.grund = grund;
        return std::move(m_erg);
    }

    const Auftrag &auftrag(int i) const { return m_a.auftraege[static_cast<std::size_t>(i)]; }

    std::string hindernis() const
    {
        for (const Zeitplantag &z : m_v.zeitplan.tage)
            if (z.tag == m_tag && !z.positionen.empty()) {
                if (sek(z.tag + "T" + z.beginn) < 0 || z.beginn.empty())
                    return satz("Eine Fläche hat noch keinen Beginn.");
                for (const Zeitplanposition &p : z.positionen)
                    if (istFest(m_v, p.id))
                        return satz("An diesem Tag hat schon ein Block begonnen. Optimiert wird nur vor dem Turnier.");
            }
        return {};
    }

    void nenneWarten(const Lauf &l)
    {
        for (std::size_t f = 0; f < l.folge.size(); ++f) {
            Sek uhr = m_a.beginn[f];
            for (int i : l.folge[f]) {
                const Auftrag &x = m_a.auftraege[static_cast<std::size_t>(i)];
                const Sek s = l.start[static_cast<std::size_t>(i)];
                const std::string &soll = findePosition(m_v.zeitplan, x.ids.front())->nichtVor;
                if (!soll.empty() && s == x.fest && s - uhr >= 300)
                    m_erg.warten.push_back({x.ids.front(), soll, static_cast<int>((s - uhr) / 60)});
                uhr = std::max(uhr, s + x.dauer);
            }
        }
    }

    void schreibePlan(const Lauf &bester)
    {
        m_erg.plan = m_v.zeitplan;
        int id = naechstePositionId(m_erg.plan);
        for (std::size_t f = 0; f < m_a.tage.size(); ++f) {
            Zeitplantag &ziel = zeitplantag(m_erg.plan, m_tag, m_a.tage[f]->flaecheId);
            ziel.positionen.clear();
            Sek uhr = m_a.beginn[f];
            for (int i : bester.folge[f]) {
                const Auftrag &x = m_a.auftraege[static_cast<std::size_t>(i)];
                const Sek s = bester.start[static_cast<std::size_t>(i)];
                // Auf eine eingetragene Uhrzeit wartet der Plan von selbst.
                if (s > uhr && s != x.fest) {
                    Zeitplanposition p;
                    p.id = id++;
                    p.art = Positionsart::FreierBlock;
                    p.titel = x.umziehen ? "Umziehpause" : "Pause";
                    p.dauer = static_cast<int>(s - uhr);
                    p.startetVonSelbst = p.endetVonSelbst = true;
                    ziel.positionen.push_back(std::move(p));
                }
                for (int pid : x.ids)
                    ziel.positionen.push_back(*findePosition(m_v.zeitplan, pid));
                uhr = s + x.dauer;
            }
        }
    }

    // Gegenprobe mit der echten Rechnung: keine Regel darf schlechter dastehen.
    bool verletztRegeln(const Veranstaltung &w) const
    {
        const auto vorher = pruefePlanregeln(m_v), nachher = pruefePlanregeln(w);
        const auto harte = [](const Regelergebnis &r) {
            return std::count_if(r.befunde.begin(), r.befunde.end(), [](const Planbefund &b) { return b.verstoss; });
        };
        for (std::size_t i = 0; i < vorher.size(); ++i) {
            // Die Schachtelung ist nur ein Hinweis, darf aber nicht durch das Optimieren entstehen.
            const bool mehrGeschachtelt = vorher[i].regel == Planregel::Schachtelung && nachher[i].befunde.size() > vorher[i].befunde.size();
            if (mehrGeschachtelt || harte(nachher[i]) > harte(vorher[i]))
                return true;
        }
        return false;
    }

    int leerlauf(const Lauf &l, std::size_t f) const
    {
        Sek uhr = m_a.beginn[f], leer = 0;
        for (int i : l.folge[f]) {
            const Sek s = l.start[static_cast<std::size_t>(i)];
            leer += std::max<Sek>(0, s - uhr);
            uhr = std::max(uhr, s + m_a.auftraege[static_cast<std::size_t>(i)].dauer);
        }
        return static_cast<int>(leer / 60);
    }

    void vergleiche(Veranstaltung &w, const Lauf &alt, const Lauf &bester)
    {
        const Zeitplanrechnung en = berechneZeitplan(w);
        for (std::size_t f = 0; f < m_a.tage.size(); ++f) {
            const auto &neu = zeitplantag(w.zeitplan, m_tag, m_a.tage[f]->flaecheId).positionen;
            m_erg.flaechen.push_back({m_a.tage[f]->flaecheId, m_e.zeit(m_a.tage[f]->positionen.back().id)->ende, en.zeit(neu.back().id)->ende,
                                    leerlauf(alt, f), leerlauf(bester, f)});
            for (const Zeitplanposition &p : m_a.tage[f]->positionen) {
                const Sek soll = p.nichtVor.empty() ? -1 : sek(m_tag + "T" + p.nichtVor);
                if (soll < 0 || m_e.zeit(p.id)->ohneRunde)
                    continue;
                const int davor = static_cast<int>((sek(m_e.zeit(p.id)->start) - soll) / 60), danach = static_cast<int>((sek(en.zeit(p.id)->start) - soll) / 60);
                if (davor > 0 || danach > 0)
                    m_erg.feste.push_back({p.id, p.nichtVor, davor, danach});
            }
        }
    }

    const Veranstaltung &m_v;
    const std::string &m_tag;
    const Zeitplanrechnung m_e;
    Aufgabe m_a;
    Planoptimierung m_erg;
};

} // namespace

Planoptimierung optimiereZeitplan(const Veranstaltung &v, const std::string &tag) { return Optimierung(v, tag).optimiere(); }

} // namespace tz
