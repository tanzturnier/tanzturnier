// Wortlaut, Reihenfolge und Felder dessen, was der geführte Ablauf (kern/ablauf.h) meldet: Hindernis vor „Weiter“,
// Hinweise je Schritt und vor dem Start, Fehlertexte beim Anlegen der Runden, Zeilen der Qualifikation; dazu was die
// Eingriffe in das laufende Turnier (Gericht, Rückzug, weggelassener Tanz) ändern. Festgehalten
// vor dem Aufteilen von ablauf.cpp; alle Daten sind erfunden.
#include "daten/speicher.h"
#include "testregelwerk.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/eingabemaske.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <QtTest>

#include <functional>
#include <string>
#include <vector>

using namespace tz;

namespace {

using Aufbau = std::function<void(Veranstaltung &, Turnier &)>;
struct Fall {
    const char *name;
    Aufbau aufbau;
    const char *erwartet;
};

// Zehn Wertungsrichter A bis J, Turnierleiter (1), Beisitzer (2) und Chairperson (3).
Veranstaltung veranstaltung(Turnier t, int paare, int wr)
{
    Veranstaltung v;
    v.titel = "Testball";
    v.datumVon = "2027-03-06";
    v.funktionaere = {{1, "Turnierleiter", "Erika Muster", {}, {}}, {2, "Beisitzer", "Max Probe", {}, {}}, {3, "Chairperson", "Kim Beispiel", {}, {}}};
    for (int i = 0; i < 10; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = "WR " + w.kennung;
        w.verein.name = "Verein " + w.kennung;
        v.wertungsrichter.push_back(w);
        if (i < wr)
            t.wertungsrichterIds.push_back(w.id);
    }
    t.id = 1;
    t.titel = "Testturnier";
    t.datum = "2027-03-06";
    t.uhrzeit = "14:00";
    t.rollen.turnierleiterId = 1;
    t.rollen.beisitzerIds = {2};
    t.rollen.chairmanId = 3;
    for (int i = 1; i <= paare; ++i) {
        Starter s;
        s.id = i;
        s.partner.vorname = "Paul" + std::to_string(i);
        s.partnerin.vorname = "Paula" + std::to_string(i);
        s.verein.name = "TSC Erfunden";
        v.starter.push_back(s);
        Meldung m;
        m.starterId = i;
        m.startnummer = i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(std::move(t));
    return v;
}

// Offenes Turnier der Hauptgruppe S Standard, wie das Regelwerk es vorsieht.
Veranstaltung dtv(int paare, int wr = 5)
{
    Turnier t;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "S";
    t.turnierart = "Standard";
    t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
    return veranstaltung(t, paare, wr);
}

Veranstaltung wdsf(const std::string &art, const std::string &form, int paare, int wr)
{
    Turnier t;
    t.wettbewerbsart = art;
    t.turnierform = form;
    t.zulassung = "WDSF";
    t.startgruppe = "Adult";
    t.turnierart = "Latein";
    Veranstaltung v = veranstaltung(t, paare, wr);
    Turnier &neu = v.turniere[0];
    if (const Wettbewerbsart *w = regelnDesTurniers(v, neu).wettbewerbsart(art))
        neu.taenze = w->taenzeFuer(t.turnierart, "", t.startgruppe);
    return v;
}

Veranstaltung taf(const std::string &art, int paare, int wr)
{
    Turnier t;
    t.verband = "TAF";
    t.wettbewerbsart = art;
    t.turnierform = "RT";
    t.startgruppe = "Hauptklasse";
    t.taenze = {"Discofox"};
    return veranstaltung(t, paare, wr);
}

Ablaufkontext kontext(const Veranstaltung &v, const Turnier &t)
{
    Ablaufkontext k;
    k.wettbewerbsart = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
    if (k.wettbewerbsart)
        k.sollWertungsrichter = k.wettbewerbsart->sollWertungsrichter(t.turnierform);
    return k;
}

void stelle(Turnier &t, Ablaufschritt s, int ri = -1)
{
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = s;
    t.ablauf.runde = ri;
}

Runde &legeAn(Veranstaltung &v, Turnier &t, Ablaufschritt s)
{
    std::string f;
    if (!legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &f))
        qFatal("%s", f.c_str());
    stelle(t, s, 0);
    return t.runden.front();
}

Runde &naechste(Veranstaltung &v, Turnier &t, int anzahl, Rundenart art, Ablaufschritt s)
{
    std::string f;
    if (!legeNaechsteRundeAn(t, static_cast<int>(t.runden.size()) - 1, anzahl, art, regelnDesTurniers(v, t), &f))
        qFatal("%s", f.c_str());
    stelle(t, s, static_cast<int>(t.runden.size()) - 1);
    return t.runden.back();
}

void lose(const Turnier &t, Runde &r)
{
    r.auslosung.herkunft = Losherkunft::Extern;
    r.auslosung.gruppen.assign(effektiveTaenze(t, r).size(), {r.startnummern});
}

// Die ersten `zettel` Wertungsrichter kreuzen in jedem Tanz die ersten `n` Starter.
void kreuze(const Turnier &t, Runde &r, int n, std::size_t zettel)
{
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (std::size_t w = 0; w < zettel && w < tanz[s].size(); ++w)
                tanz[s][w] = static_cast<int>(s) < n ? 1 : 0;
    r.erfassteZettel.assign(t.wertungsrichterIds.begin(), t.wertungsrichterIds.begin() + static_cast<std::ptrdiff_t>(zettel));
    r.zettelstandBekannt = true;
}

// Die ersten `zettel` Wertungsrichter werten die Starter in der Folge des Felds.
void plaetze(const Turnier &t, Runde &r, std::size_t zettel)
{
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (std::size_t w = 0; w < zettel && w < tanz[s].size(); ++w)
                tanz[s][w] = static_cast<int>(s) + 1;
    r.erfassteZettel.assign(t.wertungsrichterIds.begin(), t.wertungsrichterIds.begin() + static_cast<std::ptrdiff_t>(zettel));
    r.zettelstandBekannt = true;
}

void ajsWerte(const Turnier &t, Runde &r, std::size_t richter)
{
    r.ajs.toleranz = 100;
    for (std::size_t s = 0; s < r.startnummern.size(); ++s)
        for (std::size_t w = 0; w < richter; ++w)
            setzeAjsWertung(r.ajs, 0, r.startnummern[s], t.wertungsrichterIds[w], 900 - 25 * static_cast<int>(s), 900 - 25 * static_cast<int>(s));
}

// Vorrunde mit 14 Paaren, vollständig gewertet: Nr. 1 bis `zuQualifizieren` mit allen Kreuzen, der Rest ohne.
Runde &gewerteteVorrunde(Veranstaltung &v, Turnier &t, Ablaufschritt s)
{
    Runde &r = legeAn(v, t, s);
    lose(t, r);
    kreuze(t, r, r.zuQualifizieren, t.wertungsrichterIds.size());
    r.beendet = "2027-03-06T15:00:00";
    return r;
}

// Endrunde mit sechs Paaren, in der zwei sich den ersten Platz teilen.
Runde &endrundeMitZweiSiegern(Veranstaltung &v, Turnier &t)
{
    Runde &r = legeAn(v, t, Ablaufschritt::Endrundenergebnis);
    t.taenze = {"Langsamer Walzer", "Tango"};
    normalisiere(t);
    plaetze(t, r, t.wertungsrichterIds.size());
    for (int &w : r.wertungen[1][0])
        w = 2;
    for (int &w : r.wertungen[1][1])
        w = 1;
    return r;
}

// WDSF, zwölf Paare, sechs Plätze im Finale: Nr. 5 bis 8 stehen gleich, die Chairperson entscheidet.
Runde &finalschnittMitGleichstand(Veranstaltung &v)
{
    v = wdsf("Einzel", "WDSF Open", 12, 9);
    Turnier &t = v.turniere[0];
    Runde &r = legeAn(v, t, Ablaufschritt::Qualifikation);
    kreuze(t, r, 4, 9);
    for (std::size_t s = 4; s < 8; ++s)
        r.wertungen[0][s][0] = 1;
    r.beendet = "2027-03-06T13:27:00";
    return r;
}

// Meisterschaft der Regionalligen JMC: Ergebnis der Endrunde, vier Anwärter der Relegation schieden gleich aus.
void relegation(Veranstaltung &v)
{
    Turnier x;
    x.wettbewerbsart = "FormationJMC";
    x.turnierform = "DM";
    x.startgruppe = "Hauptgruppe";
    x.taenze = {"Vortrag"};
    v = veranstaltung(x, 12, 5);
    Turnier &t = v.turniere[0];
    Runde &r = legeAn(v, t, Ablaufschritt::Wertung);
    kreuze(t, r, 6, 5);
    plaetze(t, naechste(v, t, 6, Rundenart::Endrunde, Ablaufschritt::Endrundenergebnis), 5);
    t.relegation = {3, 7, 9, 12};
}

const char *artName(Hindernisart a)
{
    return a == Hindernisart::Keins ? "Keins" : a == Hindernisart::Wartet ? "Wartet" : "Blockiert";
}

// Alle sieben Felder, je Zeile eines.
std::string alsText(const Hindernis &h)
{
    static const char *const einheit[] = {"Paare", "Zettel", "Kreuzsummen", "Taenze"};
    return std::string(artName(h.art)) + "\ntext: " + h.text + "\nstand: " + h.stand + "\nzahl: " + std::to_string(h.ist) + "/" + std::to_string(h.soll)
           + " " + einheit[static_cast<int>(h.einheit)] + "\nrest: " + h.rest;
}

std::string zeilenweise(const std::vector<std::string> &l)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : "\n") + x;
    return s;
}

// --- Hindernis vor „Weiter“ -------------------------------------------------------

const std::vector<Fall> &hindernisse()
{
    using S = Ablaufschritt;
    static const std::vector<Fall> l{
        // Vor jedem Schritt
        {"ausgefallen", [](auto &, Turnier &t) { stelle(t, S::Checkin); t.ablauf.zustand = Ablaufzustand::Ausgefallen; }, R"(Blockiert
text: Das Turnier fällt aus.
stand: 
zahl: 0/0 Zettel
rest: Das Turnier fällt aus.)"},
        {"mit anderem Turnier kombiniert", [](Veranstaltung &v, Turnier &t) {
            Turnier f;
            f.id = 2;
            f.titel = "Führendes";
            f.kombination.mitTurnierIds = {t.id};
            v.turniere.push_back(f);
        }, R"(Blockiert
text: Mit „Führendes“ kombiniert: gemeinsam getanzt wird dort, die Plätze kommen aus dem Teilergebnis.
stand: 
zahl: 0/0 Zettel
rest: Mit „Führendes“ kombiniert: gemeinsam getanzt wird dort, die Plätze kommen aus dem Teilergebnis.)"},
        // Prüfung
        {"Prüfung: DTV in Ordnung", [](auto &, auto &) {}, R"(Keins
text: 
stand: Wertungsrichter, Tänze und Turnierleiter sind festgelegt
zahl: 0/0 Zettel
rest: )"},
        {"Prüfung: WDSF in Ordnung", [](Veranstaltung &v, auto &) { v = wdsf("Einzel", "WDSF Open", 20, 9); }, R"(Keins
text: 
stand: Wertungsrichter, Tänze und Chairperson sind festgelegt
zahl: 0/0 Zettel
rest: )"},
        {"Prüfung: TAF in Ordnung", [](Veranstaltung &v, auto &) { v = taf("Discofox", 6, 5); }, R"(Keins
text: 
stand: Wertungsrichter, Tänze und Supervisor sind festgelegt
zahl: 0/0 Zettel
rest: )"},
        {"Prüfung: Fehler vor fehlender Eingabe", [](auto &, Turnier &t) { t.taenze.clear(); t.rollen.turnierleiterId = 0; }, R"(Blockiert
text: Keine Tänze festgelegt.
stand: 
zahl: 0/0 Zettel
rest: Keine Tänze festgelegt.)"},
        {"Prüfung: nur Turnierleiter fehlt", [](auto &, Turnier &t) { t.rollen.turnierleiterId = 0; }, R"(Wartet
text: Kein Turnierleiter benannt.
stand: 
zahl: 0/0 Zettel
rest: Kein Turnierleiter benannt.)"},
        // Check-in
        {"Check-in: alle da", [](auto &, Turnier &t) { stelle(t, S::Checkin); }, R"(Keins
text: 
stand: 6 von 6 Paaren anwesend
zahl: 6/6 Paare
rest: )"},
        {"Check-in: zwei offen", [](auto &, Turnier &t) {
            stelle(t, S::Checkin);
            t.meldungen[0].anwesenheit = t.meldungen[1].anwesenheit = Anwesenheit::Offen;
        }, R"(Keins
text: 
stand: 4 von 6 Paaren anwesend, 2 offen
zahl: 4/6 Paare
rest: Noch 2 offen)"},
        {"Check-in: zu wenige gemeldet vor Wertungsgericht", [](auto &, Turnier &t) {
            stelle(t, S::Checkin);
            t.meldungen.resize(1);
            t.wertungsrichterIds.resize(2);
        }, R"(Blockiert
text: Weniger als zwei gemeldete Paare.
stand: 1 von 1 Paaren anwesend
zahl: 1/1 Paare
rest: Weniger als zwei gemeldete Paare.)"},
        {"Check-in: Wertungsgericht vor Anwesenheit", [](auto &, Turnier &t) {
            stelle(t, S::Checkin);
            for (Meldung &m : t.meldungen)
                m.anwesenheit = Anwesenheit::Offen;
            t.wertungsrichterIds.resize(2);
        }, R"(Blockiert
text: Es braucht mindestens drei Wertungsrichter.
stand: 0 von 6 Paaren anwesend
zahl: 0/6 Paare
rest: Es braucht mindestens drei Wertungsrichter.)"},
        {"Check-in: nur einer da", [](auto &, Turnier &t) {
            stelle(t, S::Checkin);
            for (std::size_t i = 1; i < t.meldungen.size(); ++i)
                t.meldungen[i].anwesenheit = Anwesenheit::Offen;
        }, R"(Wartet
text: 1 von 6 Paaren anwesend – mindestens zwei anwesende Paare nötig.
stand: 1 von 6 Paaren anwesend
zahl: 1/6 Paare
rest: Mindestens zwei anwesende Paare nötig.)"},
        {"Check-in: TAF, niemand da", [](Veranstaltung &v, auto &) {
            v = taf("Discofox", 3, 5);
            stelle(v.turniere[0], S::Checkin);
            for (Meldung &m : v.turniere[0].meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        }, R"(Wartet
text: 0 von 3 Paaren anwesend – mindestens ein anwesendes Paar nötig.
stand: 0 von 3 Paaren anwesend
zahl: 0/3 Paare
rest: 0 von 3 Paaren anwesend – mindestens ein anwesendes Paar nötig.)"},
        {"Check-in: Meldungen noch im Partnerturnier", [](Veranstaltung &v, Turnier &t) {
            stelle(t, S::Checkin);
            t.meldungen[0].anwesenheit = Anwesenheit::Offen;
            t.kombination.mitTurnierIds = {2};
            Turnier p = t;
            p.id = 2;
            p.kombination = {};
            p.meldungen.resize(1);
            v.turniere.push_back(p);
        }, R"(Keins
text: 
stand: 5 von 6 Paaren anwesend, 1 offen; 1 Meldung steht noch im Partnerturnier
zahl: 5/6 Paare
rest: 5 von 6 Paaren anwesend, 1 offen; 1 Meldung steht noch im Partnerturnier)"},
        // Rundenermittlung
        {"Runde: nicht angelegt", [](auto &, Turnier &t) { stelle(t, S::Rundenermittlung, 0); }, R"(Blockiert
text: Die Runde ist noch nicht angelegt.
stand: 
zahl: 0/0 Zettel
rest: Die Runde ist noch nicht angelegt.)"},
        {"Runde: Wertungsrichter vor Tänzen", [](Veranstaltung &v, Turnier &t) {
            legeAn(v, t, S::Rundenermittlung);
            t.wertungsrichterIds.resize(2);
            t.taenze.clear();
        }, R"(Blockiert
text: Es braucht mindestens drei Wertungsrichter.
stand: 
zahl: 0/0 Zettel
rest: Es braucht mindestens drei Wertungsrichter.)"},
        {"Runde: Tänze vor Losung", [](Veranstaltung &v, Turnier &t) { v = dtv(14); legeAn(v, v.turniere[0], S::Rundenermittlung); v.turniere[0].taenze.clear(); (void)t; }, R"(Blockiert
text: Die Runde hat keine Tänze.
stand: 
zahl: 0/0 Zettel
rest: Die Runde hat keine Tänze.)"},
        {"Runde: Kreuzvorgabe fehlt, Losung auch", [](Veranstaltung &v, auto &) { v = dtv(14); legeAn(v, v.turniere[0], S::Rundenermittlung).zuQualifizieren = 0; }, R"(Wartet
text: Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht.
stand: 
zahl: 0/0 Zettel
rest: Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht.)"},
        {"Runde: Kreuzvorgabe zu groß, Losung fehlt", [](Veranstaltung &v, auto &) { v = dtv(14); legeAn(v, v.turniere[0], S::Rundenermittlung).zuQualifizieren = 14; }, R"(Blockiert
text: Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht.
stand: 
zahl: 0/0 Zettel
rest: Kreuzvorgabe (Paare der nächsten Runde) fehlt oder passt nicht.)"},
        {"Runde: keine Auslosung", [](Veranstaltung &v, auto &) { v = dtv(14); legeAn(v, v.turniere[0], S::Rundenermittlung); }, R"(Wartet
text: Es liegt keine Auslosung vor.
stand: 
zahl: 0/0 Zettel
rest: Es liegt keine Auslosung vor.)"},
        {"Runde: Auslosung ohne das letzte Paar", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = legeAn(v, v.turniere[0], S::Rundenermittlung);
            lose(v.turniere[0], r);
            r.auslosung.gruppen[0][0].pop_back();
        }, R"(Blockiert
text: Die Auslosung passt nicht zum Starterfeld.
stand: 
zahl: 0/0 Zettel
rest: Die Auslosung passt nicht zum Starterfeld.)"},
        {"Runde: ausgelost", [](Veranstaltung &v, auto &) { v = dtv(14); lose(v.turniere[0], legeAn(v, v.turniere[0], S::Rundenermittlung)); }, R"(Keins
text: 
stand: Auslosung liegt vor
zahl: 0/0 Zettel
rest: )"},
        {"Runde: ohne Check-in hält die Losung nicht auf", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            legeAn(v, v.turniere[0], S::Rundenermittlung);
            for (Meldung &m : v.turniere[0].meldungen)
                m.anwesenheit = Anwesenheit::Offen;
        }, R"(Keins
text: 
stand: Noch nicht ausgelost
zahl: 0/0 Zettel
rest: )"},
        {"Runde: Endrunde braucht keine Auslosung", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung); }, R"(Keins
