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
bool baue(const Aufgabe &a, const std::vector<double> &wunsch, Lauf &l)
{
    const std::size_t n = a.auftraege.size();
    l.start.assign(n, -1);
    l.folge.assign(a.tage.size(), {});
    std::vector<Sek> uhr = a.beginn;
    std::vector<int> gebunden(a.tage.size(), 0); // Turnier, das die Fläche bis zu seiner letzten Runde behält
    std::vector<std::vector<int>> offen(a.tage.size());
    for (std::size_t i = 0; i < n; ++i)
        offen[a.auftraege[i].flaeche].push_back(static_cast<int>(i));
    auto frueheste = [&](int i) -> Sek { // -1: Vorgänger fehlt noch
        const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
        Sek s = std::max({uhr[x.flaeche], x.frei, x.fest});
        if (x.davor >= 0) {
            const Sek d = l.start[static_cast<std::size_t>(x.davor)];
            if (d < 0)
                return -1;
            s = std::max(s, d + a.auftraege[static_cast<std::size_t>(x.davor)].eigen + x.abstand);
        }
        if (x.turnierId != 0)
            for (bool weiter = true; weiter;) {
                weiter = false;
                for (const auto &folge : l.folge)
                    for (auto it = folge.rbegin(); it != folge.rend(); ++it) {
                        const Auftrag &y = a.auftraege[static_cast<std::size_t>(*it)];
                        if (y.turnierId == 0 || y.turnierId == x.turnierId || !x.runde || !y.runde)
                            continue;
                        const Sek abstand = a.paar(x.turnierId, y.turnierId);
                        const Sek ys = l.start[static_cast<std::size_t>(*it)];
                        if (abstand >= 0 && s < ys + y.eigen + abstand && ys < s + x.eigen + abstand) {
                            s = ys + y.eigen + abstand;
                            weiter = true;
                        }
                    }
            }
        // Gewartet wird bis zur vollen Minute.
        return s > uhr[x.flaeche] && s != x.fest ? (s + 59) / 60 * 60 : s;
    };
    for (std::size_t fertig = 0; fertig < n; ++fertig) {
        // Die Fläche, die als Nächste frei ist und etwas tun kann.
        int wahl = -1;
        Sek wahlStart = 0;
        std::vector<std::size_t> flaechen(a.tage.size());
        for (std::size_t f = 0; f < flaechen.size(); ++f)
            flaechen[f] = f;
        std::stable_sort(flaechen.begin(), flaechen.end(), [&](std::size_t x, std::size_t y) { return uhr[x] < uhr[y]; });
        for (std::size_t f : flaechen) {
            // Nächste feste Uhrzeit der Fläche, davor muss alles andere fertig sein.
            int fest = -1;
            const auto fremd = [&](const Auftrag &x) { return gebunden[f] != 0 && x.runde && x.turnierId != gebunden[f]; };
            for (int i : offen[f]) {
                const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
                if (x.fest >= 0 && (fest < 0 || x.fest < a.auftraege[static_cast<std::size_t>(fest)].fest))
                    fest = i;
            }
            const Sek grenze = fest < 0 ? kNie : a.auftraege[static_cast<std::size_t>(fest)].fest;
            double beste = 0, notfall = 0;
            int ersatz = -1;
            Sek ersatzStart = 0;
            for (int i : offen[f]) {
                const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
                const Sek s = fremd(x) ? -1 : frueheste(i);
                if (s < 0)
                    continue;
                const double wert = static_cast<double>(s - uhr[f]) + wunsch[static_cast<std::size_t>(i)];
                const bool eigene = fest >= 0 && a.auftraege[static_cast<std::size_t>(fest)].turnierId == x.turnierId;
                const bool passt = i == fest || s + (eigene ? x.dauer : std::max(x.dauer, x.block)) <= grenze;
                // Fällig: die feste Uhrzeit geht allem vor.
                if (i == fest && uhr[f] >= grenze) {
                    wahl = i;
                    wahlStart = s;
                    break;
                }
                if (passt && (wahl < 0 || wert < beste)) {
                    beste = wert;
                    wahl = i;
                    wahlStart = s;
                }
                if (ersatz < 0 || wert < notfall) {
                    notfall = wert;
                    ersatz = i;
                    ersatzStart = s;
                }
            }
            if (wahl < 0 && ersatz >= 0) {
                wahl = ersatz;
                wahlStart = ersatzStart;
            }
            if (wahl >= 0)
                break;
        }
        if (wahl < 0)
            return false;
        const std::size_t f = a.auftraege[static_cast<std::size_t>(wahl)].flaeche;
        l.start[static_cast<std::size_t>(wahl)] = wahlStart;
        uhr[f] = wahlStart + a.auftraege[static_cast<std::size_t>(wahl)].dauer;
        l.folge[f].push_back(wahl);
        std::erase(offen[f], wahl);
        if (const Auftrag &x = a.auftraege[static_cast<std::size_t>(wahl)]; x.block > 0)
            gebunden[f] = std::any_of(offen[f].begin(), offen[f].end(), [&](int i) {
                              const Auftrag &y = a.auftraege[static_cast<std::size_t>(i)];
                              return y.runde && y.turnierId == x.turnierId;
                          }) ? x.turnierId : 0;
    }
    bewerte(a, l);
    return true;
}

