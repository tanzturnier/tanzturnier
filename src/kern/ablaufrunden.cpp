// Geführter Ablauf: erste und nächste Runde anlegen (kern/ablauf.h).
#include "kern/ablauf.h"
#include "kern/ablauf_intern.h"
#include "kern/satz.h"
#include "kern/ajs.h"
#include "kern/stichrunde.h"
#include "kern/trickbegrenzung.h"

#include "kern/annahmen.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/checkin.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/equality.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/nachtrag.h"
#include "kern/partnerlosung.h"
#include "kern/personalplan.h"
#include "kern/fundstellen.h"
#include "kern/paarsperre.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <charconv>
#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

namespace tz {

using namespace ablauf_intern;

std::vector<int> nummernErsteRunde(const Turnier &t, bool nurAnwesende)
{
    std::vector<int> n;
    for (const Meldung &m : t.meldungen) {
        if (!startet(m))
            continue;
        if (nurAnwesende && m.anwesenheit != Anwesenheit::Anwesend)
            continue;
        n.push_back(m.startnummer);
    }
    std::sort(n.begin(), n.end());
    return n;
}

std::vector<int> starterfeldErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    auto nummern = nummernErsteRunde(t, nurAnwesende);
    if (wdsfMitFreilosen(t, regeln)) {
        const auto gesetzt = wdsfGesetztePaare(t, nurAnwesende);
        std::erase_if(nummern, [&](int nr) { return std::binary_search(gesetzt.begin(), gesetzt.end(), nr); });
    } else if (const auto sterne = sternchenpaare(t, regeln, nurAnwesende, true); !sterne.empty()) {
        // Sternchenpaare (F I 4.2.4, 4.4.4) tanzen erst ab ihrer Zwischenrunde.
        std::erase_if(nummern, [&](int nr) { return std::binary_search(sterne.begin(), sterne.end(), nr); });
    }
    return nummern;
}

std::string rundenfolgeNichtUmgesetzt(const Regelwerk &regeln, const Turnier &t, int paare)
{
    if (regeln.fehlt)
        return satz("Regelwerk „%1“ ist nicht geladen; ohne Regelwerk legt das Programm keine Runden an.", regeln.fassung);
    if (!wdsfRundenfolge(t, paare, 0, regeln).empty())
        return {};
    // Eigener Ablauf mit eigener Kreuzvorgabe (Anteil, feste Zahl): keine Tabelle nötig.
    if (hatEigenenRundenplan(t, regeln))
        return {};
    if (regeln.regeln.runden.tabelle.empty() && paare > regeln.regeln.runden.endrundePaare
        && !ajsVorgesehen(regeln, t, paare, false).vorgesehen)
        return satz(
            "Rundenfolge und Kreuzvorgabe nach %1: für dieses Regelwerk noch nicht umgesetzt (Regeldatei: nichtUmgesetzt).",
            (regeln.anzeigename.empty() ? regeln.fassung : regeln.anzeigename));
    return {};
}

bool brauchtManuelleKreuzvorgabe(const Regelwerk &regeln, const Turnier &t, int paare)
{
    const auto &runden = regeln.regeln.runden;
    return !regeln.fehlt && regeln.verband == "WDSF" && runden.tabelle.empty()
           && paare > runden.endrundePaare && !rundenfolgeNichtUmgesetzt(regeln, t, paare).empty();
}

int mindestpaareAmTurniertag(const Turnier &t, const Regelwerk &regeln)
{
    return regeln.regeln.runden.mindestpaareTurniertag < 2 && t.meldungen.size() >= 2 ? 1 : 2;
}