text: 
stand: Keine Auslosung nötig
zahl: 0/0 Zettel
rest: )"},
        {"Vorträge: Startfolge fehlt", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung).einzelvortrag = true; }, R"(Wartet
text: Die Startfolge ist noch nicht gelost.
stand: 
zahl: 0/0 Zettel
rest: Die Startfolge ist noch nicht gelost.)"},
        {"Vorträge: Startfolge passt nicht", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.einzelvortrag = true;
            lose(t, r);
            r.auslosung.gruppen[0][0].pop_back();
        }, R"(Blockiert
text: Die Startfolge passt nicht zum Starterfeld.
stand: 
zahl: 0/0 Zettel
rest: Die Startfolge passt nicht zum Starterfeld.)"},
        {"Vorträge: Startfolge liegt vor", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.einzelvortrag = true;
            loseStartfolge(t, 0, 7, {});
        }, R"(Keins
text: 
stand: Startfolge liegt vor
zahl: 0/0 Zettel
rest: )"},
        {"Solotänze: nicht gelost", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung).solotaenze = {"Langsamer Walzer"}; }, R"(Wartet
text: Die Startfolge der Solotänze ist noch nicht gelost.
stand: 
zahl: 0/0 Zettel
rest: Die Startfolge der Solotänze ist noch nicht gelost.)"},
        {"Solotänze: passen nicht", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.solotaenze = {"Langsamer Walzer"};
            r.auslosung.herkunft = Losherkunft::Extern;
            r.auslosung.gruppen = {{{1, 2}}};
        }, R"(Blockiert
text: Die Startfolge der Solotänze passt nicht zum Starterfeld.
stand: 
zahl: 0/0 Zettel
rest: Die Startfolge der Solotänze passt nicht zum Starterfeld.)"},
        {"Solotänze: gelost", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.solotaenze = {"Langsamer Walzer"};
            loseSolofolgen(t, r, 7, {});
        }, R"(Keins
text: 
stand: Startfolge der Solotänze liegt vor
zahl: 0/0 Zettel
rest: )"},
        {"Duelle: nicht gelost", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.verfahren = Wertungsverfahren::Ajs;
            r.duell = true;
        }, R"(Wartet
text: Die Duelle sind noch nicht gelost.
stand: 
zahl: 0/0 Zettel
rest: Die Duelle sind noch nicht gelost.)"},
        {"Duelle: passen nicht", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Rundenermittlung);
            r.verfahren = Wertungsverfahren::Ajs;
            r.duell = true;
            lose(t, r);
        }, R"(Blockiert
text: Die Auslosung der Duelle passt nicht zum Starterfeld.
stand: 
zahl: 0/0 Zettel
rest: Die Auslosung der Duelle passt nicht zum Starterfeld.)"},
        {"WR-Gruppen: nicht gelost, Runde auch nicht", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            legeAn(v, v.turniere[0], S::Rundenermittlung).wrGruppen = {{"untere", {}, {}}, {"obere", {}, {}}};
        }, R"(Wartet
text: Es liegt keine Auslosung vor.
stand: 
zahl: 0/0 Zettel
rest: Es liegt keine Auslosung vor.)"},
        {"WR-Gruppen: nicht gelost", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung).wrGruppen = {{"untere", {}, {}}, {"obere", {}, {}}}; }, R"(Wartet
text: Die WR-Gruppen sind noch nicht gelost.
stand: 
zahl: 0/0 Zettel
rest: Die WR-Gruppen sind noch nicht gelost.)"},
        {"Partner: nicht gelost, Runde auch nicht", [](Veranstaltung &v, auto &) { v = taf("Discofox Jack & Jill Leader", 14, 5); legeAn(v, v.turniere[0], S::Rundenermittlung); }, R"(Wartet
text: Die Partner sind noch nicht gelost.
stand: 
zahl: 0/0 Zettel
rest: Die Partner sind noch nicht gelost.)"},
        {"Partner: passen nicht", [](Veranstaltung &v, auto &) {
            v = taf("Discofox Jack & Jill Leader", 14, 5);
            legeAn(v, v.turniere[0], S::Rundenermittlung).partner = {{{1, 99}}};
        }, R"(Blockiert
text: Die Partner passen nicht mehr zu den Antretenden, bitte neu losen.
stand: 
zahl: 0/0 Zettel
rest: Die Partner passen nicht mehr zu den Antretenden, bitte neu losen.)"},
        // Wertung, Kreuze
        {"Wertung: nicht angelegt", [](auto &, Turnier &t) { stelle(t, S::Wertung, 0); }, R"(Blockiert
text: Die Runde ist noch nicht angelegt.
stand: 
zahl: 0/0 Zettel
rest: Die Runde ist noch nicht angelegt.)"},
        {"Wertung: zu wenige Wertungsrichter", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Wertung); t.wertungsrichterIds.resize(2); }, R"(Blockiert
text: Es braucht mindestens drei Wertungsrichter.
stand: 
zahl: 0/0 Zettel
rest: Es braucht mindestens drei Wertungsrichter.)"},
        {"Kreuze: zwei Zettel von fünf", [](Veranstaltung &v, auto &) { v = dtv(14); Turnier &t = v.turniere[0]; kreuze(t, legeAn(v, t, S::Wertung), 10, 2); }, R"(Wartet
text: 2 von 5 Zetteln erfasst – 3 fehlen noch.
stand: 2 von 5 Zetteln erfasst
zahl: 2/5 Zettel
rest: Noch 3 offen)"},
        {"Kreuze: ein Zettel fehlt", [](Veranstaltung &v, auto &) { v = dtv(14); Turnier &t = v.turniere[0]; kreuze(t, legeAn(v, t, S::Wertung), 10, 4); }, R"(Wartet
text: 4 von 5 Zetteln erfasst – 1 fehlt noch.
stand: 4 von 5 Zetteln erfasst
zahl: 4/5 Zettel
rest: Noch 1 offen)"},
        {"Kreuze: fertig", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            kreuze(t, r, r.zuQualifizieren, 5);
        }, R"(Keins
text: 
stand: 5 von 5 Zetteln erfasst
zahl: 5/5 Zettel
rest: )"},
        {"Kreuze: abweichende Zahl", [](Veranstaltung &v, auto &) { v = dtv(14); Turnier &t = v.turniere[0]; kreuze(t, legeAn(v, t, S::Wertung), 3, 5); }, R"(Keins
text: 
stand: 5 von 5 Zetteln erfasst · 5 davon mit abweichender Kreuzzahl
zahl: 5/5 Zettel
rest: 5 davon mit abweichender Kreuzzahl)"},
        {"Kreuze: Zettelstand unbekannt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            kreuze(t, r, 8, 5);
            r.erfassteZettel.clear();
            r.zettelstandBekannt = false;
            r.beendet = "2027-03-06T15:00:00";
        }, R"(Keins
text: 
stand: 
zahl: 0/0 Zettel
rest: )"},
        {"Kreuze: keine Paare", [](Veranstaltung &v, auto &) { v = dtv(14); legeAn(v, v.turniere[0], S::Wertung).startnummern.clear(); }, R"(Blockiert
text: Die Runde hat keine Paare.
stand: 0 von 5 Zetteln erfasst
zahl: 0/5 Zettel
rest: Die Runde hat keine Paare.)"},
        {"Kreuze: keine Wertungsrichter", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            kreuze(t, r, 8, 5);
            t.wertungsrichterIds.clear();
        }, R"(Blockiert
text: Der Runde sind keine Wertungsrichter zugeteilt.
stand: 
zahl: 0/0 Zettel
rest: Der Runde sind keine Wertungsrichter zugeteilt.)"},
        {"Kreuze je Tanz: einer von fünf", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            r.maske = Eingabemaske::Tanz;
            kreuze(t, r, r.zuQualifizieren, 5);
            r.erfassteZettel.clear();
            for (int id : t.wertungsrichterIds)
                r.erfassteTanzzettel.push_back({id, "Langsamer Walzer"});
        }, R"(Wartet
text: 1 von 5 Tänzen erfasst – 4 fehlen noch.
stand: 1 von 5 Tänzen erfasst
zahl: 1/5 Taenze
rest: Noch 4 offen)"},
        {"Kreuze je Tanz: abweichende Zahl", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            r.maske = Eingabemaske::Tanz;
            kreuze(t, r, 3, 5);
        }, R"(Keins
text: 
stand: 5 von 5 Tänzen erfasst · 5 davon mit abweichender Kreuzzahl
zahl: 5/5 Taenze
rest: 5 davon mit abweichender Kreuzzahl)"},
        {"Kreuzsummen: eine von vierzehn", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = legeAn(v, v.turniere[0], S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen.assign(14, -1);
            r.kreuzsummen[0] = 5;
        }, R"(Wartet
text: Noch 13 Kreuzsummen offen.
stand: 1 von 14 Kreuzsummen erfasst
zahl: 1/14 Kreuzsummen
rest: Noch 13 Kreuzsummen offen.)"},
        {"Kreuzsummen: fertig", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = legeAn(v, v.turniere[0], S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen.assign(14, 5);
        }, R"(Keins
text: 
stand: 14 von 14 Kreuzsummen erfasst
zahl: 14/14 Kreuzsummen
rest: )"},
        {"Summenzettel: falsche Summe nicht bestätigt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = legeAn(v, v.turniere[0], S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.maske = Eingabemaske::Summenzettel;
            r.kreuzsummen.assign(14, 5);
            for (int nr : r.startnummern)
                r.zettelsummen.push_back({1, nr, 3});
        }, R"(Wartet
text: 0 von 5 Zetteln erfasst – 5 fehlen noch.
stand: 0 von 5 Zetteln erfasst
zahl: 0/5 Zettel
rest: Noch 5 offen)"},
        // Wertung, Plätze und absolute Wertung
        {"Plätze: zwei Zettel von fünf", [](Veranstaltung &v, Turnier &t) { plaetze(t, legeAn(v, t, S::Wertung), 2); }, R"(Wartet
text: 2 von 5 Zetteln erfasst – 3 fehlen noch.
stand: 2 von 5 Zetteln erfasst
zahl: 2/5 Zettel
rest: Noch 3 offen)"},
        {"Plätze: fertig", [](Veranstaltung &v, Turnier &t) { plaetze(t, legeAn(v, t, S::Wertung), 5); }, R"(Keins
text: 
stand: 5 von 5 Zetteln erfasst
zahl: 5/5 Zettel
rest: )"},
        {"Plätze: doppelter Platz vor fehlenden Zetteln", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Wertung);
            plaetze(t, r, 2);
            r.wertungen[0][1][0] = 1;
        }, R"(Wartet
text: 1 von 5 Zetteln erfasst. Zettel A, Langsamer Walzer – Platz 1 doppelt, Platz 2 fehlt.
stand: 1 von 5 Zetteln erfasst
zahl: 1/5 Zettel
rest: Zettel A, Langsamer Walzer – Platz 1 doppelt, Platz 2 fehlt)"},
        {"Plätze: doppelter Platz, alle Zettel da", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Wertung);
            plaetze(t, r, 5);
            r.wertungen[0][1][0] = 1;
        }, R"(Blockiert
text: 4 von 5 Zetteln erfasst. Zettel A, Langsamer Walzer – Platz 1 doppelt, Platz 2 fehlt.
stand: 4 von 5 Zetteln erfasst
zahl: 4/5 Zettel
rest: Zettel A, Langsamer Walzer – Platz 1 doppelt, Platz 2 fehlt)"},
        {"Plätze je Tanz: noch keiner", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Wertung).maske = Eingabemaske::Tanz; }, R"(Wartet
text: 0 von 5 Tänzen erfasst – 5 fehlen noch.
stand: 0 von 5 Tänzen erfasst
zahl: 0/5 Taenze
rest: Noch 5 offen)"},
        {"Absolute Wertung: Festlegung fehlt", [](Veranstaltung &v, auto &) { v = wdsf("Synchro Small Team", "WDSF WM", 6, 10); legeAn(v, v.turniere[0], S::Wertung); }, R"(Wartet
text: AJS-Festlegung unvollständig: Toleranz für diese Runde nicht gewählt (Pflichtauswahl).
stand: 
zahl: 0/10 Zettel
rest: AJS-Festlegung unvollständig: Toleranz für diese Runde nicht gewählt (Pflichtauswahl).)"},
        {"Absolute Wertung: fünf von zehn Zetteln", [](Veranstaltung &v, auto &) {
            v = wdsf("Synchro Small Team", "WDSF WM", 6, 10);
            Turnier &t = v.turniere[0];
            ajsWerte(t, legeAn(v, t, S::Wertung), 5);
        }, R"(Wartet
text: Finale: 5 von 10 Zetteln erfasst. Offen: Vortrag.
stand: 
zahl: 5/10 Zettel
rest: Offen: Vortrag.)"},
        {"Absolute Wertung: zwei Zettel fehlen", [](Veranstaltung &v, auto &) {
            v = wdsf("Synchro Small Team", "WDSF WM", 6, 10);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            ajsWerte(t, r, 8);
            r.zettelstandBekannt = true; // sonst stünde vorher kein Stand da
        }, R"(Wartet
text: Finale: 8 von 10 Zetteln erfasst. Offen: Vortrag (I, J).
stand: 
zahl: 8/10 Zettel
rest: Offen: Vortrag (I, J).)"},
        {"Absolute Wertung: fertig", [](Veranstaltung &v, auto &) {
            v = wdsf("Synchro Small Team", "WDSF WM", 6, 10);
            Turnier &t = v.turniere[0];
            ajsWerte(t, legeAn(v, t, S::Wertung), 10);
        }, R"(Keins
text: 
stand: 10 von 10 Zetteln erfasst
zahl: 10/10 Zettel
rest: )"},
        // Qualifikation
        {"Qualifikation: Endrunde", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Qualifikation); }, R"(Blockiert
text: Keine Kreuzrunde.
stand: 
zahl: 0/0 Zettel
rest: Keine Kreuzrunde.)"},
        {"Qualifikation: Zahl nicht gewählt", [](Veranstaltung &v, auto &) { v = dtv(14); gewerteteVorrunde(v, v.turniere[0], S::Qualifikation); }, R"(Wartet
text: Die Paarzahl der nächsten Runde ist nicht gewählt.
stand: 
zahl: 0/0 Zettel
rest: Die Paarzahl der nächsten Runde ist nicht gewählt.)"},
        {"Qualifikation: Kreuzgleichheit mit Ausweg", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = gewerteteVorrunde(v, v.turniere[0], S::Qualifikation);
            r.schnitt = r.zuQualifizieren - 1;
        }, R"(Blockiert
text: 11 Paare sind wegen Kreuzgleichheit nicht möglich. Unter „Nächste Runde“ eine andere Zahl wählen, zum Beispiel 12.
stand: 
zahl: 0/0 Zettel
rest: 11 Paare sind wegen Kreuzgleichheit nicht möglich. Unter „Nächste Runde“ eine andere Zahl wählen, zum Beispiel 12.)"},
        {"Qualifikation: Zahl nicht zulässig", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = gewerteteVorrunde(v, v.turniere[0], S::Qualifikation);
            for (int w = 0; w < 5; ++w)
                for (std::size_t s = 2; s < 14; ++s)
                    r.wertungen[0][s][static_cast<std::size_t>(w)] = s < 8 && w < 4 ? 1 : 0;
            r.schnitt = 2;
        }, R"(Blockiert
text: Diese Paarzahl ist nach dem Regelwerk nicht zulässig. Zulässig: 12, 14.
stand: 
zahl: 0/0 Zettel
rest: Diese Paarzahl ist nach dem Regelwerk nicht zulässig. Zulässig: 12, 14.)"},
        {"Qualifikation: gewählt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Runde &r = gewerteteVorrunde(v, v.turniere[0], S::Qualifikation);
            r.schnitt = r.zuQualifizieren;
        }, R"(Keins
text: 
stand: 12 Paare kommen weiter
zahl: 0/0 Zettel
rest: )"},
        {"Qualifikation: Begründung fehlt", [](Veranstaltung &v, auto &) { finalschnittMitGleichstand(v).schnitt = 8; }, R"(Wartet
text: Die Entscheidung braucht eine Begründung für den Turnierbericht.
stand: 
zahl: 0/0 Zettel
rest: Die Entscheidung braucht eine Begründung für den Turnierbericht.)"},
        {"Qualifikation: Begründung liegt vor", [](Veranstaltung &v, auto &) {
            Runde &r = finalschnittMitGleichstand(v);
            r.schnitt = 8;
            r.schnittBegruendung = "erfunden";
        }, R"(Keins
text: 
stand: 8 Paare kommen weiter
zahl: 0/0 Zettel
rest: )"},
        {"Qualifikation: Aufsteiger nicht gewählt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            gewerteteVorrunde(v, v.turniere[0], S::Qualifikation).direktWeiter = {20, 21};
        }, R"(Wartet
