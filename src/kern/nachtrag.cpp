#include "kern/nachtrag.h"

#include "kern/ablauf.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "kern/zeitplan.h"

#include <algorithm>
#include <optional>

namespace tz {

namespace {

bool enthaelt(const std::vector<int> &l, int n) { return std::find(l.begin(), l.end(), n) != l.end(); }

std::string nummernliste(const std::vector<int> &l)
{
    std::string s;
    for (int n : l)
        s += (s.empty() ? "" : ", ") + std::to_string(n);
    return s;
}

bool laeuft(const Veranstaltung &v, const Turnier &t)
{
    const Istzeit *i = istzeitDerPosition(v, positionDerRunde(v, t.id, 0));
    return i && !i->start.empty();
}

// Die erste Runde, wie sie nach den Regeln mit genau diesem Feld entstünde. Leer, wenn sie sich nicht anlegen lässt.
std::optional<Runde> frischeRunde(const Turnier &t, const Regelwerk &regeln, const std::vector<int> &feld, const std::vector<int> &ohne,
                                  std::string *fehler)
{
    Turnier probe = t;
    for (Meldung &m : probe.meldungen) {
        if (enthaelt(feld, m.startnummer))
            m.anwesenheit = Anwesenheit::Anwesend;
        else if (enthaelt(ohne, m.startnummer))
            m.anwesenheit = Anwesenheit::FehltEntschuldigt;
    }
    if (!legeErsteRundeAn(probe, true, regeln, fehler, t.runden.front().zuQualifizieren))
        return std::nullopt;
    return probe.runden.front();
}

std::vector<int> feldMit(const Runde &r, const std::vector<int> &nummern)
{
    std::vector<int> feld = r.startnummern;
    feld.insert(feld.end(), nummern.begin(), nummern.end());
    std::sort(feld.begin(), feld.end());
    feld.erase(std::unique(feld.begin(), feld.end()), feld.end());
    return feld;
}

// Eine der kleinsten Gruppen, bei mehreren entscheidet das Los.
std::size_t loseGruppe(const std::vector<std::vector<int>> &tanz, Zufall &zufall)
{
    std::size_t klein = tanz.front().size();
    for (const auto &g : tanz)
        klein = std::min(klein, g.size());
    std::vector<std::size_t> wahl;
    for (std::size_t g = 0; g < tanz.size(); ++g)
        if (tanz[g].size() == klein)
            wahl.push_back(g);
    return wahl[static_cast<std::size_t>(zufall.unter(wahl.size()))];
}

} // namespace

std::vector<int> fehltInErsterRunde(const Veranstaltung &v, const Turnier &t)
{
    if (t.runden.empty() || t.ablauf.zustand == Ablaufzustand::Abgeschlossen || t.ablauf.zustand == Ablaufzustand::Ausgefallen
        || wertungsgerichtGesperrt(t) || fuehrendesTurnier(v, t)) // kombiniert: getanzt wird im führenden Turnier
        return {};
    std::vector<int> fehlen = starterfeldErsteRunde(t, true, regelnDesTurniers(v, t));
    const std::vector<int> dq = disqualifizierte(t);
    std::erase_if(fehlen, [&](int nr) { return enthaelt(t.runden.front().startnummern, nr) || enthaelt(dq, nr); });
    return fehlen;
}

std::string nachtragHindernis(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern)
{
    if (t.runden.empty())
        return satz("Die Runde ist noch nicht angelegt.");
    const Runde &r = t.runden.front();
    const std::string name = rundenName(t, 0);
    for (int nr : nummern)
        if (const std::string grund = paarFehltHindernis(t, 0, nr); !grund.empty())
            return grund;
    if (laeuft(v, t) || wertungsgerichtGesperrt(t))
        return satz("Die %1 läuft schon.", name);
    if (t.runden.size() > 1)
        return satz("Die nächste Runde ist schon angelegt.");
    if (r.einzelvortrag)
        return satz("Die %1 hat eine Startfolge, keine Gruppen.", name);
    if (hatAuslosung(r) && !auslosungPasst(t, r))
        return satz("Die Auslosung passt nicht zum Starterfeld.");
    // Feste Gruppen nach Startnummer (nur WDSF): Hinten anfügen geht, dazwischen verschöbe es andere.
    if (hatAuslosung(r) && r.auslosung.herkunft == Losherkunft::Ausgelost && r.auslosung.startwert == 0
        && losartDesTurniers(t) == Losart::FesteGruppen && !r.startnummern.empty())
        for (int nr : nummern)
            if (nr < r.startnummern.back())
                return satz("Die Gruppen folgen den Startnummern, Nr. %1 gehört dazwischen.", nr);
    const std::vector<int> feld = feldMit(r, nummern);
    std::string fehler;
    const auto neu = frischeRunde(t, regelnDesTurniers(v, t), feld, {}, &fehler);
    if (!neu)
        return fehler;
    // Etwa von sechs auf sieben Paare: aus General Look oder Endrunde wird eine Vorrunde.
    if (neu->art != r.art || (neu->zuQualifizieren > 0) != (r.zuQualifizieren > 0) || erfassungsart(*neu) != erfassungsart(r) || neu->startnummern != feld)
        return satz("Mit %1 Paaren beginnt das Turnier mit einer anderen Runde.", feld.size());
    return {};
}

int kreuzvorgabeMitNachtrag(const Veranstaltung &v, const Turnier &t, const std::vector<int> &nummern)
{
    const Runde &r = t.runden.front();
    const Regelwerk &regeln = regelnDesTurniers(v, t);
    const auto vorher = frischeRunde(t, regeln, r.startnummern, fehltInErsterRunde(v, t), nullptr);
    const auto neu = frischeRunde(t, regeln, feldMit(r, nummern), {}, nullptr);
    return vorher && neu && vorher->zuQualifizieren == r.zuQualifizieren ? neu->zuQualifizieren : r.zuQualifizieren;
}

std::string trageInErsteRundeNach(const Veranstaltung &v, Turnier &t, const std::vector<int> &nummern, std::uint64_t startwert,
                                  const std::string &jetzt)
{
    if (nummern.empty())
        return satz("Es fehlt niemand in der Runde.");
    if (std::string grund = nachtragHindernis(v, t, nummern); !grund.empty())
        return grund;
    const std::string name = rundenName(t, 0);
    const int vorher = t.runden.front().zuQualifizieren;
    const int kreuze = kreuzvorgabeMitNachtrag(v, t, nummern);
    Rundenauslosung los = t.runden.front().auslosung;
    const bool gelost = hatAuslosung(t.runden.front());
    t.runden.front().zuQualifizieren = kreuze;
    for (int nr : nummern)
        nimmFehlendesPaarAuf(t, 0, nr);
    if (gelost) {
        Zufall zufall(startwert);
        const bool feste = losartDesTurniers(t) == Losart::FesteGruppen && los.startwert == 0;
        const bool eineEinteilung = !los.jeTanz && std::all_of(los.gruppen.begin(), los.gruppen.end(), [&](const auto &x) { return x == los.gruppen.front(); });
        for (int nr : nummern) {
            std::size_t gruppe = 0;
            for (std::size_t d = 0; d < los.gruppen.size(); ++d) {
                auto &tanz = los.gruppen[d];
                if (feste)
                    gruppe = tanz.size() - 1;
                else if (d == 0 || !eineEinteilung)
                    gruppe = loseGruppe(tanz, zufall);
                tanz[gruppe].push_back(nr);
            }
        }
        sortiereGruppen(los.gruppen);
        t.runden.front().auslosung = std::move(los);
    }
    for (int nr : nummern)
        vermerke(t, jetzt, "Auslosung",
                 gelost ? satz("Nr. %1 nach der Auslosung in die %2 aufgenommen: %3. Die übrigen Gruppen sind unverändert.", nr, name,
                               gruppenDesStarters(t, t.runden.front(), nr))
                        : satz("Nr. %1 nachträglich in die %2 aufgenommen.", nr, name));
    if (kreuze != vorher)
        vermerke(t, jetzt, "Auslosung", satz("%1: Kreuzvorgabe %2 statt %3 nach Aufnahme von Nr. %4.", name, kreuze, vorher, nummernliste(nummern)));
    return {};
}

std::string gruppenDesStarters(const Turnier &t, const Runde &r, int nr)
{
    if (!hatAuslosung(r))
        return {};
    const auto &taenze = effektiveTaenze(t, r);
    std::vector<std::size_t> gruppe;
    for (const auto &tanz : r.auslosung.gruppen) {
        const auto g = std::find_if(tanz.begin(), tanz.end(), [nr](const auto &x) { return enthaelt(x, nr); });
        gruppe.push_back(g == tanz.end() ? 0 : static_cast<std::size_t>(g - tanz.begin()) + 1);
    }
    if (std::all_of(gruppe.begin(), gruppe.end(), [&](std::size_t g) { return g == gruppe.front(); }))
        return satz("Gruppe %1 in allen Tänzen", gruppe.front());
    std::string s;
    for (std::size_t d = 0; d < gruppe.size() && d < taenze.size(); ++d)
        s += (d ? ", " : "") + satz("%1 Gruppe %2", taenze[d], gruppe[d]);
    return s;
}

std::vector<std::string> nachtragHinweise(const Veranstaltung &v, const Turnier &t)
{
    const std::vector<int> fehlen = fehltInErsterRunde(v, t);
    if (fehlen.empty())
        return {};
    std::vector<std::string> l;
    const std::string name = rundenName(t, 0);
    for (int nr : fehlen) {
        const Starter *s = starterMitNummer(v, t, nr);
        const std::string wer = s ? anzeigename(*s) : std::string();
        l.push_back(hatAuslosung(t.runden.front())
                        ? satz("Nr. %1 (%2) ist anwesend, steht aber in keiner Gruppe der %3 und auf keinem Wertungsrichterzettel.", nr, wer, name)
                        : satz("Nr. %1 (%2) ist anwesend, fehlt aber in der schon angelegten %3.", nr, wer, name));
    }
    if (laeuft(v, t))
        l.push_back(satz("Nächster Schritt: Die Turnierleitung entscheidet, denn die %1 läuft schon. War der Start ein Versehen, zuerst „Start "
                         "zurücknehmen“ wählen.",
                         name));
    else if (const std::string grund = nachtragHindernis(v, t, fehlen); grund.empty())
        l.push_back(satz("Nächster Schritt: „In die Runde aufnehmen …“. Alle anderen behalten ihre Gruppen."));
    else
        l.push_back(satz("Nächster Schritt: mit „‹ Zurück“ bis zum Check-in, dort mit dem Knopf unten rechts die erste Runde neu anlegen. "
                         "Aufnehmen geht hier nicht: %1",
                         grund));
    return l;
}

std::string checkinRundenhinweis(const Veranstaltung &v, const Turnier &t, int starterId, const std::string &titel)
{
    const Meldung *m = meldungVon(t, starterId);
    if (!m || !enthaelt(fehltInErsterRunde(v, t), m->startnummer))
        return {};
    return hatAuslosung(t.runden.front())
               ? satz("„%1“: Die %2 ist schon ausgelost. Nr. %3 steht in keiner Gruppe und auf keinem Wertungsrichterzettel. Bitte gleich der "
                      "Turnierleitung sagen; der nächste Schritt steht dort im Ablauf des Turniers.",
                      titel, rundenName(t, 0), m->startnummer)
               : satz("„%1“: Die %2 ist schon angelegt, Nr. %3 fehlt darin. Bitte gleich der Turnierleitung sagen; der nächste Schritt steht dort "
                      "im Ablauf des Turniers.",
                      titel, rundenName(t, 0), m->startnummer);
}

} // namespace tz