namespace {

using Fehlertext = std::optional<std::string>;

struct Einstiegsangaben {
    int aufDerFlaeche = 0;
    int paare = 0; // mit den gesetzten, die später einsteigen
    bool nurAnwesende = false;
    bool sterne = false;
    bool manuell = false;
    bool wdsfPlan = false;
    int manuelleKreuzvorgabe = 0;
};

Einstiegsangaben einstiegsangaben(const Turnier &t, int aufDerFlaeche, bool nurAnwesende, const Regelwerk &regeln, int manuelleKreuzvorgabe)
{
    Einstiegsangaben a;
    a.aufDerFlaeche = aufDerFlaeche;
    a.nurAnwesende = nurAnwesende;
    a.manuelleKreuzvorgabe = manuelleKreuzvorgabe;
    // Mit Sternchen zählen für Tabelle 6.5.4.6 alle Paare im Turnier (auch die gesetzten).
    a.sterne = sternchenWirksam(t, regeln, nurAnwesende, true);
    // Freilose zählen auch ohne Check-in: Er ist bis zur zweiten Runde Zeit, die Kreuzvorgabe steht vorher fest.
    a.paare = a.sterne                        ? sternchenPaareImTurnier(t, nurAnwesende, true)
              : wdsfMitFreilosen(t, regeln)   ? aufDerFlaeche + static_cast<int>(wdsfGesetztePaare(t, false).size())
                                              : static_cast<int>(nummernErsteRunde(t, nurAnwesende).size());
    a.manuell = manuelleKreuzvorgabe != 0 && brauchtManuelleKreuzvorgabe(regeln, t, a.paare);
    a.wdsfPlan = !a.manuell && wdsfMitFreilosen(t, regeln);
    return a;
}

Fehlertext pruefeKreuzvorgabe(const Turnier &t, const Einstiegsangaben &a, const Regelwerk &regeln)
{
    if (a.manuell && (a.manuelleKreuzvorgabe < 2 || a.manuelleKreuzvorgabe >= a.aufDerFlaeche))
        return satz("Die Kreuzvorgabe muss mindestens zwei und weniger als %1 Paare betragen.", a.aufDerFlaeche);
    if (const std::string m = rundenfolgeNichtUmgesetzt(regeln, t, a.paare); !a.manuell && !m.empty())
        return m;
    return std::nullopt;
}

// Einstieg aus dem Ablauf (Regel-Engine Schritt 5): Planungsbaustein und
// `start`. Einzel: einzel-tso-runden@1/wdsf-open-runden@1, gekapselt.
Fehlertext bestimmeEinstieg(const Turnier &t, const Einstiegsangaben &a, const Regelwerk &regeln, const std::string &option, Schrittziel &erstes)
{
    const int gesetzt = a.paare - a.aufDerFlaeche;
    Engineschritt einstieg = ersterSchritt(t, regeln, {a.paare, gesetzt, a.manuell});
    if (einstieg.art == Schrittart::Entscheidung && !einstieg.optionen.empty())
        einstieg = ersterSchritt(t, regeln, {a.paare, gesetzt, a.manuell, option.empty() ? einstieg.optionen.front() : option});
    if (einstieg.art == Schrittart::Phase && einstieg.ziele.size() == 1) {
        erstes = einstieg.ziele.front();
        return std::nullopt;
    }
    return einstieg.art == Schrittart::Fehler ? einstieg.fehler
           : einstieg.art == Schrittart::Entscheidung
               ? satz("Der Ablauf verlangt vor der ersten Runde eine Entscheidung; das kann der geführte Ablauf noch "
                      "nicht.")
               : satz("Der Ablauf beginnt mit mehreren Phasen zugleich; das kann der geführte Ablauf noch nicht.");
}

// F I 6.5.4.7: minus die für die erste Zwischenrunde gesetzten Paare.
Fehlertext zieheSternchenAb(Runde &r, const Turnier &t, const Einstiegsangaben &a, const Regelwerk &regeln)
{
    if (const std::string sperre = sternchenSperreErsteRunde(t, regeln, a.nurAnwesende); !sperre.empty())
        return sperre;
    const int gesetzte = static_cast<int>(sternchenpaareFuerRunde(t, 2, regeln, a.nurAnwesende, true).size());
    r.zuQualifizieren = kreuzvorgabeOhneGesetzte(r.zuQualifizieren, gesetzte);
    if (r.zuQualifizieren < 2 || r.zuQualifizieren >= a.aufDerFlaeche)
        return satz("Kreuzvorgabe nach Abzug der %1 Sternchenpaare (TSO F I 6.5.4.7) liegt nicht zwischen 2 und "
                    "%2. Bitte die gesetzten Paare prüfen.",
                    gesetzte, a.aufDerFlaeche - 1);
    return std::nullopt;
}

Fehlertext setzeAuswahlrunde(Runde &r, const Turnier &t, const Einstiegsangaben &a, const Schrittziel &erstes, const Regelwerk &regeln)
{
    r.art = Rundenart::Vorrunde;
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
    const Phase *phase = bezug.ablauf && !bezug.implizit ? bezug.ablauf->phase(erstes.phase) : nullptr;
    const int eigene = phase ? kreuzvorgabeDerPhase(*phase, a.paare, t.turnierform) : 0;
    r.zuQualifizieren = a.manuell ? a.manuelleKreuzvorgabe : eigene > 0 ? eigene : kreuzvorgabeErsteRunde(a.paare, regeln);
    if (r.zuQualifizieren <= 0)
        r.zuQualifizieren = (a.paare + 1) / 2; // 6.5.4.1: mindestens die Hälfte
    return a.sterne && !a.manuell ? zieheSternchenAb(r, t, a, regeln) : std::nullopt;
}

// Phase, Rundenangaben und Tänze der ersten Runde.
void setzeEinstiegsphase(Runde &r, const Turnier &t, Schrittziel erstes, const Regelwerk &regeln)
{
    // Kreuzvorgabe 0 bei bis zu 6 Paaren (z. B. mit Sternchenpaaren): General
    // Look wie die Ableitung (phaseDerRunde), nicht die Auswahlphase des Einstiegs.
    if (istGeneralLook(r) && erstes.typ != Phasentyp::Sichtung) {
        erstes = Schrittziel{};
        erstes.phase = "sichtung";
        erstes.name = "General Look";
        erstes.typ = Phasentyp::Sichtung;
    }
    setzePhase(r, erstes, -1);
    setzeRundenangaben(r, t, regeln);
    if (const Ablaufbezug b = ablaufDesTurniers(t, regeln, false); b.ablauf && !b.implizit)
        if (const Phase *p = b.ablauf->phase(r.phase))
            setzeZielangaben(r, *p, 0);
    if (auto eigene = taenzeImAblauf(t, 0, erstes.phase, regeln); !eigene.empty())
        r.taenze = std::move(eigene);
}

Fehlertext baueErsteRunde(Runde &r, const Turnier &t, const Einstiegsangaben &a, const Regelwerk &regeln, const std::string &option)
{
    std::vector<GeplanteRunde> plan;
    if (a.wdsfPlan) {
        plan = wdsfRundenfolge(t, a.paare, a.paare - a.aufDerFlaeche, regeln);
        if (plan.empty())
            return satz("Die Zahl der Freilose passt nicht zum WDSF-Rundenplan. Bitte die bestätigten Freilose prüfen.");
    }
    Schrittziel erstes;
    if (Fehlertext f = bestimmeEinstieg(t, a, regeln, option, erstes))
        return f;
    if (a.wdsfPlan) {
        r.art = plan.front().art;
        r.zuQualifizieren = plan.front().kreuze;
    } else if (erstes.typ == Phasentyp::Auswahl) {
        if (Fehlertext f = setzeAuswahlrunde(r, t, a, erstes, regeln))
            return f;
    } else {
        // Platzierung, oder Sichtung (General Look: Vorrunde ohne Kreuzvorgabe).
        r.art = rundenartDesTyps(erstes.typ, true);
    }
    setzeEinstiegsphase(r, t, std::move(erstes), regeln);
    return std::nullopt;
}

// Prüft und baut die erste Runde, ohne das Turnier zu ändern.
Fehlertext ersteRunde(Runde &r, const Turnier &t, bool nurAnwesende, const Regelwerk &regeln, int manuelleKreuzvorgabe, const std::string &option)
{
    // Ablauf nicht startbar oder von der Engine nicht ausführbar: kein Beginn,
    // kein Rückfall auf Einzel (Regel-Engine Schritt 5).
    if (const std::string sperre = ablaufsperre(t, regeln); !sperre.empty())
        return sperre;
    r.startnummern = starterfeldErsteRunde(t, nurAnwesende, regeln);
    const int aufDerFlaeche = static_cast<int>(r.startnummern.size());
    if (aufDerFlaeche < mindestpaareAmTurniertag(t, regeln))
        return nurAnwesende ? satz("Es braucht mindestens zwei anwesende Paare.")
                            : satz("Es braucht mindestens zwei gemeldete oder anwesende Paare.");
    const Einstiegsangaben a = einstiegsangaben(t, aufDerFlaeche, nurAnwesende, regeln, manuelleKreuzvorgabe);
    if (Fehlertext f = pruefeKreuzvorgabe(t, a, regeln))
        return f;
    return baueErsteRunde(r, t, a, regeln, option);
}

} // namespace