text: Die Zahl der Aufsteiger ist nicht gewählt.
stand: 
zahl: 0/0 Zettel
rest: Die Zahl der Aufsteiger ist nicht gewählt.)"},
        {"Qualifikation: Hoffnungsrunde angelegt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            gewerteteVorrunde(v, t, S::Qualifikation);
            naechste(v, t, t.runden[0].zuQualifizieren, Rundenart::Zwischenrunde, S::Qualifikation);
            t.runden[1].startnummern = {9, 10, 11, 12};
            t.runden[1].direktWeiter = {1, 2, 3, 4, 5, 6, 7, 8};
            t.ablauf.runde = 0;
        }, R"(Keins
text: 
stand: 8 direkt weiter, 4 in der Hoffnungsrunde
zahl: 0/0 Zettel
rest: )"},
        // Endrundenergebnis
        {"Ergebnis: Vorrunde", [](Veranstaltung &v, auto &) { v = dtv(14); legeAn(v, v.turniere[0], S::Endrundenergebnis); }, R"(Blockiert
text: Keine Endrunde.
stand: 
zahl: 0/0 Zettel
rest: Keine Endrunde.)"},
        {"Ergebnis: Endrunde nicht auswertbar", [](Veranstaltung &v, Turnier &t) { plaetze(t, legeAn(v, t, S::Endrundenergebnis), 2); }, R"(Blockiert
text: Die Endrunde ist nicht auswertbar.
stand: 
zahl: 0/0 Zettel
rest: Die Endrunde ist nicht auswertbar.)"},
        {"Ergebnis: liegt vor", [](Veranstaltung &v, Turnier &t) { plaetze(t, legeAn(v, t, S::Endrundenergebnis), 5); }, R"(Keins
text: 
stand: Das Ergebnis liegt vor
zahl: 0/0 Zettel
rest: )"},
        {"Ergebnis: Platz eins geteilt", [](Veranstaltung &v, Turnier &t) { endrundeMitZweiSiegern(v, t); }, R"(Wartet
text: Platz 1 ist geteilt: Stichrunde noch nicht entschieden.
stand: 
zahl: 0/0 Zettel
rest: Platz 1 ist geteilt: Stichrunde noch nicht entschieden.)"},
        {"Ergebnis: Stichrunde nicht gewertet", [](Veranstaltung &v, Turnier &t) {
            endrundeMitZweiSiegern(v, t);
            Stichrunde s;
            s.zweck = Stichrundenzweck::PlatzEins;
            s.startnummern = {1, 2};
            s.freiePlaetze = 1;
            s.platzVon = 1;
            s.platzBis = 2;
            t.stichrunden.push_back(s);
            normalisiere(t);
        }, R"(Wartet
text: Die Stichrunde ist noch nicht gewertet.
stand: 
zahl: 0/0 Zettel
rest: Die Stichrunde ist noch nicht gewertet.)"},
        {"Ergebnis: Stichrunde überholt", [](Veranstaltung &v, Turnier &t) {
            plaetze(t, legeAn(v, t, S::Endrundenergebnis), 5);
            Stichrunde s;
            s.startnummern = {5, 6};
            s.freiePlaetze = 1;
            s.platzVon = 5;
            s.platzBis = 6;
            t.meisterschaftsplaetze = 5;
            t.stichrunden.push_back(s);
            normalisiere(t);
        }, R"(Wartet
text: Stichrunde zur Meisterschaftsqualifikation: passt nicht mehr zum Ergebnis und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.
stand: 
zahl: 0/0 Zettel
rest: Stichrunde zur Meisterschaftsqualifikation: passt nicht mehr zum Ergebnis und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.)"},
        {"Ergebnis: Sieger disqualifiziert", [](Veranstaltung &v, auto &) {
            v = taf("Discofox", 6, 5);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Endrundenergebnis);
            plaetze(t, r, 5);
            r.ausfaelle.push_back({1, static_cast<int>(effektiveTaenze(t, r).size()), Ausfallart::Disqualifikation, false, "erfunden", {}});
        }, R"(Wartet
text: Der Sieger ist disqualifiziert: Redance um Platz 1 noch nicht angesetzt.
stand: 
zahl: 0/0 Zettel
rest: Der Sieger ist disqualifiziert: Redance um Platz 1 noch nicht angesetzt.)"},
        {"Ergebnis: Relegation nicht angesetzt", [](Veranstaltung &v, auto &) { relegation(v); }, R"(Wartet
text: Die Relegation ist nicht eindeutig: Platzierungsrunde noch nicht angesetzt.
stand: 
zahl: 0/0 Zettel
rest: Die Relegation ist nicht eindeutig: Platzierungsrunde noch nicht angesetzt.)"},
        {"Ergebnis: Qualifikation nicht eindeutig", [](Veranstaltung &v, auto &) {
            relegation(v);
            v.turniere[0].turnierform = "RM";
            v.turniere[0].meisterschaftsplaetze = 7;
        }, R"(Wartet
text: Die Qualifikation ist nicht eindeutig: Platzierungsrunde um Platz 7.–12. noch nicht angesetzt.
stand: 
zahl: 0/0 Zettel
rest: Die Qualifikation ist nicht eindeutig: Platzierungsrunde um Platz 7.–12. noch nicht angesetzt.)"},
        // Turnierende
        {"Ende: abgeschlossen", [](auto &, Turnier &t) { stelle(t, S::Turnierende); t.ablauf.zustand = Ablaufzustand::Abgeschlossen; }, R"(Blockiert
text: Das Turnier ist abgeschlossen.
stand: 
zahl: 0/0 Zettel
rest: Das Turnier ist abgeschlossen.)"},
        {"Ende: Unterlagen fehlen", [](Veranstaltung &v, Turnier &t) { Runde &r = legeAn(v, t, S::Turnierende); plaetze(t, r, 5); r.beendet = "2027-03-06T15:00:00"; }, R"(Wartet
text: 4 Punkte vor dem Abschluss offen
stand: 4 Punkte vor dem Abschluss offen
zahl: 0/0 Zettel
rest: 4 Punkte vor dem Abschluss offen)"},
        {"Ende: Fehler im Wertungsgericht", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Turnierende);
            plaetze(t, r, 2);
            v.wertungsrichter[1].kennung = "A";
        }, R"(Blockiert
text: 6 Punkte vor dem Abschluss offen, davon 1 Fehler (nicht mehr korrigierbar).
stand: 6 Punkte vor dem Abschluss offen
zahl: 0/0 Zettel
rest: 6 Punkte vor dem Abschluss offen, davon 1 Fehler (nicht mehr korrigierbar).)"},
    };
    return l;
}

// --- Hinweise je Schritt ------------------------------------------------------------

// Sechs Paare in der Endrunde, fünf Wertungsrichter mit unterscheidbaren Plätzen.
Runde &verschiedenePlaetze(Veranstaltung &v, Turnier &t)
{
    t.taenze = {"Tango"};
    Runde &r = legeAn(v, t, Ablaufschritt::Wertung);
    for (auto &tanz : r.wertungen)
        for (std::size_t s = 0; s < tanz.size(); ++s)
            for (std::size_t w = 0; w < tanz[s].size(); ++w)
                tanz[s][w] = static_cast<int>((s + w) % tanz.size()) + 1;
    r.erfassteZettel = t.wertungsrichterIds;
    r.zettelstandBekannt = true;
    return r;
}

const std::vector<Fall> &hinweisfaelle()
{
    using S = Ablaufschritt;
    static const std::vector<Fall> l{
        {"Prüfung: ohne Auffälligkeit", [](auto &, auto &) {}, R"()"},
        {"Prüfung: wie vor dem Start", [](auto &, Turnier &t) { t.taenze = {"Langsamer Walzer"}; t.rollen.beisitzerIds.clear(); }, R"(Tänze weichen vom Regelwerk ab (S Standard: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep).
Kein Beisitzer benannt.)"},
        {"Check-in: Aufsteiger, früher Beginn", [](Veranstaltung &v, Turnier &t) {
            stelle(t, S::Checkin);
            Turnier niedriger = t;
            niedriger.id = 2;
            niedriger.startklasse = "A";
            niedriger.ablauf = {};
            v.turniere.push_back(niedriger);
            v.turniere[0].meldungen[0].sonderstart = Sonderstart::Aufsteiger;
            v.turniere[0].meldungen[1].sonderstart = Sonderstart::MittanzenderSieger;
        }, R"(Nr. 1 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse A (Nr. 1): dort aus dem Turnier nehmen (TSO F I 6.6).
Nr. 2 startet hier als mittanzender Sieger und steht noch im Turnier der niedrigeren Klasse A (Nr. 2): dort aus dem Turnier nehmen (TSO F I 6.6).
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung des Turnierleiters, bitte vermerken.)"},
        {"Wertung: vorläufig gesperrt", [](Veranstaltung &v, Turnier &t) { verschiedenePlaetze(v, t); v.starter[2].gesperrt = true; }, R"(Nr. 3 ist vorläufig gesperrt: öffentlich nicht zu sehen, tanzt nicht weiter.)"},
        {"Check-in: Aufsteiger, aber kein Hinweis nötig", [](Veranstaltung &v, Turnier &t) {
            stelle(t, S::Checkin);
            t.ablauf.zustand = Ablaufzustand::NichtBegonnen;
            t.meldungen[0].sonderstart = Sonderstart::Aufsteiger;
            Turnier u = t;
            u.id = 2;
            u.startklasse = "A";
            u.meldungen[0].sonderstart = Sonderstart::Keine;
            const auto dazu = [&](auto aendere) { Turnier x = u; aendere(x); v.turniere.push_back(x); };
            dazu([](Turnier &x) { x.datum = "2027-03-07"; });
            dazu([](Turnier &x) { x.datum.clear(); });
            dazu([](Turnier &x) { x.startgruppe = "Senioren I"; });
            dazu([](Turnier &x) { x.turnierart = "Latein"; });
            dazu([](Turnier &x) { x.startklasse = "S"; });
            dazu([](Turnier &x) { x.startklasse = "Landesliga"; });
            dazu([](Turnier &x) { x.meldungen.erase(x.meldungen.begin()); });
            dazu([](Turnier &x) { x.meldungen[0].status = Meldestatus::Abgemeldet; });
            dazu([](Turnier &x) { x.meldungen[0].sonderstart = Sonderstart::Aufsteiger; });
            dazu([](Turnier &x) { x.ablauf.zustand = Ablaufzustand::Abgeschlossen; });
        }, R"(Nr. 2: in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen (TSO F I 5.3)
Nr. 3: in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen (TSO F I 5.3)
Nr. 4: in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen (TSO F I 5.3)
Nr. 5: in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen (TSO F I 5.3)
Nr. 6: in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen (TSO F I 5.3)
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung des Turnierleiters, bitte vermerken.)"},
        {"Check-in: Paar mit zwei niedrigeren Klassen", [](Veranstaltung &v, Turnier &t) {
            stelle(t, S::Checkin);
            t.ablauf.zustand = Ablaufzustand::NichtBegonnen;
            Turnier u = t;
            t.meldungen[0].sonderstart = t.meldungen[1].sonderstart = Sonderstart::Aufsteiger;
            u.meldungen[1].startnummer = 78;
            for (const char *klasse : {"B", "A"}) {
                ++u.id;
                u.startklasse = klasse;
                v.turniere.push_back(u);
            }
        }, R"(Nr. 1 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse B (Nr. 1): dort aus dem Turnier nehmen (TSO F I 6.6).
Nr. 1 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse A (Nr. 1): dort aus dem Turnier nehmen (TSO F I 6.6).
Nr. 2 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse B (Nr. 78): dort aus dem Turnier nehmen (TSO F I 6.6).
Nr. 2 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse A (Nr. 78): dort aus dem Turnier nehmen (TSO F I 6.6).
Startnummern passen in der Veranstaltung nicht zusammen: Paul2 / Paula2 hat die Nummern 2, 78. In der Startliste des Turniers ändern oder unter „Starter“ alle neu vergeben.
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung des Turnierleiters, bitte vermerken.)"},
        {"Check-in: in der höheren Klasse als Aufsteiger gemeldet", [](Veranstaltung &v, Turnier &t) {
            stelle(t, S::Checkin);
            t.ablauf.zustand = Ablaufzustand::NichtBegonnen;
            t.startklasse = "A";
            Turnier hoeher = t;
            hoeher.id = 2;
            hoeher.startklasse = "S";
            hoeher.meldungen.resize(2);
            hoeher.meldungen[0].sonderstart = Sonderstart::Aufsteiger;
            hoeher.meldungen[1].sonderstart = Sonderstart::MittanzenderSieger;
            v.turniere.push_back(hoeher);
        }, R"(Nr. 1 ist im Turnier der höheren Klasse S als Aufsteiger gemeldet: hier aus dem Turnier nehmen (TSO F I 6.6).
Nr. 2 ist im Turnier der höheren Klasse S als mittanzender Sieger gemeldet: hier aus dem Turnier nehmen (TSO F I 6.6).
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung des Turnierleiters, bitte vermerken.)"},
        {"Check-in: WDSF mit Freilosen, früher Beginn", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 30, 9);
            stelle(v.turniere[0], S::Checkin);
            for (std::size_t i = 0; i < 3; ++i)
                v.turniere[0].meldungen[i].gesetztFuerRunde = 2;
            v.turniere[0].meldungen[1].anwesenheit = Anwesenheit::Offen;
        }, R"(WDSF-Turnier: Startnummern müssen zwischen 10 und 999 liegen (WDSF Rules D.4.5). Zu ändern: 1, 2, 3, 4, 5, 6, 7, 8, …. Nächste freie Nummer: 31.
3 Paare haben ein Freilos und steigen erst in der zweiten Runde ein (Startnummern 1, 2, 3).
Das WDSF Competition Management sieht bei 30 Paaren keine Freilose vor.
Noch nicht eingecheckte Paare mit Freilos (2) vor dem Anlegen der zweiten Runde einchecken; sonst fehlen sie dort.
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung der Chairperson, bitte vermerken.)"},
        {"Check-in: WDSF, mehr Freilose als vorgesehen", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 100, 9);
            stelle(v.turniere[0], S::Checkin);
            for (std::size_t i = 0; i < 60; ++i)
                v.turniere[0].meldungen[i].gesetztFuerRunde = 2;
        }, R"(WDSF-Turnier: Startnummern müssen zwischen 10 und 999 liegen (WDSF Rules D.4.5). Zu ändern: 1, 2, 3, 4, 5, 6, 7, 8, …. Nächste freie Nummer: 101.
60 Paare haben ein Freilos und steigen erst in der zweiten Runde ein (Startnummern 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60).
Das WDSF Competition Management sieht bei 100 Paaren höchstens 12 Freilose vor.
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung der Chairperson, bitte vermerken.)"},
        {"Check-in: WDSF ohne Rundentabelle", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 300, 9);
            stelle(v.turniere[0], S::Checkin);
        }, R"(WDSF-Turnier: Startnummern müssen zwischen 10 und 999 liegen (WDSF Rules D.4.5). Zu ändern: 1, 2, 3, 4, 5, 6, 7, 8, …. Nächste freie Nummer: 301.
Für 300 Paare hat die WDSF keine Rundentabelle: Die Rundenfolge ist ein Vorschlag. Von der Runde mit 96 Paaren an tanzen alle; zusätzliche Freilose bestätigt der Sports Director.
Beginn vor der angesetzten Zeit (14:00 Uhr): Entscheidung der Chairperson, bitte vermerken.)"},
        {"Check-in: Sternchenpaare", [](Veranstaltung &v, auto &) {
            v = dtv(40, 7);
            Turnier &t = v.turniere[0];
            t.turnierform = "DM";
            t.startklasse = "S";
            t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
            t.uhrzeit = "13:00";
            stelle(t, S::Checkin);
            t.meldungen[0].gesetztFuerRunde = t.meldungen[1].gesetztFuerRunde = 2;
        }, R"(2 Sternchenpaare tanzen nicht in der Vorrunde und steigen erst in der Zwischenrunde ein, für die sie gesetzt sind (Startnummern 1, 2; TSO F I 4.2.4/4.4.4).)"},
        {"Runde: Pause empfohlen", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            gewerteteVorrunde(v, t, S::Wertung).beendet = "2027-03-06T13:27:00";
            naechste(v, t, t.runden[0].zuQualifizieren, Rundenart::Zwischenrunde, S::Rundenermittlung);
        }, R"(Empfohlen ab 13:37 Uhr (Pause 10 Minuten, TSO F I 6.5.1.4).)"},
        {"Runde: Pause Pflicht", [](Veranstaltung &v, auto &) {
            v = dtv(14, 7);
            Turnier &t = v.turniere[0];
            t.turnierform = "DM";
            gewerteteVorrunde(v, t, S::Wertung).beendet = "2027-03-06T13:27:00";
            naechste(v, t, t.runden[0].zuQualifizieren, Rundenart::Zwischenrunde, S::Rundenermittlung);
        }, R"(Frühestens ab 13:37 Uhr (Pause mindestens 10 Minuten, TSO F I 6.5.1.4).)"},
        {"Kreuze: abweichende Zahl", [](Veranstaltung &v, auto &) { v = dtv(14); Turnier &t = v.turniere[0]; kreuze(t, legeAn(v, t, S::Wertung), 3, 2); }, R"(Kreuzzahl weicht vom Soll 12 ab bei Zettel A, B (wird wie abgegeben gewertet, TSO F I 6.7.3).)"},
        {"Kreuze: WDSF, abweichend und umsetzbar", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 30, 9);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            kreuze(t, r, 3, 2);
            r.ausfaelle.push_back({1, 0, Ausfallart::NichtAngetreten, false, "", {}});
        }, R"(Zettel A, B: Kreuz für ein Paar, das nicht getanzt hat. Es zählt nicht. Die Chairperson kann es beim Erfassen der Wertungen umsetzen lassen („Sonderfall …“, „Kreuze umsetzen …“).