bool lateinisch(const Turnier &t) { return !t.taenze.empty() && std::all_of(t.taenze.begin(), t.taenze.end(), istLateintanz); }
bool standard(const Turnier &t) { return !t.taenze.empty() && std::none_of(t.taenze.begin(), t.taenze.end(), istLateintanz); }

Aufgabe stelleAuf(const Veranstaltung &v, const std::string &tag, const Zeitplanrechnung &e)
{
    Aufgabe a;
    std::map<int, std::map<std::string, int>> rang; // Turnier → Runde → Stelle
    std::map<int, const Turnier *> turniere;
    for (const Turnier &t : v.turniere) {
        turniere[t.id] = &t;
        int n = 0;
        for (const Planrunde &r : planrunden(v, t))
            rang[t.id][r.kennung] = n++;
    }
    for (const Zeitplantag &z : v.zeitplan.tage) {
        if (z.tag != tag || z.positionen.empty())
            continue;
        const std::size_t f = a.tage.size();
        a.tage.push_back(&z);
        a.beginn.push_back(sek(z.tag + "T" + z.beginn));
        const std::size_t erster = a.auftraege.size();
        const Zeitplanposition *vorige = nullptr; // Tanzblock direkt davor
        for (const Zeitplanposition &p : z.positionen) {
            if (istFueller(p))
                continue; // zwischen Tänzen derselben Sektion braucht es keine Pause
            const Planzeit &pz = *e.zeit(p.id);
            const bool frei = p.art == Positionsart::FreierBlock;
            const Sek fest = p.nichtVor.empty() || pz.ohneRunde ? -1 : sek(z.tag + "T" + p.nichtVor);
            const bool mitDavor = a.auftraege.size() > erster;
            // Entfallene Runden und freie Blöcke ohne Uhrzeit bleiben hinter ihrem Vorgänger.
            if (mitDavor && fest < 0 && (frei || pz.ohneRunde)) {
                a.auftraege.back().ids.push_back(p.id);
                a.auftraege.back().dauer += pz.dauer;
                vorige = nullptr;
                continue;
            }
            // Gleich nach dem Finale bleibt die Siegerehrung gleich nach dem Finale.
            if (mitDavor && fest < 0 && p.art == Positionsart::Siegerehrung && a.auftraege.back().turnierId == p.turnierId
                && a.auftraege.back().runde && a.auftraege.back().rang.first + 1 == static_cast<int>(rang[p.turnierId].size())
                && a.auftraege.back().dauer == a.auftraege.back().eigen) {
                a.auftraege.back().ids.push_back(p.id);
                a.auftraege.back().dauer += pz.dauer;
                a.auftraege.back().ehrung = pz.dauer;
                vorige = nullptr;
                continue;
            }
            const bool tanz = p.art == Positionsart::Tanz && !pz.ohneRunde;
            if (mitDavor && tanz && vorige && fest < 0 && vorige->turnierId == p.turnierId && vorige->runde == p.runde
                && vorige->tanz + 1 == p.tanz && istLateintanz(e.zeit(vorige->id)->taenze.front()) == istLateintanz(pz.taenze.front())) {
                Auftrag &x = a.auftraege.back();
                x.ids.push_back(p.id);
                x.dauer += pz.dauer;
                x.eigen = x.dauer;
                vorige = &p;
                continue;
            }
            Auftrag x;
            x.ids = {p.id};
            x.flaeche = f;
            x.dauer = x.eigen = pz.dauer;
            x.fest = fest;
            x.alt = sek(pz.start);
            if (!frei && !pz.ohneRunde) {
                x.turnierId = p.turnierId;
                x.runde = p.art != Positionsart::Siegerehrung;
                x.rang = {x.runde ? rang[p.turnierId][p.runde] : 1000, std::max(0, p.tanz)};
            }
            // Freier Block ganz am Anfang (Eintanzen, Eröffnung) bleibt dort.
            if (!mitDavor && frei && fest < 0)
                x.fest = a.beginn[f];
            a.auftraege.push_back(std::move(x));
            vorige = tanz ? &p : nullptr;
        }
    }

    // Reihenfolge und Abstände innerhalb der Turniere, auch über Flächen.
    std::map<int, std::vector<int>> je;
    for (std::size_t i = 0; i < a.auftraege.size(); ++i)
        if (a.auftraege[i].turnierId != 0)
            je[a.auftraege[i].turnierId].push_back(static_cast<int>(i));
    auto auftrag = [&](int i) -> Auftrag & { return a.auftraege[static_cast<std::size_t>(i)]; };
    for (auto &[id, l] : je) {
        const Turnier &t = *turniere[id];
        std::stable_sort(l.begin(), l.end(), [&](int x, int y) { return auftrag(x).rang < auftrag(y).rang; });
        const auto runden = planrunden(v, t);
        const std::string ende = endzeitDesTurniers(t);
        const Sek umziehen = zeitvorgabenDesTurniers(v, t).umziehpause;
        for (std::size_t k = 0; k < l.size(); ++k) {
            Auftrag &x = auftrag(l[k]);
            x.hoechstens4h = verbandDesTurniers(t) == Verband::WDSF;
            if (!ende.empty() && (!x.runde || x.rang.first == static_cast<int>(runden.size()) - 1))
                x.bis = sek(tag + "T" + ende);
            if (k == 0) {
                // Angekündigter Beginn: nicht früher, als er schon im Plan steht.
                if (x.fest < 0 && t.datum == tag && !t.uhrzeit.empty())
                    x.frei = std::min(x.alt, sek(tag + "T" + t.uhrzeit));
                continue;
            }
            const Auftrag &y = auftrag(l[k - 1]);
            x.davor = l[k - 1];
            if (!x.runde)
                continue;
            const Sek bisher = std::max<Sek>(0, x.alt - (y.alt + y.eigen));
            if (x.rang.first != y.rang.first) {
                const Rundenpause p = pauseZwischen(v, t, runden[static_cast<std::size_t>(y.rang.first)], runden[static_cast<std::size_t>(x.rang.first)]);
                // Eine Empfehlung, die der Plan schon unterschreitet, wird nicht erzwungen.
                x.abstand = p.pflicht ? p.minuten * 60 : std::min<Sek>(p.minuten * 60, bisher);
            } else if (istLateintanz(e.zeit(y.ids.front())->taenze.front()) != istLateintanz(e.zeit(x.ids.front())->taenze.front())) {
                x.abstand = umziehen;
                x.umziehen = true;
            }
        }
    }

    // TSO I 16.2: Formationsturniere JMC bleiben beieinander. Was heute geschachtelt ist, kann genehmigt sein und bleibt frei.
    for (const auto &[id, l] : je) {
        if (!nichtSchachteln(*turniere[id]))
            continue;
        std::vector<int> runden;
        std::copy_if(l.begin(), l.end(), std::back_inserter(runden), [&](int i) { return auftrag(i).runde; });
        if (runden.size() < 2)
            continue;
        const bool zusammen = std::all_of(runden.begin(), runden.end(), [&](int i) { return auftrag(i).flaeche == auftrag(runden.front()).flaeche; });
        const auto [von, bis] = std::minmax_element(runden.begin(), runden.end());
        bool frei = zusammen;
        for (int i = *von; i <= *bis; ++i)
            frei = frei && !(auftrag(i).runde && auftrag(i).turnierId != id);
        if (!frei)
            continue;
        Sek rest = 0;
        for (auto i = runden.rbegin(); i != runden.rend(); ++i) {
            rest += auftrag(*i).dauer;
            auftrag(*i).block = rest;
            rest += auftrag(*i).abstand;
        }
    }

    // Turniere mit gemeinsamen Paaren oder Wertungsrichtern: nicht neu
    // gleichzeitig, und wer die Sektion wechselt, behält Zeit zum Umziehen.
    auto starter = [](const Turnier &t) {
        std::set<int> s;
        for (const Meldung &m : t.meldungen)
            if (m.status != Meldestatus::Abgemeldet)
                s.insert(m.starterId);
        return s;
    };
    for (auto i = je.begin(); i != je.end(); ++i)
        for (auto k = std::next(i); k != je.end(); ++k) {
            const Turnier &s = *turniere[i->first], &t = *turniere[k->first];
            const std::set<int> ps = starter(s), pt = starter(t);
            const bool paare = std::any_of(ps.begin(), ps.end(), [&](int x) { return pt.contains(x); });
            const bool wr = std::any_of(s.wertungsrichterIds.begin(), s.wertungsrichterIds.end(), [&](int x) {
                return std::find(t.wertungsrichterIds.begin(), t.wertungsrichterIds.end(), x) != t.wertungsrichterIds.end();
            });
            if (!paare && !wr)
                continue;
            Sek kleinster = kNie; // kleinster Abstand im heutigen Plan; negativ = gleichzeitig
            for (int x : i->second)
                for (int y : k->second) {
                    const Auftrag &ax = auftrag(x), &ay = auftrag(y);
                    if (ax.runde && ay.runde)
                        kleinster = std::min(kleinster, std::max(ay.alt - ax.alt - ax.eigen, ax.alt - ay.alt - ay.eigen));
                }
            if (kleinster < 0)
                continue; // läuft heute schon gleichzeitig, wohl mit Absicht
            const bool wechsel = paare && ((lateinisch(s) && standard(t)) || (standard(s) && lateinisch(t)));
            a.paare[std::minmax(s.id, t.id)] = wechsel ? std::min<Sek>(kleinster, v.zeitplan.vorgaben.umziehpause) : 0;
        }
    return a;
}

} // namespace