bool legeErsteRundeAn(Turnier &t, bool nurAnwesende, const Regelwerk &regeln,
                      std::string *fehler, int manuelleKreuzvorgabe, const std::string &option)
{
    Runde r;
    if (const Fehlertext f = ersteRunde(r, t, nurAnwesende, regeln, manuelleKreuzvorgabe, option)) {
        if (fehler)
            *fehler = *f;
        return false;
    }
    t.runden.clear();
    t.runden.push_back(r);
    normalisiere(t);
    belegeAjsVor(t, 0, regeln);
    halteSchnappschussFest(t, 0, regeln);
    if (folgeStehtFest(t.runden.front())) // steht fest, muss niemand losen (JMC)
        loseStartfolge(t, 0, 0, {});
    return true;
}

Ablaufentscheidung entscheidungErsteRunde(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    Ablaufentscheidung e;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const int n = static_cast<int>(nummernErsteRunde(t, nurAnwesende).size());
    if (!b.ausfuehrbar() || b.implizit || n < 2)
        return e;
    const Engineschritt s = ersterSchritt(t, regeln, {n, 0, false});
    if (s.art != Schrittart::Entscheidung || s.optionen.empty())
        return e;
    e.noetig = true;
    e.durch = s.durch;
    e.begruendungPflicht = s.begruendungPflicht;
    for (const std::string &o : s.optionen) {
        const Phase *p = b.ablauf->phase(o);
        e.optionen.push_back({o, p && !p->name.empty() ? p->name : o});
    }
    return e;
}