Kreuzzahl weicht vom Soll 24 ab bei Zettel A, B (wird wie abgegeben gewertet).)"},
        {"Plätze: Feld passt nach einer Korrektur nicht", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            gewerteteVorrunde(v, t, S::Wertung);
            t.runden[0].schnitt = t.runden[0].zuQualifizieren;
            Runde &r = naechste(v, t, t.runden[0].zuQualifizieren, Rundenart::Endrunde, S::Wertung);
            r.startnummern.back() = 14;
            r.schrittvermerke = {{1, false}, {2, true}};
            r.ausfaelle.push_back({2, 1, Ausfallart::Disqualifikation, false, "erfunden", {}});
        }, R"(Endrunde: Das Starterfeld passt nach einer Korrektur nicht mehr zum Ergebnis der Runde davor. Mit „Zurück“ bis „Vorrunde“ gehen und dort entscheiden)"},
        {"Absolute Wertung: Vermerke der Runde", [](Veranstaltung &v, auto &) {
            v = wdsf("Synchro Small Team", "WDSF WM", 6, 10);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            ajsWerte(t, r, 10);
            r.schrittvermerke = {{1, false}, {2, false}, {3, true}};
            r.ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, false, "", {}});
        }, R"(Paar 3: Rückzug vor der Runde – letzter Platz der Runde, kein Paar rückt nach (Chairperson's Handbook 1.22).
10 Wertung(en) nach Rückzug bzw. Disqualifikation erfasst – nicht gezählt (Chairperson prüft, HB 1.22).
1 Ausfall/Ausfälle in dieser Runde vermerkt.
Schrittbegrenzung: 2 Verwarnung(en), 1 Disqualifikation(en) in dieser Runde vermerkt.
Schrittbegrenzung: Schrittvermerk ohne vorausgehende Vorrunde oder General Look: eine Schrittkontrolle ist dann nicht vorgesehen (TSO F I 10.1.4))"},
        {"Qualifikation: Gleichstand am Teiler, Folgerunde weicht ab", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            Runde &r = gewerteteVorrunde(v, t, S::Qualifikation);
            const int q = r.zuQualifizieren;
            naechste(v, t, q, Rundenart::Zwischenrunde, S::Qualifikation);
            t.ablauf.runde = 0;
            t.runden[1].startnummern.back() = 14;
            for (auto &tanz : t.runden[0].wertungen)
                tanz[static_cast<std::size_t>(q)] = tanz[0];
            t.runden[0].schnitt = q + 1;
        }, R"(Die schon angelegte nächste Runde hat ein anderes Starterfeld und wird beim Weiter ersetzt.)"},
        {"Qualifikation: Gleichstand am Teiler ohne Vorschrift", [](Veranstaltung &v, auto &) {
            v = dtv(10);
            Turnier &t = v.turniere[0];
            kreuze(t, legeAn(v, t, S::Qualifikation), 9, 5);
        }, R"(Platzgleichheit am Teiler: mehr Paare als vorgesehen können weiterkommen (TSO F I 6.5.4.3).
Die TSO regelt diesen Fall nicht ausdrücklich: der Turnierleiter entscheidet mit Begründung.)"},
        {"Qualifikation: WDSF, Chairperson entscheidet", [](Veranstaltung &v, auto &) { finalschnittMitGleichstand(v); }, R"(Platzgleichheit am Schnitt (WDSF E.8.1.2).
Die Chairperson entscheidet über den Finalschnitt und vermerkt ihre Begründung.)"},
        {"Qualifikation: WDSF, Gleichstand am Schnitt", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 30, 9);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Qualifikation);
            kreuze(t, r, r.zuQualifizieren + 1, 9);
            r.beendet = "2027-03-06T13:27:00";
        }, R"(Platzgleichheit am Schnitt (WDSF E.8.1.2).)"},
        {"Qualifikation: Meisterschaftsplatz geteilt", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            t.turnierform = "LM";
            t.meisterschaftsplaetze = 13;
            Runde &r = gewerteteVorrunde(v, t, S::Qualifikation);
            r.schnitt = r.zuQualifizieren;
        }, R"(Stichrunde wegen Gleichstand über einen Meisterschaftsplatz ist Pflicht (F I 6.5.6.1).)"},
        {"Ergebnis: Platz eins geteilt, noch offen", [](Veranstaltung &v, Turnier &t) { endrundeMitZweiSiegern(v, t); }, R"()"},
        {"Ergebnis: Platz eins bleibt geteilt", [](Veranstaltung &v, Turnier &t) { endrundeMitZweiSiegern(v, t); t.ablauf.platzGeteilt = {1, 2}; }, R"(Platz 1 bleibt geteilt.)"},
        {"Ergebnis: Platz eins auch nach der Stichrunde geteilt", [](Veranstaltung &v, auto &) {
            v = dtv(6, 4);
            Turnier &t = v.turniere[0];
            endrundeMitZweiSiegern(v, t);
            Stichrunde s;
            s.zweck = Stichrundenzweck::PlatzEins;
            s.startnummern = {1, 2};
            s.freiePlaetze = 1;
            s.platzVon = 1;
            s.platzBis = 2;
            s.wertungen = {{{1, 1, 2, 2}, {2, 2, 1, 1}}, {{1, 1, 2, 2}, {2, 2, 1, 1}}};
            t.stichrunden.push_back(s);
        }, R"(Platz 1 bleibt auch nach der Stichrunde geteilt.)"},
        {"Ergebnis: Platz eins durch Stichrunde entschieden", [](Veranstaltung &v, Turnier &t) {
            endrundeMitZweiSiegern(v, t);
            Stichrunde s;
            s.zweck = Stichrundenzweck::PlatzEins;
            s.startnummern = {1, 2};
            s.freiePlaetze = 1;
            s.platzVon = 1;
            s.platzBis = 2;
            s.wertungen = {{{1, 1, 1, 1, 1}, {2, 2, 2, 2, 2}}, {{1, 1, 1, 1, 1}, {2, 2, 2, 2, 2}}};
            t.stichrunden.push_back(s);
        }, R"(Platz 1 war geteilt; durch Stichrunde entschieden.)"},
        {"Ergebnis: hinterer Platz geteilt", [](Veranstaltung &v, Turnier &t) {
            Runde &r = endrundeMitZweiSiegern(v, t);
            plaetze(t, r, 5);
            for (int &w : r.wertungen[1][2])
                w = 4;
            for (int &w : r.wertungen[1][3])
                w = 3;
        }, R"(Mindestens ein Platz ist nach allen Skating-Regeln geteilt.)"},
        {"Ergebnis: TAF, Sieger disqualifiziert", [](Veranstaltung &v, auto &) {
            v = taf("Discofox", 6, 5);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Endrundenergebnis);
            plaetze(t, r, 5);
            r.ausfaelle.push_back({1, static_cast<int>(effektiveTaenze(t, r).size()), Ausfallart::Disqualifikation, false, "erfunden", {}});
        }, R"(Der Sieger ist disqualifiziert: Das Regelwerk sieht einen Redance der beiden Nächsten um Platz 1 vor.)"},
        {"Ergebnis: WDSF, Platz eins geteilt", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 6, 9);
            endrundeMitZweiSiegern(v, v.turniere[0]);
        }, R"(Platz 1 ist geteilt. Gleichstand um Platz 1 nach Skating: Das Regelwerk sieht keine Stichrunde vor; der Platz bleibt geteilt (Entscheidung der Chairperson, Vermerk im Turnierbericht).)"},
        {"Turnierende: Gericht aus einem Verein", [](Veranstaltung &v, Turnier &t) {
            Runde &r = legeAn(v, t, S::Turnierende);
            plaetze(t, r, 5);
            r.beendet = "2027-03-06T15:00:00";
            v.wertungsrichter[1].verein = v.wertungsrichter[0].verein;
        }, R"()"},
    };
    return l;
}

// --- Hinweise vor dem Start -----------------------------------------------------------

// Je Zeile: Startthema, F(ehler) oder W(arnung), z = andere Zahl von Wertungsrichtern als vorgesehen, Text.
const std::vector<Fall> &startfaelle()
{
    static const std::vector<Fall> l{
        {"ohne Auffälligkeit", [](auto &, auto &) {}, R"()"},
        {"Klasse gibt es in der Startgruppe nicht", [](auto &, Turnier &t) { t.startklasse = "X"; }, R"(0W Klasse X ist in der Startgruppe Hauptgruppe nach dem Regelwerk nicht vorgesehen.)"},
        {"falsche Tänze, kein Beisitzer", [](auto &, Turnier &t) {
            t.turnierform = "DM";
            t.taenze = {"SB"};
            t.rollen.beisitzerIds.clear();
        }, R"(1W Tänze weichen vom Regelwerk ab (S Standard: Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep).
7W Kein Beisitzer benannt.)"},
        {"Wertungsgericht und Anwesenheit", [](Veranstaltung &v, Turnier &t) {
            v.wertungsrichter[1].verein = v.wertungsrichter[0].verein;
            t.wertungsrichterIds = {1, 2, 3, 4};
        }, R"(4Fz Wertungsgericht: Gerade Zahl von Wertungsrichtern (4); vorgesehen sind nur ungerade Zahlen (TSO D 8.1.1 bis 8.1.5, 8.1.8)
4Wz Weniger Wertungsrichter (4) als für die Turnierform vorgesehen (5); nur mit Genehmigung nach TSO D 8.1.8, im Turnierbericht vermerken
4F Wertungsgericht: 2 Wertungsrichter aus Verein A (TSO D 8.3.3))"},
        {"JMC: Qualifikation ohne Zahl der Plätze", [](auto &, Turnier &t) {
            t.wettbewerbsart = "FormationJMC";
            t.turnierform = "RM";
            t.startgruppe = "Hauptgruppe";
            t.startklasse.clear();
            t.turnierart = "JMC";
            t.taenze = {"JMC"};
        }, R"(0W Bei den Turnierdaten fehlt, wie viele Plätze zur Deutschen Meisterschaft berechtigen. Ohne diese Zahl erkennt das Programm nicht, ob eine Platzierungsrunde zur Qualifikation nötig ist.
1W Tänze weichen vom Regelwerk ab ( JMC: Vortrag).)"},
        {"JMC: Relegation ohne Startnummern", [](auto &, Turnier &t) {
            t.wettbewerbsart = "FormationJMC";
            t.turnierform = "DM";
            t.startgruppe = "Hauptgruppe";
            t.startklasse.clear();
            t.turnierart = "JMC";
            t.taenze = {"JMC"};
        }, R"(0W Bei dieser Meisterschaft tanzen die Plätze 7 und 8 der 1. Bundesliga und die Plätze 2 und 3 der beiden 2. Bundesligen die Relegation. Ihre Startnummern fehlen noch („Sonderfall …“, „Relegation …“).
1W Tänze weichen vom Regelwerk ab ( JMC: Vortrag).)"},
        {"Formation: andere Form gemeint", [](auto &, Turnier &t) {
            t.wettbewerbsart = "Formation";
            t.turnierform = "LT";
            t.startgruppe = "Hauptgruppe";
            t.startklasse = "1. Bundesliga";
            t.taenze = {"Formation"};
        }, R"(0W Startklasse 1. Bundesliga: Zu prüfen ist, ob die Turnierform „Ligaturnier 1. Bundesliga“ gemeint ist. Dort werten 8 statt 6 Wertungsrichter (TSO D 8.1.9).
1W Tänze weichen vom Regelwerk ab (1. Bundesliga Standard: Vortrag).)"},
        {"WDSF: unbekannte Turnierform", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 20, 3);
            v.turniere[0].turnierform = "Galaball";
        }, R"(0W Die Turnierform „Galaball“ kennt das Regelwerk nicht; die Zahl der Wertungsrichter ist nicht geprüft.
3W WDSF-Turnier: Startnummern müssen zwischen 10 und 999 liegen (WDSF Rules D.4.5). Zu ändern: 1, 2, 3, 4, 5, 6, 7, 8, …. Nächste freie Nummer: 21.)"},
        {"anderes Jahr am Turniertag", [](Veranstaltung &v, Turnier &t) { v.datumVon = "2026-12-30"; t.datum = "2027-01-02"; v.regelwerk.tso = "2026"; }, R"(0W Am Turniertag gilt die TSO 2027, eingestellt ist die TSO 2026. Die Fassung gilt für die ganze Veranstaltung; für eine andere das Turnier in einer eigenen Veranstaltung anlegen.)"},
        {"zwei Nummern für dasselbe Paar, Aufsteiger", [](Veranstaltung &v, Turnier &t) {
            Turnier u = t;
            u.id = 2;
            u.startklasse = "A";
            u.meldungen[0].startnummer = 77;
            t.meldungen[1].sonderstart = Sonderstart::Aufsteiger;
            v.turniere.push_back(u);
        }, R"(2W Nr. 2 startet hier als Aufsteiger und steht noch im Turnier der niedrigeren Klasse A (Nr. 2): dort aus dem Turnier nehmen (TSO F I 6.6).
3W Startnummern passen in der Veranstaltung nicht zusammen: Paul1 / Paula1 hat die Nummern 1, 77. In der Startliste des Turniers ändern oder unter „Starter“ alle neu vergeben.)"},
        {"JMC: mehr Starter als vorgesehen", [](Veranstaltung &v, auto &) {
            v = dtv(16);
            Turnier &t = v.turniere[0];
            t.wettbewerbsart = "FormationJMC";
            t.turnierform = "LT";
            t.startklasse = "Landesliga";
            t.turnierart = "JMC";
            t.taenze = {"Vortrag"};
        }, R"(2W Hauptgruppe Landesliga: 16 am Start, vorgesehen sind höchstens 15 (TSO I 5.3).)"},
        {"zusammen durchzuführende Startgruppen", [](auto &, Turnier &t) { t.startgruppe = "Kinder I"; t.startklasse = "D"; }, R"(0W Kinder I wird zusammen durchgeführt als „Kinder“; getrennt nur mit Genehmigung des LTV auf Antrag (TSO F I 1.7).
1W Tänze weichen vom Regelwerk ab (D Standard: Langsamer Walzer, Tango, Slowfox, Quickstep).)"},
        {"Klasse gibt es nur in einer anderen Form", [](auto &, Turnier &t) { t.startklasse = "E"; }, R"(0W Klasse E der Startgruppe Hauptgruppe ist für die Turnierform OT nach dem Regelwerk nicht vorgesehen.
1W Tänze weichen vom Regelwerk ab (E Standard: Anzahl 1, wählbar Langsamer Walzer, Tango, Wiener Walzer, Slowfox, Quickstep).)"},
        {"Sternchenpaare", [](Veranstaltung &v, auto &) {
            v = dtv(40, 7);
            Turnier &t = v.turniere[0];
            t.turnierform = "DM";
            t.meldungen[0].gesetztFuerRunde = 5;
            t.meldungen[1].gesetztFuerRunde = 2;
        }, R"(2W Tabelle 4.2.4.5 (TSO F I 4.2.4/4.4.4) sieht bei 40 Paaren 8 Paare mit einem Stern vor; gesetzt sind 1. Verbindlich ist die Meldezahl bei der Veröffentlichung (4.2.4.4); bei geteilten Ranglistenplätzen werden alle betroffenen Paare gesetzt (4.2.4.3).
2W 1 Paar ist für eine spätere Runde als die zweite Zwischenrunde gesetzt; die TSO kennt nur einen oder zwei Sterne (F I 4.2.4.1).)"},
    };
    return l;
}

// --- Runden anlegen --------------------------------------------------------------------

// zuschauer > 0: nur Anwesende; ablauf.runde > 0: Kreuzvorgabe von Hand.
const std::vector<Fall> &ersteRundeFaelle()
{
    static const std::vector<Fall> l{
        {"sechs Paare", [](auto &, auto &) {}, R"(angelegt)"},
        {"nur eins gemeldet", [](auto &, Turnier &t) { t.meldungen.resize(1); }, R"(Es braucht mindestens zwei gemeldete oder anwesende Paare.)"},
        {"nur eins anwesend", [](auto &, Turnier &t) {
            for (std::size_t i = 1; i < t.meldungen.size(); ++i)
                t.meldungen[i].anwesenheit = Anwesenheit::Offen;
            t.ablauf.zuschauer = 1;
        }, R"(Es braucht mindestens zwei anwesende Paare.)"},
        {"Freilose passen nicht zum Plan", [](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 20, 9);
            for (std::size_t i = 0; i < 17; ++i)
                v.turniere[0].meldungen[i].gesetztFuerRunde = 2;
        }, R"(Die Zahl der Freilose passt nicht zum WDSF-Rundenplan. Bitte die bestätigten Freilose prüfen.)"},
        {"Regelwerk ohne Rundentabelle", [](Veranstaltung &v, auto &) { v = wdsf("Einzel", "WDSF WM", 2000, 9); }, R"(Rundenfolge und Kreuzvorgabe nach WDSF Competition Rules 2027: für dieses Regelwerk noch nicht umgesetzt (Regeldatei: nichtUmgesetzt).)"},
        {"zu viele Sternchenpaare", [](Veranstaltung &v, auto &) {
            v = dtv(40, 7);
            Turnier &t = v.turniere[0];
            t.turnierform = "DM";
            for (std::size_t i = 0; i < 30; ++i)
                t.meldungen[i].gesetztFuerRunde = 2;
        }, R"(Kreuzvorgabe nach Abzug der 30 Sternchenpaare (TSO F I 6.5.4.7) liegt nicht zwischen 2 und 9. Bitte die gesetzten Paare prüfen.)"},
        {"Sternchenpaar für eine Runde, die es nicht gibt", [](Veranstaltung &v, auto &) {
            v = dtv(40, 7);
            v.turniere[0].turnierform = "DM";
            v.turniere[0].meldungen[0].gesetztFuerRunde = 7;
        }, R"(Sternchenpaare (1) sind für eine Runde gesetzt, die bei 40 Paaren keine Zwischenrunde ist (TSO F I 4.2.4.1: ein Stern = 1., zwei Sterne = 2. Zwischenrunde). Bitte die Markierung in der Startliste prüfen.)"},
    };
    return l;
}