Planoptimierung optimiereZeitplan(const Veranstaltung &v, const std::string &tag)
{
    Planoptimierung erg;
    auto ohne = [&](const std::string &grund) {
        erg.grund = grund;
        return erg;
    };
    const Zeitplanrechnung e = berechneZeitplan(v);
    for (const Zeitplantag &z : v.zeitplan.tage)
        if (z.tag == tag && !z.positionen.empty()) {
            if (sek(z.tag + "T" + z.beginn) < 0 || z.beginn.empty())
                return ohne(satz("Eine Fläche hat noch keinen Beginn."));
            for (const Zeitplanposition &p : z.positionen)
                if (istFest(v, p.id))
                    return ohne(satz("An diesem Tag hat schon ein Block begonnen. Optimiert wird nur vor dem Turnier."));
        }
    const Aufgabe a = stelleAuf(v, tag, e);
    if (a.auftraege.size() < 2)
        return ohne(satz("An diesem Tag gibt es nichts umzuordnen."));

    // Heutiger Stand mit demselben Maß.
    Lauf alt;
    alt.folge.resize(a.tage.size());
    for (std::size_t i = 0; i < a.auftraege.size(); ++i) {
        alt.start.push_back(a.auftraege[i].alt);
        alt.folge[a.auftraege[i].flaeche].push_back(static_cast<int>(i));
    }
    bewerte(a, alt);

    // Suche: Wünsche nach heutigem Beginn, dann in kleinen Schritten verändert.
    std::vector<double> wunsch;
    for (const Auftrag &x : a.auftraege)
        wunsch.push_back(static_cast<double>(x.alt - *std::min_element(a.beginn.begin(), a.beginn.end())) / 20);
    Lauf jetzt, bester;
    if (!baue(a, wunsch, jetzt))
        return ohne(satz("Für diesen Plan findet sich keine Reihenfolge."));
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

    auto warten = [&](const Lauf &l) {
        for (std::size_t f = 0; f < l.folge.size(); ++f) {
            Sek uhr = a.beginn[f];
            for (int i : l.folge[f]) {
                const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
                const Sek s = l.start[static_cast<std::size_t>(i)];
                const std::string &soll = findePosition(v.zeitplan, x.ids.front())->nichtVor;
                if (!soll.empty() && s == x.fest && s - uhr >= 300)
                    erg.warten.push_back({x.ids.front(), soll, static_cast<int>((s - uhr) / 60)});
                uhr = std::max(uhr, s + x.dauer);
            }
        }
    };

    // Lohnt es sich? Mindestens eine Minute, sonst bleibt der Plan, wie er ist.
    if (bester.kosten > alt.kosten - 60) {
        warten(alt);
        return ohne(satz("Der Plan lässt sich nicht weiter verdichten, ohne Pausen oder eingetragene Uhrzeiten zu verletzen."));
    }
    warten(bester);

    erg.plan = v.zeitplan;
    int id = naechstePositionId(erg.plan);
    for (std::size_t f = 0; f < a.tage.size(); ++f) {
        Zeitplantag &ziel = zeitplantag(erg.plan, tag, a.tage[f]->flaecheId);
        ziel.positionen.clear();
        Sek uhr = a.beginn[f];
        for (int i : bester.folge[f]) {
            const Auftrag &x = a.auftraege[static_cast<std::size_t>(i)];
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
                ziel.positionen.push_back(*findePosition(v.zeitplan, pid));
            uhr = s + x.dauer;
        }
    }

    // Gegenprobe mit der echten Rechnung: keine Regel darf schlechter dastehen.
    Veranstaltung w = v;
    w.zeitplan = erg.plan;
    const auto vorher = pruefePlanregeln(v), nachher = pruefePlanregeln(w);
    for (std::size_t i = 0; i < vorher.size(); ++i) {
        const auto harte = [](const Regelergebnis &r) {
            return std::count_if(r.befunde.begin(), r.befunde.end(), [](const Planbefund &b) { return b.verstoss; });
        };
        // Die Schachtelung ist nur ein Hinweis, darf aber nicht durch das Optimieren entstehen.
        const bool mehrGeschachtelt = vorher[i].regel == Planregel::Schachtelung && nachher[i].befunde.size() > vorher[i].befunde.size();
        if (mehrGeschachtelt || harte(nachher[i]) > harte(vorher[i])) {
            erg.plan = {};
            erg.warten.clear();
            return ohne(satz("Kein Vorschlag gefunden, der alle Regeln einhält."));
        }
    }
    const Zeitplanrechnung en = berechneZeitplan(w);
    auto leerlauf = [&](const Lauf &l, std::size_t f) {
        Sek uhr = a.beginn[f], leer = 0;
        for (int i : l.folge[f]) {
            const Sek s = l.start[static_cast<std::size_t>(i)];
            leer += std::max<Sek>(0, s - uhr);
            uhr = std::max(uhr, s + a.auftraege[static_cast<std::size_t>(i)].dauer);
        }
        return static_cast<int>(leer / 60);
    };
    for (std::size_t f = 0; f < a.tage.size(); ++f) {
        const auto &neu = zeitplantag(w.zeitplan, tag, a.tage[f]->flaecheId).positionen;
        erg.flaechen.push_back({a.tage[f]->flaecheId, e.zeit(a.tage[f]->positionen.back().id)->ende, en.zeit(neu.back().id)->ende,
                                leerlauf(alt, f), leerlauf(bester, f)});
        for (const Zeitplanposition &p : a.tage[f]->positionen) {
            const Sek soll = p.nichtVor.empty() ? -1 : sek(tag + "T" + p.nichtVor);
            if (soll < 0 || e.zeit(p.id)->ohneRunde)
                continue;
            const int davor = static_cast<int>((sek(e.zeit(p.id)->start) - soll) / 60), danach = static_cast<int>((sek(en.zeit(p.id)->start) - soll) / 60);
            if (davor > 0 || danach > 0)
                erg.feste.push_back({p.id, p.nichtVor, davor, danach});
        }
    }
    erg.besser = true;
    return erg;
}

} // namespace tz