Ablaufentscheidung offeneEntscheidung(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    Ablaufentscheidung e;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return e;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar() || b.implizit) // Einzel (Schema 1): nie
        return e;
    Schrittanfrage a;
    a.runde = ri;
    a.paare = anzahl;
    const Engineschritt s = naechsterSchritt(t, regeln, a);
    if (s.art != Schrittart::Entscheidung || s.optionen.empty())
        return e; // ohne Optionen: Schnitt der Turnierleitung wie bisher (Zahl der Paare)
    e.noetig = true;
    e.phase = s.phase;
    if (const Phase *p = b.ablauf->phase(s.phase))
        e.phaseName = p->name;
    e.durch = s.durch;
    e.begruendungPflicht = s.begruendungPflicht;
    for (const std::string &o : s.optionen) {
        const Phase *p = b.ablauf->phase(o);
        e.optionen.push_back({o, p && !p->name.empty() ? p->name : o});
    }
    return e;
}

namespace {

bool legeNaechsteRundeAnMit(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                            std::string *fehler, const std::string &option);

} // namespace

bool legeNaechsteRundeAn(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                         std::string *fehler)
{
    return legeNaechsteRundeAnMit(t, ri, anzahl, art, regeln, fehler, {});
}

bool legeNaechsteRundeNachEntscheidungAn(Turnier &t, int ri, int anzahl, const std::string &option,
                                         const std::string &begruendung, const std::string &jetzt,
                                         const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Ablaufentscheidung e = offeneEntscheidung(t, ri, anzahl, regeln);
    if (!e.noetig)
        return nicht(satz("Nach dieser Runde ist keine Entscheidung der Turnierleitung vorgesehen."));
    std::string name;
    for (const auto &[id, n] : e.optionen)
        if (id == option)
            name = n;
    if (name.empty())
        return nicht(satz("Die gewählte Option steht bei dieser Entscheidung nicht zur Wahl."));
    const bool leer = begruendung.find_first_not_of(" \t\r\n") == std::string::npos;
    if (e.begruendungPflicht && leer)
        return nicht(satz("Diese Entscheidung braucht eine Begründung."));
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const Phase *ziel = b.ablauf ? b.ablauf->phase(option) : nullptr;
    const Rundenart art = rundenartDesTyps(ziel ? ziel->typ : Phasentyp::Auswahl, false);
    const std::string nach = rundenName(t, ri);
    const bool ok = istAjsRunde(t.runden[static_cast<std::size_t>(ri)])
                        ? legeFolgerundeNachAjsAn(t, ri, anzahl, art, regeln, fehler, option)
                        : legeNaechsteRundeAnMit(t, ri, anzahl, art, regeln, fehler, option);
    if (!ok)
        return false;
    std::string text = satz("Nach %1 (%2 weiter): %3 gewählt", nach, anzahl, name);
    if (!e.durch.empty())
        text += satz(" (zuständig: %1)", e.durch);
    if (!leer)
        text += satz(". Begründung: %1", begruendung);
    vermerke(t, jetzt, "Entscheidung", text);
    return true;
}