// Aufruf: ablauf.runde, ablauf.zuschauer Paare, in die Endrunde beim Schritt Endrundenergebnis, sonst Zwischenrunde.
const std::vector<Fall> &folgerundeFaelle()
{
    using S = Ablaufschritt;
    const auto ruf = [](Turnier &t, int ri, int anzahl, S s) { stelle(t, s, ri); t.ablauf.zuschauer = anzahl; };
    static const std::vector<Fall> l{
        {"Zwischenrunde", [ruf](Veranstaltung &v, Turnier &t) { const int q = gewerteteVorrunde(v, t, S::Wertung).zuQualifizieren; ruf(t, 0, q, S::Wertung); }, R"(angelegt)"},
        {"keine Runde", [ruf](auto &, Turnier &t) { ruf(t, 0, 8, S::Wertung); }, R"(Keine Vor- oder Zwischenrunde gewählt.)"},
        {"nach der Endrunde", [ruf](Veranstaltung &v, auto &) { v = dtv(6); legeAn(v, v.turniere[0], S::Wertung); ruf(v.turniere[0], 0, 1, S::Wertung); }, R"(Keine Vor- oder Zwischenrunde gewählt.)"},
        {"Hoffnungsrunde vor zu kleiner Zahl", [ruf](Veranstaltung &v, Turnier &t) {
            const int q = gewerteteVorrunde(v, t, S::Wertung).zuQualifizieren;
            naechste(v, t, q, Rundenart::Zwischenrunde, S::Wertung).direktWeiter = {1, 2};
            ruf(t, 0, 1, S::Wertung);
        }, R"(Nach dieser Runde ist eine Hoffnungsrunde angelegt. Erst zurücknehmen, dann ohne sie weiter.)"},
        {"Kleines Finale vor zu kleiner Zahl", [ruf](Veranstaltung &v, Turnier &t) {
            const int q = gewerteteVorrunde(v, t, S::Wertung).zuQualifizieren;
            naechste(v, t, q, Rundenart::Endrunde, S::Wertung).siegerWeiter = true;
            t.runden.push_back(t.runden.back());
            t.runden.back().siegerWeiter = false;
            ruf(t, 0, 1, S::Wertung);
        }, R"(Nach dieser Runde sind Kleines und Großes Finale angelegt. Erst zurücknehmen, dann ohne sie weiter.)"},
        {"ein Paar", [ruf](Veranstaltung &v, Turnier &t) { gewerteteVorrunde(v, t, S::Wertung); ruf(t, 0, 1, S::Wertung); }, R"(Die nächste Runde braucht mindestens zwei Paare.)"},
        {"Kreuzgleichheit", [ruf](Veranstaltung &v, Turnier &t) { gewerteteVorrunde(v, t, S::Wertung); ruf(t, 0, 3, S::Wertung); }, R"(3 Paare sind kein möglicher Schnitt (Kreuzgleichheit).)"},
        {"Sternchenpaare stehen noch aus", [ruf](Veranstaltung &v, auto &) {
            v = dtv(40, 7);
            Turnier &t = v.turniere[0];
            t.turnierform = "DM";
            t.startklasse = "S";
            t.meldungen[0].gesetztFuerRunde = t.meldungen[1].gesetztFuerRunde = 2;
            const int q = gewerteteVorrunde(v, t, S::Wertung).zuQualifizieren;
            ruf(t, 0, q, S::Endrundenergebnis);
        }, R"(Es stehen noch Sternchenpaare aus (1, 2); sie sind für eine Zwischenrunde gesetzt. Die nächste Runde muss eine Zwischenrunde sein.)"},
        {"WDSF: Schnitt nicht vorgesehen", [ruf](Veranstaltung &v, auto &) {
            v = wdsf("Einzel", "WDSF Open", 30, 9);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            kreuze(t, r, 9, 9);
            ruf(t, 0, 9, S::Endrundenergebnis);
        }, R"(Diese Paarzahl ist nach dem Regelwerk nicht zulässig.)"},
        {"Diamond Cup: nach der Vorrunde scheidet niemand aus", [ruf](Veranstaltung &v, auto &) {
            v = dtv(16);
            Turnier &t = v.turniere[0];
            t.turnierform = "SQ";
            t.startgruppe = "Senioren Diamond";
            t.startklasse = "A/S";
            kreuze(t, legeAn(v, t, S::Wertung), 8, 5);
            ruf(t, 0, 8, S::Wertung);
        }, R"(Nach dieser Runde scheidet niemand aus (TSO F I 4.12.3).)"},
    };
    return l;
}

std::string nummern(const std::vector<int> &l)
{
    std::string s;
    for (int n : l)
        s += (s.empty() ? "" : " ") + std::to_string(n);
    return s;
}

std::string alsText(const Runde &r)
{
    return std::string(r.art == Rundenart::Zwischenrunde ? "Zwischenrunde" : istPlatzierungsrunde(r) ? "Endrunde" : "Vorrunde") + ", Starter " + nummern(r.startnummern) + ", Kreuzvorgabe " + std::to_string(r.zuQualifizieren) + ", Eingabeart "
           + std::to_string(static_cast<int>(r.eingabeart)) + ", Maske " + std::to_string(static_cast<int>(r.maske)) + ", Phase " + r.phase + ", aus Runde "
           + std::to_string(r.feldAus.runde) + ", Bezeichnung " + r.bezeichnung + ", Plätze " + std::to_string(r.wertungen.size()) + "x"
           + std::to_string(r.wertungen.empty() ? 0 : r.wertungen[0].size());
}

// --- Eingriffe in das laufende Turnier ----------------------------------------------

using Tat = std::function<std::string(Veranstaltung &, Turnier &)>;
struct Eingriff {
    const char *name;
    Aufbau aufbau;
    Tat tat; // „abgelehnt…“: Das Turnier muss bleiben, wie es war.
    const char *erwartet;
};

const std::string kUm15 = "2027-03-06T15:00:00";

std::string ergebnis(const std::string &fehler) { return fehler.empty() ? "ja" : "abgelehnt: " + fehler; }
std::string ergebnis(bool ok) { return ok ? "ja" : "abgelehnt"; }

template <typename T> std::string verschachtelt(const std::vector<T> &l)
{
    std::string s;
    for (const T &x : l) {
        if constexpr (std::is_same_v<T, int>)
            s += (s.empty() ? "" : " ") + std::to_string(x);
        else
            s += "[" + verschachtelt(x) + "]";
    }
    return s;
}

std::string gruppenText(const std::vector<Wrgruppe> &l)
{
    std::string s;
    for (const Wrgruppe &g : l)
        s += "[" + nummern(g.wertungsrichterIds) + "]";
    return s;
}

// Was die Eingriffe an letzter Runde, Gericht und Vermerken ändern; leere Angaben fehlen.
std::string zustand(const Turnier &t)
{
    std::string s;
    const auto zeile = [&s](const std::string &name, const std::string &x) { s += x.empty() ? "" : "\n" + name + ": " + x; };
    zeile("Gericht", nummern(t.wertungsrichterIds));
    zeile("ausgefallen (AJS)", nummern(t.ablauf.ajsAusgefallen));
    for (const Gerichtswechsel &w : t.ablauf.gerichtswechsel) {
        zeile("Wechsel", std::to_string(w.altId) + "→" + std::to_string(w.neuId) + " ab " + std::to_string(w.abRunde) + ", " + nummern(w.vorher) + " → " + nummern(w.nachher));
        const auto &g = w.gestrichen;
        if (g.runde < 0)
            continue;
        zeile("gestrichen in Runde", std::to_string(g.runde) + (g.erfasst ? ", erfasst" : "") + (g.ajs ? ", AJS" : ""));
        zeile("gestrichene Werte", verschachtelt(g.werte));
        zeile("gestrichene Kreuzsummen", nummern(g.kreuzsummen));
        zeile("gestrichene Lifts", nummern(g.liftPaar));
        zeile("gestrichen aus WR-Gruppen", nummern(g.wrGruppen));
    }
    if (!t.runden.empty()) {
        const Runde &r = t.runden.back();
        s += "\n-- Runde " + std::to_string(t.runden.size() - 1);
        zeile("Starter", nummern(r.startnummern));
        zeile("Tänze", zeilenweise(r.taenze).empty() ? "" : std::to_string(r.taenze.size()) + " ab " + r.taenze.front() + " bis " + r.taenze.back());
        zeile("Tanzwahl", r.tanzwahlVon);
        zeile("Auslosung", verschachtelt(r.auslosung.gruppen));
        zeile("Gericht der Runde", nummern(r.wertungsrichterIds));
        if (!r.wertungen.empty()) {
            const std::string w = verschachtelt(r.wertungen.front());
            zeile("Wertungen", std::to_string(r.wertungen.size()) + "x" + std::to_string(r.wertungen[0].size()) + "x" + std::to_string(r.wertungen[0].empty() ? 0 : r.wertungen[0][0].size())
                                   + (w.find_first_not_of("[0 ]") == std::string::npos ? "" : " " + w));
        }
        zeile("Kreuzsummen", nummern(r.kreuzsummen));
        zeile("Zettel", nummern(r.erfassteZettel));
        for (const Liftwertung &l : r.lifts)
            zeile("Lift", std::to_string(l.startnummer) + " " + l.tanz + " " + std::to_string(l.wertungsrichterId));
        for (const Rundenausfall &a : r.ausfaelle)
            zeile("Ausfall", std::to_string(a.startnummer) + " ab " + std::to_string(a.abTanz) + " Gruppen " + nummern(a.gruppen));
        for (const Nachruecker &n : r.nachgerueckt)
            zeile("nachgerückt", std::to_string(n.startnummer) + " für " + std::to_string(n.fuer));
        zeile("WR-Gruppen", gruppenText(r.wrGruppen));
        zeile("AJS-Gruppen", verschachtelt(r.ajs.gruppen));
        zeile("AJS ausgefallen", nummern(r.ajs.ausgefallen));
        std::vector<int> arten;
        for (const AjsTanzart a : r.ajs.tanzarten)
            arten.push_back(static_cast<int>(a));
        zeile("AJS-Tanzarten", nummern(arten));
    }
    for (const Vermerk &x : t.ablauf.vermerke)
        zeile("Vermerk", x.art + ": " + x.text);
    return s;
}

// WDSF Open mit 20 Paaren in der Vorrunde: fünf Tänze, in jedem andere Gruppen.
Runde &tanzrunde(Veranstaltung &v, bool jeTanz)
{
    v = wdsf("Einzel", "WDSF Open", 20, 9);
    Turnier &t = v.turniere[0];
    Runde &r = legeAn(v, t, Ablaufschritt::Rundenermittlung);
    r.auslosung.herkunft = Losherkunft::Ausgelost;
    r.auslosung.startwert = 7;
    r.auslosung.jeTanz = jeTanz;
    r.auslosung.gruppen.clear();
    for (std::size_t d = 0; d < t.taenze.size(); ++d) {
        std::vector<std::vector<int>> g(2);
        for (const int nr : r.startnummern)
            g[static_cast<std::size_t>(jeTanz ? (nr + static_cast<int>(d) * (nr > 10)) % 2 : nr % 2)].push_back(nr);
        r.auslosung.gruppen.push_back(g);
    }
    return r;
}

Runde &ajsFinale(Veranstaltung &v)
{
    v = wdsf("Synchro Small Team", "WDSF WM", 6, 9);
    Wertungsrichter w = v.wertungsrichter[0];
    w.id = 11;
    v.wertungsrichter.push_back(w);
    return legeAn(v, v.turniere[0], Ablaufschritt::Wertung);
}

bool faelltAus(Turnier &t, int id) { return nimmWertungsrichterHeraus(t, id) && streicheAusLaufenderRunde(t, t.ablauf.runde, id); }
std::string zurueck(Veranstaltung &v, Turnier &t, const std::string &wer = {}) { return ergebnis(nimmGerichtswechselZurueck(v, t, kUm15, "Irrtum", wer)); }

// Endrunde aus der Vorrunde, Nr. 2 zieht zurück; mit Nachrücker 7 oder ohne.
Runde &mitRueckzug(Veranstaltung &v, int nachruecker, bool gelost)
{
    v = dtv(14);
    Turnier &t = v.turniere[0];
    gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation);
    kreuze(t, t.runden[0], 6, 5);
    Runde &r = naechste(v, t, 6, Rundenart::Zwischenrunde, Ablaufschritt::Rundenermittlung);
    if (gelost)
        r.auslosung = {.herkunft = Losherkunft::Ausgelost, .gruppen = Auslosung(5, {{1, 2, 3}, {4, 5, 6}})};
    zieheVorRundeZurueck(t, 1, 2, true, nachruecker);
    return t.runden[1];
}

const std::vector<Eingriff> &eingriffe()
{
    using S = Ablaufschritt;
    static const auto ohne = [](const std::string &tanz, const std::string &wer) { return Tat([=](auto &, Turnier &t) { return ergebnis(lasseTanzWeg(t, 0, tanz, wer)); }); };
    static const Tat streiche3 = [](auto &, Turnier &t) { return ergebnis(nimmWertungsrichterHeraus(t, 3) && streicheAusLaufenderRunde(t, 0, 3)); };
    static const Tat nehmeZurueck = [](Veranstaltung &v, Turnier &t) { return zurueck(v, t); };
    static const auto ersetze = [](int alt, int neu) { return Tat([=](auto &, Turnier &t) { return ergebnis(setzeErsatzwertungsrichter(t, alt, neu, "Chairperson")); }); };
    static const auto rueckzug = [](int nr, bool nurPruefen) { return Tat([=](auto &, Turnier &t) { return ergebnis(nimmRueckzugZurueck(t, 1, nr, nurPruefen)); }); };
    static const std::vector<Eingriff> l{
        // Einen Tanz weglassen
        {"Tanz weglassen: nicht bei DTV", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung); }, ohne("Tango", "Kim"), R"(abgelehnt: Einen Tanz weglassen geht nur bei WDSF-Turnieren mit fünf Tänzen, in einer Vor- oder Zwischenrunde., Turnier unverändert)"},
        {"Tanz weglassen: gehört nicht zum Turnier", [](Veranstaltung &v, auto &) { tanzrunde(v, true); }, ohne("Tango", "Kim"), R"(abgelehnt: Tango gehört nicht zu den Tänzen des Turniers., Turnier unverändert)"},
        {"Tanz weglassen: niemand hat entschieden", [](Veranstaltung &v, auto &) { tanzrunde(v, true); }, ohne("Rumba", ""), R"(abgelehnt: Es fehlt, wer entschieden hat, dass der Tanz wegfällt., Turnier unverändert)"},
        {"Tanz weglassen: Zettel erfasst", [](Veranstaltung &v, auto &) { tanzrunde(v, true).erfassteZettel = {1}; }, ohne("Rumba", "Kim"), R"(abgelehnt: Ein Tanz lässt sich nur weglassen, bevor in der Runde etwas erfasst ist., Turnier unverändert)"},
        {"Tanz weglassen: Runde beendet", [](Veranstaltung &v, auto &) { tanzrunde(v, true).beendet = kUm15; }, ohne("Rumba", "Kim"), R"(abgelehnt: Ein Tanz lässt sich nur weglassen, bevor in der Runde etwas erfasst ist., Turnier unverändert)"},
        {"Tanz weglassen: Ausfall in einem Tanz", [](Veranstaltung &v, auto &) { tanzrunde(v, true).ausfaelle.push_back({3, 2, Ausfallart::Aufgabe, false, "", {}}); }, ohne("Rumba", "Kim"), R"(abgelehnt: Ein Tanz lässt sich nur weglassen, bevor in der Runde etwas erfasst ist., Turnier unverändert)"},
        {"Tanz weglassen: gelost je Tanz, Rückzug davor", [](Veranstaltung &v, auto &) { tanzrunde(v, true).ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, "", {0, 1, 0, 1, 0}}); }, ohne("Rumba", "Kim"), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Tänze: 4 ab Samba bis Jive
Tanzwahl: Kim
Auslosung: [[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]]
Wertungen: 4x20x9
Ausfall: 3 ab 0 Gruppen 0 1 1 0)"},
        {"Tanz weglassen: nicht gelost", [](Veranstaltung &v, auto &) { Runde &r = tanzrunde(v, true); r.auslosung = {}; r.ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, "", {0, 1, 0, 1, 0}}); }, ohne("Jive", "Kim"), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Tänze: 4 ab Samba bis Paso Doble
Tanzwahl: Kim
Wertungen: 4x20x9
Ausfall: 3 ab 0 Gruppen )"},
        {"Tanz weglassen: anderer Tanz, der erste kommt neu gelost zurück", [](Veranstaltung &v, Turnier &) { tanzrunde(v, true).ausfaelle.push_back({3, 0, Ausfallart::NichtAngetreten, true, "", {0, 1, 0, 1, 0}}); lasseTanzWeg(v.turniere[0], 0, "Rumba", "Kim"); }, ohne("Samba", "Kim"), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Tänze: 4 ab Cha-Cha-Cha bis Jive
Tanzwahl: Kim
Auslosung: [[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[5 7 9 11 12 13 14 15 18 19][1 2 3 4 6 8 10 16 17 20]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]]
Wertungen: 4x20x9
Ausfall: 3 ab 0 Gruppen 1 0 1 0)"},
        {"Tanz weglassen: wieder alle, nicht je Tanz gelost", [](Veranstaltung &v, Turnier &) { tanzrunde(v, false); lasseTanzWeg(v.turniere[0], 0, "Jive", "Kim"); }, ohne("", ""), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Auslosung: [[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]]
Wertungen: 5x20x9)"},
        {"Tanz weglassen: geänderte Reihenfolge bleibt", [](Veranstaltung &v, Turnier &) {
            Runde &r = tanzrunde(v, true);
            r.ajs.tanzarten = {AjsTanzart::Solo, AjsTanzart::Gruppe, AjsTanzart::Solo, AjsTanzart::Gruppe, AjsTanzart::Solo};
            setzeTanzfolge(v.turniere[0], 0, {"Jive", "Samba", "Cha-Cha-Cha", "Rumba", "Paso Doble"});
        }, ohne("Cha-Cha-Cha", "Kim"), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Tänze: 4 ab Jive bis Paso Doble
Tanzwahl: Kim
Auslosung: [[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]]
Wertungen: 4x20x9
AJS-Tanzarten: 1 1 1 0)"},
        {"Tanz weglassen: derselbe, jemand anders entscheidet", [](Veranstaltung &v, Turnier &) { tanzrunde(v, true); lasseTanzWeg(v.turniere[0], 0, "Rumba", "Kim"); }, ohne("Rumba", "Alex"), R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20
Tänze: 4 ab Samba bis Jive
Tanzwahl: Alex
Auslosung: [[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[2 4 6 8 10 11 13 15 17 19][1 3 5 7 9 12 14 16 18 20]][[2 4 6 8 10 12 14 16 18 20][1 3 5 7 9 11 13 15 17 19]]
Wertungen: 4x20x9)"},
        // Wertungsrichter ersetzen
        {"Ersatz: schon im Gericht", [](auto &, auto &) {}, ersetze(2, 3), R"(abgelehnt, Turnier unverändert)"},
        {"Ersatz: gleicher Wertungsrichter", [](auto &, auto &) {}, ersetze(2, 2), R"(abgelehnt, Turnier unverändert)"},
        {"Ersatz: niemand gewählt", [](auto &, auto &) {}, ersetze(2, 0), R"(abgelehnt, Turnier unverändert)"},
        {"Ersatz: für jemanden, der nicht wertet", [](auto &, auto &) {}, ersetze(8, 9), R"(abgelehnt, Turnier unverändert)"},
        {"Ersatz: vor dem ersten Zettel", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung).wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}}; }, ersetze(2, 8), R"(ja
Gericht: 1 8 3 4 5
Wechsel: 2→8 ab 0, 1 2 3 4 5 → 1 8 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 5x6x5
WR-Gruppen: [1 8][3 4 5])"},
        {"Ersatz: für einen Ausgefallenen, an seiner Stelle", [](Veranstaltung &v, Turnier &t) {
            legeAn(v, t, S::Rundenermittlung).wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}};
            nimmWertungsrichterHeraus(t, 2);
        }, ersetze(2, 8), R"(ja
Gericht: 1 8 3 4 5
Wechsel: 2→0 ab 0, 1 2 3 4 5 → 1 3 4 5
Wechsel: 2→8 ab 0, 1 3 4 5 → 1 8 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 5x6x5
WR-Gruppen: [1 8][3 4 5])"},
        {"Ersatz: für einen Ausgefallenen, Gruppen aus der Runde davor", [](Veranstaltung &v, auto &) {
            v = dtv(14);
            Turnier &t = v.turniere[0];
            gewerteteVorrunde(v, t, S::Qualifikation).wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}};
            nimmWertungsrichterHeraus(t, 2);
            naechste(v, t, t.runden[0].zuQualifizieren, Rundenart::Zwischenrunde, S::Rundenermittlung).wrGruppen = {{"a", {}, {1}}, {"b", {}, {3, 4, 5}}};
        }, ersetze(2, 8), R"(ja
Gericht: 1 8 3 4 5
Wechsel: 2→0 ab 1, 1 2 3 4 5 → 1 3 4 5
Wechsel: 2→8 ab 1, 1 3 4 5 → 1 8 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6 7 8 9 10 11 12
Wertungen: 5x12x5
WR-Gruppen: [1 8][3 4 5])"},
        {"Ersatz: absolute Wertung, für einen Ausgefallenen", [](Veranstaltung &v, auto &) { ajsFinale(v); nimmWertungsrichterHeraus(v.turniere[0], 4); }, ersetze(4, 11), R"(ja
Gericht: 1 2 3 11 5 6 7 8 9
Wechsel: 4→0 ab 0, 1 2 3 4 5 6 7 8 9 → 1 2 3 4 5 6 7 8 9
Wechsel: 4→11 ab 0, 1 2 3 4 5 6 7 8 9 → 1 2 3 11 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 1x6x9
AJS-Gruppen: [1 3 5 7 9][2 11 6 8]
AJS-Tanzarten: 1)"},
        // Wertungen eines Wertungsrichters streichen
        {"Streichen: Runde fehlt", [](auto &, auto &) {}, [](auto &, Turnier &t) { return ergebnis(streicheAusLaufenderRunde(t, 0, 3)); }, R"(abgelehnt, Turnier unverändert)"},
        {"Streichen: wertet die Runde nicht", [](Veranstaltung &v, Turnier &t) { verschiedenePlaetze(v, t); }, [](auto &, Turnier &t) { return ergebnis(streicheAusLaufenderRunde(t, 0, 8)); }, R"(abgelehnt, Turnier unverändert)"},
        {"Streichen: nur noch drei", [](Veranstaltung &v, Turnier &t) { t.wertungsrichterIds = {1, 2, 3}; verschiedenePlaetze(v, t); }, [](auto &, Turnier &t) { return ergebnis(streicheAusLaufenderRunde(t, 0, 3)); }, R"(abgelehnt, Turnier unverändert)"},
        {"Streichen: Plätze, Lifts, Gruppen", [](Veranstaltung &v, Turnier &t) {
            Runde &r = verschiedenePlaetze(v, t);
            r.lifts = {{1, "Tango", 3}, {2, "Tango", 4}, {5, "Tango", 3}};
            r.wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}};
        }, streiche3, R"(ja
Gericht: 1 2 4 5
Wechsel: 3→0 ab 1, 1 2 3 4 5 → 1 2 4 5
gestrichen in Runde: 0, erfasst
gestrichene Werte: [3 4 5 6 1 2]
gestrichene Lifts: 1 5
gestrichen aus WR-Gruppen: 1
-- Runde 0
Starter: 1 2 3 4 5 6
Gericht der Runde: 1 2 4 5
Wertungen: 1x6x4 [1 2 4 5][2 3 5 6][3 4 6 1][4 5 1 2][5 6 2 3][6 1 3 4]
Zettel: 1 2 4 5
Lift: 2 Tango 4
WR-Gruppen: [1 2][4 5])"},
        {"Streichen: Kreuzsummen", [](Veranstaltung &v, auto &) {
            v = dtv(8);
            Runde &r = legeAn(v, v.turniere[0], S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen = {9, 8, 7, 6, 5, 4, 3, 2};
        }, streiche3, R"(ja
Gericht: 1 2 4 5
Wechsel: 3→0 ab 1, 1 2 3 4 5 → 1 2 4 5
gestrichen in Runde: 0
gestrichene Werte: [0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0]
gestrichene Kreuzsummen: 9 8 7 6 5 4 3 2
-- Runde 0
Starter: 1 2 3 4 5 6 7 8
Gericht der Runde: 1 2 4 5
Wertungen: 5x8x4
Kreuzsummen: -1 -1 -1 -1 -1 -1 -1 -1)"},
        {"Streichen: absolute Wertung", [](Veranstaltung &v, auto &) { ajsFinale(v); }, streiche3, R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
ausgefallen (AJS): 3
Wechsel: 3→0 ab 0, 1 2 3 4 5 6 7 8 9 → 1 2 3 4 5 6 7 8 9
gestrichen in Runde: 0, AJS
-- Runde 0
Starter: 1 2 3 4 5 6
Gericht der Runde: 1 2 3 4 5 6 7 8 9
Wertungen: 1x6x9
AJS-Gruppen: [1 3 5 7 9][2 4 6 8]
AJS ausgefallen: 3
AJS-Tanzarten: 1)"},
        // Ausfall und Ersatz zurücknehmen
        {"Wechsel zurück: keiner da", [](auto &, auto &) {}, nehmeZurueck, R"(abgelehnt, Turnier unverändert)"},
        {"Wechsel zurück: ohne Begründung", [](Veranstaltung &v, Turnier &t) { verschiedenePlaetze(v, t); faelltAus(t, 3); },
         [](Veranstaltung &v, Turnier &t) { return ergebnis(nimmGerichtswechselZurueck(v, t, kUm15, " \t", "Kim")); }, R"(abgelehnt, Turnier unverändert)"},
        {"Wechsel zurück: niemand hat entschieden", [](Veranstaltung &v, Turnier &t) { legeAn(v, t, S::Rundenermittlung); setzeErsatzwertungsrichter(t, 3, 8, "Kim"); }, nehmeZurueck, R"(abgelehnt, Turnier unverändert)"},
        {"Wechsel zurück: Ersatz", [](Veranstaltung &v, Turnier &t) {
            legeAn(v, t, S::Rundenermittlung).wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}};
            setzeErsatzwertungsrichter(t, 3, 8, "Kim");
        }, [](Veranstaltung &v, Turnier &t) { return zurueck(v, t, "Alex"); }, R"(ja
Gericht: 1 2 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 5x6x5
WR-Gruppen: [1 2][3 4 5]
Vermerk: Wertungsgericht: Ersatz von Wertungsrichter C WR C durch H WR H zurückgenommen; das bisherige Wertungsgericht gilt wieder. Entschieden von: Alex. Begründung: Irrtum)"},
        {"Wechsel zurück: gestrichene Plätze, Lifts und Gruppen", [](Veranstaltung &v, Turnier &t) {
            Runde &r = verschiedenePlaetze(v, t);
            r.lifts = {{1, "Tango", 3}, {2, "Tango", 4}, {5, "Tango", 3}};
            r.wrGruppen = {{"a", {}, {1, 2}}, {"b", {}, {3, 4, 5}}};
            faelltAus(t, 3);
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6
Gericht der Runde: 1 2 3 4 5
Wertungen: 1x6x5 [1 2 3 4 5][2 3 4 5 6][3 4 5 6 1][4 5 6 1 2][5 6 1 2 3][6 1 2 3 4]
Zettel: 1 2 4 5 3
Lift: 2 Tango 4
Lift: 1 Tango 3
Lift: 5 Tango 3
WR-Gruppen: [1 2][4 5 3]
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter C WR C zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: inzwischen neue Gruppen und andere Paarfolge", [](Veranstaltung &v, Turnier &t) {
            Runde &r = verschiedenePlaetze(v, t);
            faelltAus(t, 3);
            r.wrGruppen = {{"a", {}, {1, 2, 4}}, {"b", {}, {5}}};
            std::swap(r.startnummern[0], r.startnummern[5]);
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5
-- Runde 0
Starter: 6 2 3 4 5 1
Gericht der Runde: 1 2 3 4 5
Wertungen: 1x6x5 [1 2 2 4 5][2 3 4 5 6][3 4 5 6 1][4 5 6 1 2][5 6 1 2 3][6 1 3 3 4]
Zettel: 1 2 4 5 3
WR-Gruppen: [1 2 4][5 3]
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter C WR C zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: Kreuzsummen gelten wieder", [](Veranstaltung &v, auto &) {
            v = dtv(8);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen = {9, 8, 7, 6, 5, 4, 3, 2};
            faelltAus(t, 3);
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6 7 8
Gericht der Runde: 1 2 3 4 5
Wertungen: 5x8x5
Kreuzsummen: 9 8 7 6 5 4 3 2
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter C WR C zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: Kreuzsummen neu eingeben, es fehlt noch einer", [](Veranstaltung &v, auto &) {
            v = dtv(8);
            Turnier &t = v.turniere[0];
            Runde &r = legeAn(v, t, S::Wertung);
            r.eingabeart = Eingabeart::Kreuzsumme;
            r.kreuzsummen = {9, 8, 7, 6, 5, 4, 3, 2};
            nimmWertungsrichterHeraus(t, 1);
            nimmWertungsrichterHeraus(t, 4);
            streicheAusLaufenderRunde(t, 0, 4);
            streicheAusLaufenderRunde(t, 0, 1);
        }, nehmeZurueck, R"(ja
Gericht: 2 3 4 5
Wechsel: 1→0 ab 1, 1 2 3 4 5 → 2 3 4 5
gestrichen in Runde: 0
gestrichene Werte: [0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0][0 0 0 0 0 0 0 0]
gestrichene Kreuzsummen: -1 -1 -1 -1 -1 -1 -1 -1
-- Runde 0
Starter: 1 2 3 4 5 6 7 8
Gericht der Runde: 2 3 4 5
Wertungen: 5x8x4
Kreuzsummen: -1 -1 -1 -1 -1 -1 -1 -1
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter D WR D zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: Ersatz für einen Ausgefallenen, er fehlt wieder", [](Veranstaltung &v, Turnier &t) {
            legeAn(v, t, S::Rundenermittlung);
            nimmWertungsrichterHeraus(t, 2);
            setzeErsatzwertungsrichter(t, 2, 8, "");
        }, nehmeZurueck, R"(ja