namespace {

bool legeNaechsteRundeAnMit(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln,
                            std::string *fehler, const std::string &option)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return nicht(satz("Keine Vor- oder Zwischenrunde gewählt."));
    if (folgtHoffnungsrunde(t, ri))
        return nicht(satz("Nach dieser Runde ist eine Hoffnungsrunde angelegt. Erst zurücknehmen, dann ohne sie weiter."));
    if (folgtKleinesFinale(t, ri))
        return nicht(satz("Nach dieser Runde sind Kleines und Großes Finale angelegt. Erst zurücknehmen, dann ohne sie weiter."));
    if (anzahl < mindestschnitt(t, t.runden[static_cast<size_t>(ri)]))
        return nicht(satz("Die nächste Runde braucht mindestens zwei Paare."));
    const bool mehrheit = nachMehrheit(t, ri, regeln);
    const std::vector<int> ms = mehrheit ? schnittanalyse(t, ri, regeln).basis.moeglicheSchnitte
                                         : werteKreuzrunde(t, ri, regeln).ergebnis.moeglicheSchnitte;
    if (std::find(ms.begin(), ms.end(), anzahl) == ms.end())
        return nicht(satz("%1 Paare sind kein möglicher Schnitt (Kreuzgleichheit).", anzahl));
    // Zielphase aus dem Ablauf (Regel-Engine Schritt 5). Die Rundenart des
    // Aufrufers ist die Wahl der Turnierleitung; die Engine bildet sie auf die
    // Phase ab (Einzel: Endrunde → „endrunde“, sonst „zwischenrunde“).
    // Entscheidung der Turnierleitung mit Optionen (Schema 2): nur über
    // legeNaechsteRundeNachEntscheidungAn (Begründung, Vermerk), nie still.
    if (option.empty()) {
        if (const Ablaufentscheidung e = offeneEntscheidung(t, ri, anzahl, regeln); e.noetig)
            return nicht(
                satz("Nach dieser Runde verlangt der Ablauf eine Entscheidung der Turnierleitung%1 zwischen %2 Möglichkeiten.",
                     (e.durch.empty() ? std::string() : " (" + e.durch + ")"), e.optionen.size()));
    }
    Schrittanfrage anfrage;
    anfrage.runde = ri;
    anfrage.paare = anzahl;
    // Mehrheit: die Zahl entscheidet, welche Phasen folgen; ein Wunsch nach der
    // Rundenart würde das Kleine Finale abschneiden.
    const bool mitZielzahl = zielzahlphase(t, ri, regeln) != nullptr;
    if (mitZielzahl) // nach der Vorrunde des Diamond Cups scheidet niemand aus, auch nicht über das Netz
        for (const Schnittoption &o : schnittanalyse(t, ri, regeln).optionen)
            if (o.paare == anzahl && o.zulaessigkeit == Zulaessigkeit::Unzulaessig)
                return nicht(o.begruendung);
    if (!mehrheit && !mitZielzahl)
        anfrage.wunsch = phasentypDerArt(art);
    anfrage.option = option;
    const Engineschritt schritt = naechsterSchritt(t, regeln, anfrage);
    if (schritt.art != Schrittart::Phase)
        return nicht(schritt.fehler.empty() ? satz("Der Ablauf sieht nach dieser Runde keine weitere Runde vor.")
                                            : schritt.fehler);
    const Schrittziel &zielphase = schritt.ziele.front();
    const bool platzierung = zielphase.typ == Phasentyp::Platzierung;
    if (schritt.ziele.size() > 1 && !platzierung)
        return nicht(satz("Der Ablauf sieht parallele Auswahlphasen vor; das kann der geführte Ablauf nicht."));
    if (nachWdsfPlan(t, regeln)) {
        const Schnittanalyse analyse = schnittanalyse(t, ri, regeln);
        const Rundenziel ziel = platzierung ? Rundenziel::Endrunde : Rundenziel::Zwischenrunde;
        bool nurHinweis = false;
        const auto gruende = pruefeSchnittwahl(analyse, anzahl, ziel, &nurHinweis);
        if (!gruende.empty() && !nurHinweis)
            return nicht(gruende.front());
    }
    if (platzierung) {
        // Sternchenpaare steigen nur in Zwischenrunden ein (F I 4.2.4.1); stehen
        // noch welche aus, fielen sie mit einer Endrunde aus dem Ergebnis.
        if (const auto offen = offeneSternchenpaare(t, regeln, ri); !offen.empty()) {
            std::vector<std::string> nr;
            for (int n : offen)
                nr.push_back(std::to_string(n));
            return nicht(satz("Es stehen noch Sternchenpaare aus (%1); sie sind für eine Zwischenrunde gesetzt. Die nächste "
                              "Runde muss eine Zwischenrunde sein.",
                              verbinde(nr, ", ")));
        }
    }
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
    const Runde &vorher = t.runden[static_cast<size_t>(ri)];
    std::vector<Runde> neueRunden;
    for (const Schrittziel &z : inTanzfolge(schritt.ziele)) {
        Runde neu;
        neu.art = bezug.implizit ? art : rundenartDesTyps(z.typ, false);
        // Feld wie bisher (Freilose, Sternchenpaare, Reihenfolge der Kreuzsummen);
        // gleich dem Feld der Engine für „gewaehlte“ (einzel-tso-schnitt@1).
        neu.startnummern = mehrheit || schritt.ziele.size() > 1 ? z.starter : folgefeld(t, ri, anzahl, regeln);
        // Beide Verlierer des Halbfinales sind ausgefallen: kein Battle um Platz 3, das um Platz 1 folgt trotzdem.
        if (vorher.begegnungen && schritt.ziele.size() > 1 && neu.startnummern.empty())
            continue;
        const Phase *phase = bezug.ablauf && !bezug.implizit ? bezug.ablauf->phase(z.phase) : nullptr;
        if (const int soll = phase ? mindestStarter(*phase) : 1; static_cast<int>(neu.startnummern.size()) < soll)
            return nicht(satz("%1 braucht mindestens %2 Starter.", z.name, soll));
        if (!platzierung) {
            const int eigene = phase ? kreuzvorgabeDerPhase(*phase, static_cast<int>(neu.startnummern.size()), t.turnierform, verlangteStarter(t, ri)) : 0;
            neu.zuQualifizieren = eigene > 0 ? eigene
                                             : zielgroesseFolgerunde(t, ri, static_cast<int>(neu.startnummern.size()), regeln);
        }
        // Eingabeart der Vorrunde übernehmen. Gewertet wird vom Wertungsgericht des Turniers
        // (leere Liste): Ersatz und Ausfall gelten damit auch hier (setzeWertungsrichter).
        neu.eingabeart = platzierung ? Eingabeart::Einzelkreuze : vorher.eingabeart;
        // Wer die Kreuze nach jedem Tanz holt, holt auch die Plätze so.
        neu.maske = platzierung && vorher.maske != Eingabemaske::Tanz ? Eingabemaske::Zettel : vorher.maske;
        setzePhase(neu, z, ri);
        setzeRundenangaben(neu, t, regeln);
        if (phase)
            setzeZielangaben(neu, *phase, ri + 1);
        // Dieselbe Phase noch einmal (weitere Zwischenrunde nach Entscheidung der Turnierleitung): eigener Name.
        if ((mehrheit || mitZielzahl) && !platzierung && phase && !phase->wiederholbar && z.phase == vorher.phase)
            neu.bezeichnung = satz("%1. Zwischenrunde", ri + 1);
        if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
            neu.taenze = std::move(eigene);
        // WDSF HB 1.22: Wer sich trotz Rückzug qualifiziert, steht mit Rückzug vor der Runde im neuen Feld (wie bei AJS).
        if (verbandDesTurniers(t) == Verband::WDSF)
            for (const Rundenausfall &x : vorher.ausfaelle)
                if (x.art != Ausfallart::Disqualifikation
                    && std::find(neu.startnummern.begin(), neu.startnummern.end(), x.startnummer) != neu.startnummern.end())
                    neu.ausfaelle.push_back({x.startnummer, 0, x.art, x.entschuldigt, x.begruendung, {}});
        neueRunden.push_back(std::move(neu));
    }
    if (neueRunden.empty())
        return nicht(satz("Für die nächste Runde ist kein Starter übrig."));
    t.runden[static_cast<size_t>(ri)].schnitt = anzahl;
    // Spätere Runden fallen weg: Runde `ri` ist wieder offen (Rücknahme, Schritt 6).
    // Schema 2: eine vom Ablauf gesetzte Phase bleibt (Schritt 8, Kleinfund 5c).
    if (ri + 1 < static_cast<int>(t.runden.size()) && !phaseVomAblaufGesetzt(t, ri, regeln))
        gibPhaseFrei(t.runden[static_cast<size_t>(ri)]);
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.insert(t.runden.end(), neueRunden.begin(), neueRunden.end());
    normalisiere(t);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        belegeAjsVor(t, i, regeln);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        halteSchnappschussFest(t, i, regeln);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i)
        if (folgeStehtFest(t.runden[static_cast<std::size_t>(i)]))
            loseStartfolge(t, i, 0, {});
    return true;
}

} // namespace

int offeneAnwesenheiten(const Turnier &t, const Regelwerk &regeln)
{
    const auto feld = starterfeldErsteRunde(t, false, regeln); // aufsteigend
    return static_cast<int>(std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        return startet(m) && m.anwesenheit == Anwesenheit::Offen && std::binary_search(feld.begin(), feld.end(), m.startnummer);
    }));
}

Rundenart zielFuerSchnitt(const Turnier &t, int ri, int paare, const Regelwerk &regeln)
{
    // Engine (Schritt 5): Auswahlbaustein der Phase (Einzel: einzel-tso-schnitt@1,
    // beste Einstufung der Schnittanalyse, ohne Einstufung Entscheidung)
    // und `weiter`. Ohne Zielphase (Entscheidung, Fehler) wie bisher die Faustregel.
    Schrittanfrage a;
    a.runde = ri;
    a.paare = paare;
    const Engineschritt s = naechsterSchritt(t, regeln, a);
    if (s.art == Schrittart::Phase && !s.ziele.empty())
        return rundenartDesTyps(s.ziele.front().typ, false);
    // Keine feste 6 (Review-Fund 3): Grenze aus der Regeldatei.
    return paare <= regeln.regeln.runden.endrundePaare ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
}

} // namespace tz