Gericht: 1 3 4 5
Wechsel: 2→0 ab 0, 1 2 3 4 5 → 1 3 4 5
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 5x6x4
Vermerk: Wertungsgericht: Ersatz von Wertungsrichter B WR B durch H WR H zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: absolute Wertung, Ausfall", [](Veranstaltung &v, auto &) { Runde &r = ajsFinale(v); ajsWerte(v.turniere[0], r, 5); faelltAus(v.turniere[0], 4); }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6
Gericht der Runde: 1 2 3 4 5 6 7 8 9
Wertungen: 1x6x9
AJS-Gruppen: [1 3 5 7 9][2 4 6 8]
AJS-Tanzarten: 1
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter D WR D zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: absolute Wertung, Ersatz für einen Ausgefallenen", [](Veranstaltung &v, auto &) {
            ajsFinale(v);
            nimmWertungsrichterHeraus(v.turniere[0], 4);
            setzeErsatzwertungsrichter(v.turniere[0], 4, 11, "");
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
ausgefallen (AJS): 4
Wechsel: 4→0 ab 0, 1 2 3 4 5 6 7 8 9 → 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 1x6x9
AJS-Gruppen: [1 3 5 7 9][2 4 6 8]
AJS ausgefallen: 4
AJS-Tanzarten: 1
Vermerk: Wertungsgericht: Ersatz von Wertungsrichter D WR D durch A WR A zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: absolute Wertung, inzwischen Kreuze", [](Veranstaltung &v, auto &) {
            Runde &r = ajsFinale(v);
            ajsWerte(v.turniere[0], r, 5);
            faelltAus(v.turniere[0], 4);
            r.verfahren = Wertungsverfahren::Kreuze;
            r.ajs = {};
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 1x6x9
Vermerk: Wertungsgericht: Ausfall von Wertungsrichter D WR D zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: Ersatz für einen bei absoluter Wertung Ausgefallenen, inzwischen Kreuze", [](Veranstaltung &v, auto &) {
            Runde &r = ajsFinale(v);
            nimmWertungsrichterHeraus(v.turniere[0], 4);
            setzeErsatzwertungsrichter(v.turniere[0], 4, 11, "");
            r.verfahren = Wertungsverfahren::Kreuze;
            r.ajs = {};
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 5 6 7 8 9
Wechsel: 4→0 ab 0, 1 2 3 4 5 6 7 8 9 → 1 2 3 5 6 7 8 9
-- Runde 0
Starter: 1 2 3 4 5 6
Wertungen: 1x6x8
Vermerk: Wertungsgericht: Ersatz von Wertungsrichter D WR D durch A WR A zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        {"Wechsel zurück: absolute Wertung, Runde nach dem Ersatz angelegt", [](Veranstaltung &v, auto &) {
            Runde &r = ajsFinale(v);
            Turnier &t = v.turniere[0];
            const Runde leer = r;
            ajsWerte(t, r, 9);
            r.beendet = kUm15;
            r.wertungsrichterIds = t.wertungsrichterIds;
            setzeErsatzwertungsrichter(t, 4, 11, "");
            t.runden.push_back(leer);
            t.runden[1].ajs.gruppen = {{1, 3, 11, 7, 9}, {2, 5, 6, 8}}; // anders eingeteilt: zurück zur Runde davor
            t.ablauf.runde = 1;
        }, nehmeZurueck, R"(ja
Gericht: 1 2 3 4 5 6 7 8 9
-- Runde 1
Starter: 1 2 3 4 5 6
Wertungen: 1x6x9
AJS-Gruppen: [1 3 5 7 9][2 4 6 8]
AJS-Tanzarten: 1
Vermerk: Wertungsgericht: Ersatz von Wertungsrichter D WR D durch A WR A zurückgenommen; das bisherige Wertungsgericht gilt wieder. Begründung: Irrtum)"},
        // Rückzug zurücknehmen
        {"Rückzug zurück: Runde fehlt", [](auto &, auto &) {}, rueckzug(2, false), R"(abgelehnt: Runde fehlt, Turnier unverändert)"},
        {"Rückzug zurück: war nicht zurückgezogen", [](Veranstaltung &v, auto &) { mitRueckzug(v, 0, true); }, rueckzug(3, false), R"(abgelehnt: Startnummer fehlt, Turnier unverändert)"},
        {"Rückzug zurück: für den Nachrücker ist etwas erfasst", [](Veranstaltung &v, auto &) { mitRueckzug(v, 7, true).wertungen[0].back()[0] = 1; }, rueckzug(2, false), R"(abgelehnt: Für Nr. 7 (nachgerückt) ist in dieser Runde schon etwas erfasst. Erst die Eingaben zu Nr. 7 löschen., Turnier unverändert)"},
        {"Rückzug zurück: Nachrücker selbst zurückgezogen", [](Veranstaltung &v, auto &) { mitRueckzug(v, 7, true).ausfaelle.push_back({7, 0, Ausfallart::NichtAngetreten, true, "", {}}); }, rueckzug(2, false), R"(abgelehnt: Nr. 7 (nachgerückt) ist selbst ausgefallen. Erst den Rückzug von Nr. 7 zurücknehmen., Turnier unverändert)"},
        {"Rückzug zurück: nur geprüft", [](Veranstaltung &v, auto &) { mitRueckzug(v, 7, true); }, rueckzug(2, true), R"(ja, Turnier unverändert)"},
        {"Rückzug zurück: in die alte Gruppe", [](Veranstaltung &v, auto &) { mitRueckzug(v, 0, true); }, rueckzug(2, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Auslosung: [[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]]
Wertungen: 5x6x5)"},
        {"Rückzug zurück: anstelle des Nachrückers", [](Veranstaltung &v, auto &) { mitRueckzug(v, 7, true); }, rueckzug(2, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Auslosung: [[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]][[1 2 3][4 5 6]]
Wertungen: 5x6x5)"},
        {"Rückzug zurück: nicht gelost", [](Veranstaltung &v, auto &) { mitRueckzug(v, 7, false); }, rueckzug(2, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Wertungen: 5x6x5)"},
        {"Rückzug zurück: inzwischen neu gelost", [](Veranstaltung &v, auto &) { Runde &r = mitRueckzug(v, 0, true); r.auslosung.gruppen.assign(5, {{1, 3, 4}, {5, 6}}); r.ausfaelle[0].gruppen.clear(); }, rueckzug(2, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Auslosung: [[1 3 4][2 5 6]][[1 3 4][2 5 6]][[1 3 4][2 5 6]][[1 3 4][2 5 6]][[1 3 4][2 5 6]]
Wertungen: 5x6x5)"},
        {"Rückzug zurück: Ausfall in einem Tanz", [](Veranstaltung &v, auto &) { Runde &r = mitRueckzug(v, 0, true); r.ausfaelle = {{4, 2, Ausfallart::Aufgabe, false, "", {}}}; }, rueckzug(4, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Auslosung: [[1 3][4 5 6]][[1 3][4 5 6]][[1 3][4 5 6]][[1 3][4 5 6]][[1 3][4 5 6]]
Wertungen: 5x6x5)"},
        {"Rückzug zurück: Startfolge nach Nummern", [](Veranstaltung &v, auto &) { Runde &r = mitRueckzug(v, 0, true); r.einzelvortrag = r.folgeNachNummer = true; loseStartfolge(v.turniere[0], 1, 0, {}); }, rueckzug(2, false), R"(ja
Gericht: 1 2 3 4 5
-- Runde 1
Starter: 1 2 3 4 5 6
Auslosung: [[6][5][4][3][2][1]][[6][5][4][3][2][1]][[6][5][4][3][2][1]][[6][5][4][3][2][1]][[6][5][4][3][2][1]]
Wertungen: 5x6x5)"},
    };
    return l;
}

// Vorrunde mit 14 Paaren, `schnitt` weiter in die Zwischenrunde.
Turnier &mitZwischenrunde(Veranstaltung &v, int schnitt)
{
    v = dtv(14);
    Turnier &t = v.turniere[0];
    gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation);
    t.runden[0].schnitt = schnitt;
    t.runden[0].beendet = kUm15;
    naechste(v, t, schnitt, Rundenart::Zwischenrunde, Ablaufschritt::Rundenermittlung);
    return t;
}

// AJS-Runde mit acht Teams, vier weiter; je niedriger die Nummer, desto besser.
Turnier &ajsZwischenrunde(Veranstaltung &v)
{
    v = wdsf("Synchro Small Team", "WDSF WM", 8, 10);
    Turnier &t = v.turniere[0];
    Runde &r = legeAn(v, t, Ablaufschritt::Qualifikation);
    r.art = Rundenart::Zwischenrunde;
    r.phasentyp = Phasentyp::Auswahl;
    r.zuQualifizieren = r.schnitt = 4;
    r.beendet = kUm15;
    ajsWerte(t, r, 10);
    for (AjsEintrag &x : r.ajs.wertungen)
        x.wert1 = x.wert2 = 900 - 50 * x.startnummer;
    Runde folge = r;
    folge.art = Rundenart::Endrunde;
    folge.phasentyp = Phasentyp::Platzierung;
    folge.beendet.clear();
    folge.startnummern = {1, 2, 3, 4};
    folge.ajs.wertungen.clear();
    t.runden.push_back(folge);
    return t;
}

struct Korrekturfall {
    const char *name;
    Aufbau aufbau;
    int runde;
    bool offen;
};

const std::vector<Korrekturfall> &korrekturfaelle()
{
    static const std::vector<Korrekturfall> l{
        {"keine Folgerunde", [](auto &, auto &) {}, 0, false},
        {"negative Runde", [](Veranstaltung &v, auto &) { mitZwischenrunde(v, 12); }, -1, false},
        {"passt", [](Veranstaltung &v, auto &) { mitZwischenrunde(v, 12); }, 0, false},
        {"anderes Feld", [](Veranstaltung &v, auto &) { mitZwischenrunde(v, 12).runden[1].startnummern.back() = 14; }, 0, true},
        {"anderes Feld, so gelassen", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[1].feldBehalten = t.runden[1].startnummern; t.runden[1].startnummern.back() = 14; }, 0, false},
        {"Runde davor noch offen", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[1].startnummern.back() = 14; t.runden[0].beendet.clear(); }, 0, false},
        {"Schnitt noch offen", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[1].startnummern.back() = 14; t.runden[0].schnitt = 0; }, 0, false},
        {"alle weiter, Gleichstand aufgelöst", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[0].schnitt = 14; t.runden[1].startnummern = t.runden[0].startnummern; }, 0, true},
        {"alle weiter, begründet", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[0].schnitt = 14; t.runden[0].schnittBegruendung = "Platz genug"; t.runden[1].startnummern = t.runden[0].startnummern; }, 0, false},
        {"alle weiter, so gelassen", [](Veranstaltung &v, auto &) { Turnier &t = mitZwischenrunde(v, 12); t.runden[0].schnitt = 14; t.runden[1].startnummern = t.runden[1].feldBehalten = t.runden[0].startnummern; }, 0, false},
        {"absolute Wertung: passt", [](Veranstaltung &v, auto &) { ajsZwischenrunde(v); }, 0, false},
        {"absolute Wertung: anderes Feld", [](Veranstaltung &v, auto &) { ajsZwischenrunde(v).runden[1].startnummern = {1, 2, 3, 5}; }, 0, true},
        {"absolute Wertung: noch offen", [](Veranstaltung &v, auto &) { Turnier &t = ajsZwischenrunde(v); t.runden[1].startnummern = {1, 2, 3, 5}; t.runden[0].beendet.clear(); }, 0, false},
        {"absolute Wertung: nur einer weiter", [](Veranstaltung &v, auto &) { Turnier &t = ajsZwischenrunde(v); t.runden[1].startnummern = {5}; t.runden[0].schnitt = 1; }, 0, false},
        {"absolute Wertung: Wertung fehlt", [](Veranstaltung &v, auto &) { Turnier &t = ajsZwischenrunde(v); t.runden[1].startnummern = {1, 2, 3, 5}; t.runden[0].ajs.wertungen.pop_back(); }, 0, false},
        {"absolute Wertung: Gleichstand an der Grenze", [](Veranstaltung &v, auto &) {
            for (AjsEintrag &x : ajsZwischenrunde(v).runden[0].ajs.wertungen)
                x.wert1 = x.wert2 = x.startnummer > 3 ? 600 : 800;
        }, 0, true},
        {"absolute Wertung: Gleichstand, so gelassen", [](Veranstaltung &v, auto &) {
            Turnier &t = ajsZwischenrunde(v);
            for (AjsEintrag &x : t.runden[0].ajs.wertungen)
                x.wert1 = x.wert2 = x.startnummer > 3 ? 600 : 800;
            t.runden[1].feldBehalten = {1, 2, 3, 4};
        }, 0, false},
        {"absolute Wertung: Gleichstand, anderes Feld gelassen", [](Veranstaltung &v, auto &) {
            Turnier &t = ajsZwischenrunde(v);
            for (AjsEintrag &x : t.runden[0].ajs.wertungen)
                x.wert1 = x.wert2 = x.startnummer > 3 ? 600 : 800;
            t.runden[1].feldBehalten = {1, 2, 3, 5};
        }, 0, true},
        {"absolute Wertung: alle weiter, Schnitt nach Punkten", [](Veranstaltung &v, auto &) { Turnier &t = ajsZwischenrunde(v); t.runden[0].schnitt = 8; t.runden[1].startnummern = t.runden[0].startnummern; }, 0, false},
        {"absolute Wertung: alle weiter, alle gleich", [](Veranstaltung &v, auto &) {
            Turnier &t = ajsZwischenrunde(v);
            for (AjsEintrag &x : t.runden[0].ajs.wertungen)
                x.wert1 = x.wert2 = 700;
            t.runden[0].schnitt = 8;
            t.runden[1].startnummern = t.runden[0].startnummern;
        }, 0, false},
    };
    return l;
}

Ziel ziel(const std::string &phase, const std::string &feld)
{
    Ziel z;
    z.ziel = phase;
    z.feld = feld;
    return z;
}

Uebergang sonstZu(const std::vector<Ziel> &ziele)
{
    Uebergang u;
    u.wenn.sonst = true;
    u.ziele = ziele;
    return u;
}

} // namespace

class TstAblauftexte : public QObject
{
    Q_OBJECT

    static void tabelle(const std::vector<Fall> &faelle)
    {
        QTest::addColumn<int>("nr");
        for (std::size_t i = 0; i < faelle.size(); ++i)
            QTest::newRow(faelle[i].name) << static_cast<int>(i);
    }
    static void vergleiche(const std::string &ist, const char *soll)
    {
        QVERIFY2(ist == soll, ("\nist:\n" + ist + "\nsoll:\n" + soll).c_str());
    }

private slots:
    void hindernis_data() { tabelle(hindernisse()); }
    void hindernis()
    {
        QFETCH(int, nr);
        const Fall &f = hindernisse()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        f.aufbau(v, v.turniere[0]);
        const Turnier &t = v.turniere[0];
        vergleiche(alsText(weiterHindernis(v, t, kontext(v, t))), f.erwartet);
    }

    // Die vollständige Liste, nicht nur „enthält“: So steht auch die Reihenfolge fest.
    void hinweise_data() { tabelle(hinweisfaelle()); }
    void hinweise()
    {
        QFETCH(int, nr);
        const Fall &f = hinweisfaelle()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        f.aufbau(v, v.turniere[0]);
        const Turnier &t = v.turniere[0];
        vergleiche(zeilenweise(schrittHinweise(v, t, kontext(v, t), "2027-03-06T13:30:00")), f.erwartet);
    }

    // Mit Thema, Schwere und Kennzeichen: daran hängt, wo die Seite „Prüfung“ den Hinweis zeigt.
    void vorDemStart_data() { tabelle(startfaelle()); }
    void vorDemStart()
    {
        QFETCH(int, nr);
        const Fall &f = startfaelle()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        f.aufbau(v, v.turniere[0]);
        const Turnier &t = v.turniere[0];
        std::vector<std::string> l;
        for (const Starthinweis &h : starthinweise(v, t, kontext(v, t)))
            l.push_back(std::to_string(static_cast<int>(h.thema)) + (h.schwere == Pruefhinweis::Schwere::Fehler ? "F" : "W") + (h.wrZahl ? "z " : " ") + h.text);
        vergleiche(zeilenweise(l), f.erwartet);
    }

    // --- Runden anlegen: genauer Fehlertext, und das Turnier bleibt, wie es war ---

    void ersteRundeAbgelehnt_data()
    {
        tabelle(ersteRundeFaelle());
    }
    void ersteRundeAbgelehnt()
    {
        QFETCH(int, nr);
        const Fall &f = ersteRundeFaelle()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        f.aufbau(v, v.turniere[0]);
        Turnier &t = v.turniere[0];
        const QJsonObject vorher = turnierNachJson(t);
        std::string fehler = "alt";
        const bool ok = legeErsteRundeAn(t, t.ablauf.zuschauer > 0, regelnDesTurniers(v, t), &fehler, t.ablauf.runde > 0 ? t.ablauf.runde : 0);
        vergleiche(ok ? "angelegt" : fehler, f.erwartet);
        QCOMPARE(turnierNachJson(t) == vorher, !ok);
        QVERIFY(ok || !legeErsteRundeAn(t, t.ablauf.zuschauer > 0, regelnDesTurniers(v, t), nullptr, t.ablauf.runde > 0 ? t.ablauf.runde : 0));
    }

    void naechsteRundeAbgelehnt_data() { tabelle(folgerundeFaelle()); }
    void naechsteRundeAbgelehnt()
    {
        QFETCH(int, nr);
        const Fall &f = folgerundeFaelle()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(14);
        f.aufbau(v, v.turniere[0]);
        Turnier &t = v.turniere[0];
        // Runde, Paarzahl und Ziel stehen im Aufbau: Rundenindex, Zuschauer und Schritt sind hier nur Ablage.
        const int ri = t.ablauf.runde, anzahl = t.ablauf.zuschauer;
        const Rundenart art = t.ablauf.schritt == Ablaufschritt::Endrundenergebnis ? Rundenart::Endrunde : Rundenart::Zwischenrunde;
        const QJsonObject vorher = turnierNachJson(t);
        std::string fehler = "alt";
        const bool ok = legeNaechsteRundeAn(t, ri, anzahl, art, regelnDesTurniers(v, t), &fehler);
        vergleiche(ok ? "angelegt" : fehler, f.erwartet);
        QCOMPARE(turnierNachJson(t) == vorher, !ok);
        QVERIFY(ok || !legeNaechsteRundeAn(t, ri, anzahl, art, regelnDesTurniers(v, t), nullptr));
    }

    void entscheidungAbgelehnt()
    {
        Veranstaltung v = dtv(14);
        Turnier &t = v.turniere[0];
        gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation);
        std::string fehler;
        QVERIFY(!legeNaechsteRundeNachEntscheidungAn(t, 0, t.runden[0].zuQualifizieren, "endrunde", "weil", "2027-03-06T15:05:00", regelnDesTurniers(v, t), &fehler));
        QCOMPARE(fehler, std::string("Nach dieser Runde ist keine Entscheidung der Turnierleitung vorgesehen."));
        QCOMPARE(t.runden.size(), std::size_t(1));
    }

    // --- Warnungen und Vermerke zum Wertungsgericht ---

    void warnungenVorDemStart()
    {
        const auto warnungen = [](const Veranstaltung &v) {
            std::vector<std::string> l;
            for (const Startwarnung &w : startwarnungen(v, v.turniere[0], kontext(v, v.turniere[0])))
                l.push_back(w.text);
            return zeilenweise(l);
        };
        vergleiche(warnungen(dtv(6)), R"(Noch kein Wertungsrichter als anwesend eingecheckt.)");
        vergleiche(warnungen(wdsf("Einzel", "WDSF Open", 20, 9)), R"(Noch kein Wertungsrichter als anwesend eingecheckt.
Die Chairperson hat noch kein Kennwort gesetzt (Menü „Turnier“). Ohne Kennwort lassen sich abgegebene Wertungen nicht mehr ändern.)");
    }

    void vermerkeDerErstenRunde()
    {
        const auto vermerkt = [](const std::string &form, int wr, bool genehmigt) {
            Veranstaltung v = dtv(14, wr);
            Turnier &t = v.turniere[0];
            t.turnierform = form;
            if (genehmigt)
                bestaetigeGenehmigungWrZahl(t, kUm15, "Kim", regelnDesTurniers(v, t));
            gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation);
            const Ablaufkontext k = kontext(v, t);
            vermerkeAbweichendeWrZahl(v, t, k, kUm15);
            vermerkeAbweichendeWrZahl(v, t, k, kUm15); // nicht doppelt
            std::vector<std::string> l;
            for (const Vermerk &x : t.ablauf.vermerke)
                l.push_back(x.art + ": " + x.text);
            return zeilenweise(l);
        };
        vergleiche(vermerkt("OT", 5, false), R"()");
        vergleiche(vermerkt("OT", 4, false), R"(Wertungsgericht: Erste Runde mit abweichender Zahl gewertet. Gerade Zahl von Wertungsrichtern (4); vorgesehen sind nur ungerade Zahlen (TSO D 8.1.1 bis 8.1.5, 8.1.8))");
        vergleiche(vermerkt("OT", 7, true), R"(Wertungsgericht: Abweichende Zahl von 7 Wertungsrichtern genehmigt (TSO D 8.1.8): Kim
Wertungsgericht: Erste Runde mit abweichender Zahl gewertet. Mehr Wertungsrichter (7) als vorgesehen (5); zulässig nur nach D 8.1.7 oder mit Genehmigung D 8.1.8)");
        vergleiche(vermerkt("DM", 5, false), R"(Wertungsgericht: Ohne Genehmigung mit abweichender Zahl gewertet. 5 Wertungsrichter (Deutsche Meisterschaft): vorgesehen sind 9 (TSO D 8.1). Eine Genehmigung für weniger gibt es bei dieser Turnierform nicht.)");
    }

    // --- Seltene Abläufe ---

    // Abläufe, die keine mitgelieferte Regeldatei enthält: abgelehnt, bevor sich etwas ändert.
    void seltenerBeginn()
    {
        const Veranstaltung v = dtv(14);
        const auto versuche = [&v](const std::function<void(Regelwerk &, Ablaufdefinition &)> &aendere) {
            Turnier t = v.turniere[0];
            Regelwerk r = regelnDesTurniers(v, t);
            for (Ablaufdefinition &a : r.ablaeufe.ablaeufe)
                if (a.name == "einzel")
                    aendere(r, a);
            const QJsonObject vorher = turnierNachJson(t);
            std::string fehler;
            const bool ok = legeErsteRundeAn(t, false, r, &fehler);
            return ergebnis(ok ? "" : fehler) + (turnierNachJson(t) == vorher ? "" : " (geändert)");
        };
        vergleiche(versuche([](Regelwerk &r, auto &) { r.fehlt = true; }), R"(abgelehnt: Regelwerk „2027“ ist nicht geladen; ohne Regelwerk legt das Programm keine Runden an.)");
        vergleiche(versuche([](auto &, Ablaufdefinition &a) { a.start = {sonstZu({ziel("vorrunde", "alle"), ziel("zwischenrunde", "alle")})}; }),
                   R"(abgelehnt: Der Ablauf beginnt mit mehreren Phasen zugleich; das kann der geführte Ablauf noch nicht.)");
    }

    // Zwei Auswahlphasen nebeneinander lehnt schon die Prüfung des Ablaufs ab.
    void paralleleAuswahlphasen()
    {
        Veranstaltung v = dtv(14);
        Turnier &t = v.turniere[0];
        const int q = gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation).zuQualifizieren;
        Regelwerk r = regelnDesTurniers(v, t);
        for (Ablaufdefinition &a : r.ablaeufe.ablaeufe)
            if (a.name == "einzel")
                a.phasen[0].weiter = {sonstZu({ziel("zwischenrunde", "gewaehlte"), ziel("zwischenrunde", "uebrige")})};
        const QJsonObject vorher = turnierNachJson(t);
        std::string fehler;
        QVERIFY(!legeNaechsteRundeAn(t, 0, q, Rundenart::Zwischenrunde, r, &fehler));
        vergleiche(fehler, R"(Ablauf „einzel“ nach TSO 2027 kann nicht beginnen (für dieses Regelwerk noch nicht umgesetzt): ablaeufe.einzel.phasen[0].weiter[0].ziele: parallele Zielphasen, die nicht alle Platzierungen sind, kann die Engine in diesem Programmstand nicht ausführen.)");
        QVERIFY(turnierNachJson(t) == vorher);
    }

    // JMC: Mit sieben Weiterkommenden entscheidet die Turnierleitung zwischen Endrunde und Zwischenrunde.
    void entscheidungMitOptionen()
    {
        Veranstaltung v = dtv(8);
        Turnier &t = v.turniere[0];
        t.wettbewerbsart = "Solo";
        t.turnierart = "JMC";
        t.startklasse = "A";
        t.taenze = {"Vortrag"};
        Regelwerk r = regelnDesTurniers(v, t);
        for (Ablaufdefinition &a : r.ablaeufe.ablaeufe)
            if (a.name == "jmc-einzel")
                for (Uebergang &u : a.phasen[0].weiter)
                    for (Ziel &z : u.ziele)
                        z.begruendungPflicht = true;
        legeAn(v, t, Ablaufschritt::Qualifikation);
        kreuze(t, t.runden[0], 7, 5);
        const QJsonObject vorher = turnierNachJson(t);
        std::string fehler;
        QVERIFY(!legeNaechsteRundeAn(t, 0, 7, Rundenart::Endrunde, r, &fehler));
        vergleiche(fehler, R"(Nach dieser Runde verlangt der Ablauf eine Entscheidung der Turnierleitung (turnierleiter) zwischen 2 Möglichkeiten.)");
        const auto entscheide = [&](const std::string &option, const std::string &begruendung) {
            fehler.clear();
            return ergebnis(legeNaechsteRundeNachEntscheidungAn(t, 0, 7, option, begruendung, kUm15, r, &fehler) ? "" : fehler);
        };
        vergleiche(entscheide("hoffnungsrunde", "weil"), R"(abgelehnt: Die gewählte Option steht bei dieser Entscheidung nicht zur Wahl.)");
        vergleiche(entscheide("endrunde", " \n"), R"(abgelehnt: Diese Entscheidung braucht eine Begründung.)");
        QVERIFY(turnierNachJson(t) == vorher);
        vergleiche(entscheide("endrunde", "Fläche groß genug"), "ja");
        vergleiche(t.ablauf.vermerke.back().text, R"(Nach Vorrunde (7 weiter): Endrunde gewählt (zuständig: turnierleiter). Begründung: Fläche groß genug)");
        QCOMPARE(t.runden[1].phase, std::string("endrunde"));
    }

    // Battle: Sind beide Verlierer des Halbfinales ausgefallen, entfällt nur das Battle um Platz 3.
    void battleOhnePlatzDrei()
    {
        const auto nachHalbfinale = [](const std::vector<int> &ausgefallen) {
            Veranstaltung v = taf("Breaking Solo Girl", 5, 5);
            Turnier &t = v.turniere[0];
            Runde h;
            h.art = Rundenart::Zwischenrunde;
            h.phase = "halbfinale";
            h.phasentyp = Phasentyp::Auswahl;
            h.begegnungen = true;
            h.zuQualifizieren = 2;
            h.startnummern = {1, 2, 3, 4};
            h.taenze = t.taenze;
            h.auslosung = {.herkunft = Losherkunft::Ausgelost, .gruppen = {{{1, 4}, {2, 3}}}};
            h.wertungen = {{{1, 1, 1, 1, 1}, {1, 1, 1, 0, 0}, {0, 0, 0, 1, 1}, {0, 0, 0, 0, 0}}};
            for (const int nr : ausgefallen)
                h.ausfaelle.push_back({nr, 0, Ausfallart::NichtAngetreten, false, "", {}});
            t.runden.push_back(h);
            std::string fehler;
            std::string s = ergebnis(legeNaechsteRundeAn(t, 0, 2, Rundenart::Endrunde, regelnDesTurniers(v, t), &fehler) ? "" : fehler);
            for (std::size_t i = 1; i < t.runden.size(); ++i)
                s += ", " + t.runden[i].phase + " " + nummern(t.runden[i].startnummern);
            return s;
        };
        vergleiche(nachHalbfinale({}), "ja, platz-drei 3 4, endrunde 1 2");
        vergleiche(nachHalbfinale({3, 4}), "ja, endrunde 1 2");
        vergleiche(nachHalbfinale({1, 2, 3, 4}), "abgelehnt: 2 Paare sind kein möglicher Schnitt (Kreuzgleichheit).");
    }

    // Was beim Anlegen in der Runde steht.
    void rundenAngelegt()
    {
        Veranstaltung v = dtv(14);
        Turnier &t = v.turniere[0];
        Runde &vr = gewerteteVorrunde(v, t, Ablaufschritt::Qualifikation);
        vergleiche(alsText(vr), R"(Vorrunde, Starter 1 2 3 4 5 6 7 8 9 10 11 12 13 14, Kreuzvorgabe 12, Eingabeart 0, Maske 0, Phase vorrunde, aus Runde -1, Bezeichnung , Plätze 5x14)");
        vr.maske = Eingabemaske::Tanz;
        const int q = vr.zuQualifizieren;
        naechste(v, t, q, Rundenart::Zwischenrunde, Ablaufschritt::Wertung);
        vergleiche(alsText(t.runden[1]), R"(Zwischenrunde, Starter 1 2 3 4 5 6 7 8 9 10 11 12, Kreuzvorgabe 6, Eingabeart 0, Maske 1, Phase zwischenrunde, aus Runde 0, Bezeichnung , Plätze 5x12)");
        QCOMPARE(t.runden[0].schnitt, q);
        // Noch einmal, jetzt gleich in die Endrunde: Die Zwischenrunde fällt weg.
        std::string f;
        QVERIFY2(legeNaechsteRundeAn(t, 0, q, Rundenart::Endrunde, regelnDesTurniers(v, t), &f), f.c_str());
        QCOMPARE(t.runden.size(), std::size_t(2));
        vergleiche(alsText(t.runden[1]), R"(Endrunde, Starter 1 2 3 4 5 6 7 8 9 10 11 12, Kreuzvorgabe 0, Eingabeart 0, Maske 1, Phase endrunde, aus Runde 0, Bezeichnung , Plätze 5x12)");
    }

    // --- Eingriffe: was danach im Turnier steht; abgelehnt oder nur geprüft bleibt es, wie es war ---

    void eingriff_data()
    {
        QTest::addColumn<int>("nr");
        for (std::size_t i = 0; i < eingriffe().size(); ++i)
            QTest::newRow(eingriffe()[i].name) << static_cast<int>(i);
    }
    void eingriff()
    {
        QFETCH(int, nr);
        const Eingriff &e = eingriffe()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        e.aufbau(v, v.turniere[0]);
        Turnier &t = v.turniere[0];
        const QJsonObject vorher = turnierNachJson(t);
        const std::string ist = e.tat(v, t);
        if (turnierNachJson(t) == vorher)
            vergleiche(ist + ", Turnier unverändert", e.erwartet);
        else
            vergleiche(ist + zustand(t), e.erwartet);
        QVERIFY(ist.rfind("abgelehnt", 0) != 0 || turnierNachJson(t) == vorher);
        for (int i = 0; i + 1 < vorher["runden"].toArray().size(); ++i)
            QCOMPARE(turnierNachJson(t)["runden"][i], vorher["runden"][i]); // frühere Runden bleiben
    }

    // --- Passt das Feld nach einer Korrektur noch? ---

    void korrektur_data()
    {
        QTest::addColumn<int>("nr");
        for (std::size_t i = 0; i < korrekturfaelle().size(); ++i)
            QTest::newRow(korrekturfaelle()[i].name) << static_cast<int>(i);
    }
    void korrektur()
    {
        QFETCH(int, nr);
        const Korrekturfall &f = korrekturfaelle()[static_cast<std::size_t>(nr)];
        Veranstaltung v = dtv(6);
        f.aufbau(v, v.turniere[0]);
        QCOMPARE(feldNachKorrekturOffen(v.turniere[0], f.runde, regelnDesTurniers(v, v.turniere[0])), f.offen);
    }

    // --- Zeilen der Qualifikation ---

    void qualifikation_data()
    {
        QTest::addColumn<int>("anzahl");
        QTest::addColumn<int>("folge"); // 0 = keine, 1 = Hoffnungsrunde, 2 = Kleines und Großes Finale
        QTest::addColumn<QString>("erwartet");
        QTest::newRow("Schnitt offen") << 0 << 0 << QStringLiteral(R"(1: 25 Kreuze, 1-8, offen, 8 gleich
2: 25 Kreuze, 1-8, offen, 8 gleich
3: 25 Kreuze, 1-8, offen, 8 gleich
4: 25 Kreuze, 1-8, offen, 8 gleich
5: 25 Kreuze, 1-8, offen, 8 gleich
6: 25 Kreuze, 1-8, offen, 8 gleich
7: 25 Kreuze, 1-8, offen, 8 gleich
8: 25 Kreuze, 1-8, offen, 8 gleich
9: 2 Kreuze, 9-11, offen, 3 gleich, am Schnitt
10: 2 Kreuze, 9-11, offen, 3 gleich, am Schnitt
11: 2 Kreuze, 9-11, offen, 3 gleich, am Schnitt
12: 0 Kreuze, 12-13, offen, 1 gleich
13: 0 Kreuze, 0-0, nicht angetreten, 2 gleich
14: 0 Kreuze, 0-0, disqualifiziert, 0 gleich)");
        QTest::newRow("acht weiter") << 8 << 0 << QStringLiteral(R"(1: 25 Kreuze, 1-8, weiter, 8 gleich
2: 25 Kreuze, 1-8, weiter, 8 gleich
3: 25 Kreuze, 1-8, weiter, 8 gleich
4: 25 Kreuze, 1-8, weiter, 8 gleich
5: 25 Kreuze, 1-8, weiter, 8 gleich
6: 25 Kreuze, 1-8, weiter, 8 gleich
7: 25 Kreuze, 1-8, weiter, 8 gleich
8: 25 Kreuze, 1-8, weiter, 8 gleich
9: 2 Kreuze, 9-11, ausgeschieden, 3 gleich, am Schnitt
10: 2 Kreuze, 9-11, ausgeschieden, 3 gleich, am Schnitt
11: 2 Kreuze, 9-11, ausgeschieden, 3 gleich, am Schnitt
12: 0 Kreuze, 12-12, ausgeschieden, 1 gleich
13: 0 Kreuze, 0-0, nicht angetreten, 2 gleich
14: 0 Kreuze, 0-0, disqualifiziert, 0 gleich)");
        QTest::newRow("Hoffnungsrunde") << 8 << 1 << QStringLiteral(R"(1: 25 Kreuze, 1-8, weiter, 8 gleich
2: 25 Kreuze, 1-8, weiter, 8 gleich
3: 25 Kreuze, 1-8, weiter, 8 gleich
4: 25 Kreuze, 1-8, weiter, 8 gleich
5: 25 Kreuze, 1-8, andere Runde Hoffnungsrunde, 8 gleich
6: 25 Kreuze, 1-8, andere Runde Hoffnungsrunde, 8 gleich
7: 25 Kreuze, 1-8, andere Runde Hoffnungsrunde, 8 gleich
8: 25 Kreuze, 1-8, andere Runde Hoffnungsrunde, 8 gleich
9: 2 Kreuze, 9-11, andere Runde Hoffnungsrunde, 3 gleich, am Schnitt
10: 2 Kreuze, 10-11, ausgeschieden, 3 gleich, am Schnitt
11: 2 Kreuze, 10-11, ausgeschieden, 3 gleich, am Schnitt
12: 0 Kreuze, 12-12, ausgeschieden, 1 gleich
13: 0 Kreuze, 0-0, nicht angetreten, 2 gleich
14: 0 Kreuze, 0-0, disqualifiziert, 0 gleich)");
        QTest::newRow("Kleines Finale") << 8 << 2 << QStringLiteral(R"(1: 25 Kreuze, 1-8, weiter, 8 gleich
2: 25 Kreuze, 1-8, weiter, 8 gleich
3: 25 Kreuze, 1-8, weiter, 8 gleich
4: 25 Kreuze, 1-8, weiter, 8 gleich
5: 25 Kreuze, 1-8, andere Runde Endrunde, 8 gleich
6: 25 Kreuze, 1-8, andere Runde Endrunde, 8 gleich
7: 25 Kreuze, 1-8, andere Runde Endrunde, 8 gleich
8: 25 Kreuze, 1-8, andere Runde Endrunde, 8 gleich
9: 2 Kreuze, 9-11, andere Runde Endrunde, 3 gleich, am Schnitt
10: 2 Kreuze, 10-11, ausgeschieden, 3 gleich, am Schnitt
11: 2 Kreuze, 10-11, ausgeschieden, 3 gleich, am Schnitt
12: 0 Kreuze, 12-12, ausgeschieden, 1 gleich
13: 0 Kreuze, 0-0, nicht angetreten, 2 gleich
14: 0 Kreuze, 0-0, disqualifiziert, 0 gleich)");
    }
    void qualifikation()
    {
        QFETCH(int, anzahl);
        QFETCH(int, folge);
        QFETCH(QString, erwartet);
        Veranstaltung v = dtv(14);
        Turnier &t = v.turniere[0];
        Runde &r = legeAn(v, t, Ablaufschritt::Qualifikation);
        kreuze(t, r, 8, 5);
        r.wertungen[0][8] = r.wertungen[0][9] = r.wertungen[0][10] = {1, 1, 0, 0, 0}; // 9 bis 11 gleichauf
        r.ausfaelle = {{13, 0, Ausfallart::NichtAngetreten, false, "", {}}, {14, 0, Ausfallart::Disqualifikation, false, "erfunden", {}}};
        r.zuQualifizieren = 10;
        if (folge > 0) {
            Runde a, b;
            a.art = folge == 1 ? Rundenart::Zwischenrunde : Rundenart::Endrunde;
            b.art = Rundenart::Endrunde;
            a.startnummern = {5, 6, 7, 8, 9};
            if (folge == 1)
                a.direktWeiter = {1, 2, 3, 4};
            a.siegerWeiter = folge == 2;
            b.startnummern = {1, 2, 3, 4};
            t.runden.push_back(a);
            t.runden.push_back(b);
        }
        static const char *const lage[] = {"offen", "weiter", "andere Runde", "ausgeschieden", "nicht angetreten", "disqualifiziert"};
        std::vector<std::string> l;
        for (const Qualifikationszeile &z : qualifikationszeilen(t, 0, anzahl, regelnDesTurniers(v, t)))
            l.push_back(std::to_string(z.startnummer) + ": " + std::to_string(z.kreuze) + " Kreuze, " + std::to_string(z.platz.von) + "-" + std::to_string(z.platz.bis) + ", "
                        + lage[static_cast<int>(z.lage)] + (z.runde.empty() ? "" : " " + z.runde) + ", " + std::to_string(z.gleichstehende) + " gleich"
                        + (z.gleichstandAmSchnitt ? ", am Schnitt" : ""));
        vergleiche(zeilenweise(l), erwartet.toStdString().c_str());
    }
};

QTEST_GUILESS_MAIN(TstAblauftexte)
#include "tst_ablauftexte.moc"
