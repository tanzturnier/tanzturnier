// Geführter Ablauf: Hoffnungsrunde, Kleines und Großes Finale, Feld der Folgerunde, Qualifikationszeilen (kern/ablauf.h).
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
#include <set>

namespace tz {

using namespace ablauf_intern;

// --- Hoffnungsrunde --------------------------------------------------------------

Hoffnungsrundenangebot hoffnungsrundenangebot(const Turnier &t, int ri, const Regelwerk &regeln)
{
    Hoffnungsrundenangebot a;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return a;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar() || b.implizit)
        return a;
    const Phase *p = b.ablauf->phase(phaseImAblauf(t, ri, b));
    const Phase *h = p && !p->hoffnungsrunde.empty() ? b.ablauf->phase(p->hoffnungsrunde) : nullptr;
    if (!h)
        return a;
    a.vorgesehen = true;
    a.phase = h->id;
    a.name = h->name.empty() ? "Hoffnungsrunde" : h->name;
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    a.starter = static_cast<int>(aktiveStarter(t, r).size());
    const int hoechstens = std::min(a.starter - 2, hoechstensMitMajoritaet(t, ri, *p));
    for (int k : kreuzgrenzen(t, r))
        if (k >= 2 && k <= hoechstens)
            a.direkt.push_back(k);
    return a;
}

bool legeHoffnungsrundeAn(Turnier &t, int ri, int direkt, int aufsteiger, const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Hoffnungsrundenangebot a = hoffnungsrundenangebot(t, ri, regeln);
    if (!a.vorgesehen)
        return nicht(satz("Nach dieser Runde sieht das Regelwerk keine Hoffnungsrunde vor."));
    if (direkt < 2)
        return nicht(satz("Mindestens zwei Paare kommen direkt weiter."));
    if (direkt > a.starter - 2)
        return nicht(satz("Für die Hoffnungsrunde müssen mindestens zwei Paare übrig bleiben."));
    if (std::find(a.direkt.begin(), a.direkt.end(), direkt) == a.direkt.end())
        return nicht(satz("%1 Paare sind kein möglicher Schnitt (Kreuzgleichheit).", direkt));
    const int uebrige = a.starter - direkt;
    if (aufsteiger < 1 || aufsteiger >= uebrige)
        return nicht(satz("Aus der Hoffnungsrunde mit %1 Paaren können 1 bis %2 aufsteigen.", uebrige, uebrige - 1));
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln);
    const Phase *phase = bezug.ablauf->phase(a.phase);
    Runde neu;
    {
        const Runde &vorher = t.runden[static_cast<size_t>(ri)];
        neu.art = Rundenart::Zwischenrunde;
        neu.direktWeiter = mehrheitsfeld(t, vorher, direkt);
        for (int nr : aktiveStarter(t, vorher))
            if (std::find(neu.direktWeiter.begin(), neu.direktWeiter.end(), nr) == neu.direktWeiter.end())
                neu.startnummern.push_back(nr);
        std::sort(neu.startnummern.begin(), neu.startnummern.end());
        neu.zuQualifizieren = aufsteiger;
        neu.eingabeart = vorher.eingabeart;
        neu.maske = vorher.maske;
    }
    Schrittziel z;
    z.phase = phase->id;
    z.name = phase->name;
    z.typ = Phasentyp::Auswahl;
    z.feld = "uebrige";
    setzePhase(neu, z, ri);
    setzeRundenangaben(neu, t, regeln);
    if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
        neu.taenze = std::move(eigene);
    Runde &davor = t.runden[static_cast<size_t>(ri)];
    davor.schnitt = direkt;
    davor.schnittVorschlag = 0;
    davor.schnittBegruendung.clear();
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.push_back(std::move(neu));
    normalisiere(t);
    halteSchnappschussFest(t, ri + 1, regeln);
    if (folgeStehtFest(t.runden.back()))
        loseStartfolge(t, ri + 1, 0, {});
    return true;
}

// --- Kleines und Großes Finale mit „+1“ (TAF K.8) -----------------------------------

static const Phase *phaseMitFinalaufteilung(const Turnier &t, int ri, const Ablaufbezug &b)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]) || !b.ausfuehrbar() || b.implizit)
        return nullptr;
    const Phase *p = b.ablauf->phase(phaseImAblauf(t, ri, b));
    return p && p->finalaufteilung.vorgesehen() ? p : nullptr;
}

Finalangebot finalangebot(const Turnier &t, int ri, const Regelwerk &regeln)
{
    Finalangebot a;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    const Phase *p = phaseMitFinalaufteilung(t, ri, b);
    if (!p)
        return a;
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    a.starter = static_cast<int>(aktiveStarter(t, r).size());
    for (const auto &[starter, grosses] : p->finalaufteilung.grosses)
        if (starter == a.starter)
            a.vorschlag = grosses;
    a.vorgesehen = a.vorschlag > 0;
    if (!a.vorgesehen)
        return a;
    a.kleinesFinale = b.ablauf->phase(p->finalaufteilung.kleinesFinale)->name;
    a.grossesFinale = "Großes Finale";
    for (int k : kreuzgrenzen(t, r))
        if (k >= 2 && k <= a.starter - 2)
            a.grosse.push_back(k);
    return a;
}

bool legeFinaleAn(Turnier &t, int ri, int grosses, const Regelwerk &regeln, std::string *fehler)
{
    auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    const Finalangebot a = finalangebot(t, ri, regeln);
    if (!a.vorgesehen)
        return nicht(satz("Nach dieser Runde sieht das Regelwerk kein Kleines und Großes Finale vor."));
    if (std::find(a.grosse.begin(), a.grosse.end(), grosses) == a.grosse.end())
        return nicht(satz("%1 Paare im Großen Finale sind nicht möglich (Kreuzgleichheit oder zu wenige im Kleinen Finale).", grosses));
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln);
    const Phase *p = phaseMitFinalaufteilung(t, ri, bezug);
    const Runde vorher = t.runden[static_cast<size_t>(ri)];
    const std::vector<int> gross = mehrheitsfeld(t, vorher, grosses);
    std::vector<int> klein = aktiveStarter(t, vorher);
    std::erase_if(klein, [&](int nr) { return std::find(gross.begin(), gross.end(), nr) != gross.end(); });
    std::sort(klein.begin(), klein.end());
    std::vector<Runde> neu;
    for (const bool kleines : {true, false}) {
        const Phase *phase = bezug.ablauf->phase(kleines ? p->finalaufteilung.kleinesFinale : p->finalaufteilung.grossesFinale);
        Runde r;
        r.art = Rundenart::Endrunde;
        r.startnummern = kleines ? klein : gross;
        r.maske = vorher.maske != Eingabemaske::Tanz ? Eingabemaske::Zettel : vorher.maske;
        r.siegerWeiter = kleines;
        Schrittziel z;
        z.phase = phase->id;
        z.name = phase->name;
        z.typ = Phasentyp::Platzierung;
        z.feld = kleines ? "uebrige" : "gewaehlte";
        z.plaetze.ab = phase->plaetzeAb;
        z.plaetze.anschliessendAn = phase->anschliessendAn;
        setzePhase(r, z, ri);
        setzeRundenangaben(r, t, regeln);
        if (!kleines)
            r.bezeichnung = a.grossesFinale;
        if (auto eigene = taenzeImAblauf(t, ri + 1, z.phase, regeln); !eigene.empty())
            r.taenze = std::move(eigene);
        neu.push_back(std::move(r));
    }
    Runde &davor = t.runden[static_cast<size_t>(ri)];
    davor.schnitt = grosses;
    davor.schnittVorschlag = 0;
    davor.schnittBegruendung.clear();
    t.runden.erase(t.runden.begin() + ri + 1, t.runden.end());
    t.runden.insert(t.runden.end(), neu.begin(), neu.end());
    normalisiere(t);
    for (int i = ri + 1; i < static_cast<int>(t.runden.size()); ++i) {
        halteSchnappschussFest(t, i, regeln);
        if (folgeStehtFest(t.runden[static_cast<size_t>(i)]))
            loseStartfolge(t, i, 0, {});
    }
    return true;
}

bool nimmFinaleZurueck(Turnier &t, int ri, const std::string &jetzt)
{
    if (!folgtKleinesFinale(t, ri) || t.ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return false;
    loescheRundenAb(t, ri + 1, jetzt);
    return true;
}

bool siegerFehltImGrossenFinale(const Turnier &t, int ri)
{
    std::vector<int> soll = siegerDesKleinenFinales(t, ri);
    if (soll.empty() || !folgtKleinesFinale(t, ri - 1))
        return false;
    const std::vector<int> &klein = t.runden[static_cast<size_t>(ri)].startnummern;
    std::vector<int> ist = t.runden[static_cast<size_t>(ri) + 1].startnummern;
    std::erase_if(ist, [&](int nr) { return std::find(klein.begin(), klein.end(), nr) == klein.end(); });
    std::sort(soll.begin(), soll.end());
    std::sort(ist.begin(), ist.end());
    return ist != soll;
}

void trageSiegerInsGrosseFinale(Turnier &t, int ri, const std::string &jetzt)
{
    if (!siegerFehltImGrossenFinale(t, ri))
        return;
    const std::vector<int> sieger = siegerDesKleinenFinales(t, ri), folge = startfolge(t, t.runden[static_cast<size_t>(ri) + 1]);
    std::vector<int> feld = direktImGrossenFinale(t, ri - 1);
    Runde &g = t.runden[static_cast<size_t>(ri) + 1];
    const bool gewertet = erfassteWertungen(g) > 0;
    feld.insert(feld.end(), sieger.begin(), sieger.end());
    std::sort(feld.begin(), feld.end());
    g.startnummern = feld;
    g.wertungen.clear();
    g.erfassteZettel.clear();
    g.digitalAbgegeben.clear();
    g.erfassteTanzzettel.clear();
    g.beendet.clear();
    const Rundenauslosung alt = g.auslosung;
    g.auslosung = {};
    std::erase_if(t.stichrunden, [ri](const Stichrunde &s) { return s.nachRunde > ri; });
    normalisiere(t);
    if (!folge.empty()) { // schon ausgelost: die Folge bleibt, der Sieger kommt ans Ende
        std::vector<int> neu;
        for (int nr : folge)
            if (std::find(feld.begin(), feld.end(), nr) != feld.end() && std::find(sieger.begin(), sieger.end(), nr) == sieger.end())
                neu.push_back(nr);
        neu.insert(neu.end(), sieger.begin(), sieger.end());
        setzeStartfolge(t, ri + 1, neu, alt.zeitpunkt);
        t.runden[static_cast<size_t>(ri) + 1].auslosung.herkunft = alt.herkunft;
    }
    std::string nummern;
    for (int nr : sieger)
        nummern += (nummern.empty() ? "" : ", ") + std::to_string(nr);
    vermerke(t, jetzt, "Schnitt", satz("Sieger des Kleinen Finales: Nr. %1 tanzt im Großen Finale als Letzter noch einmal mit.", nummern));
    if (gewertet)
        vermerke(t, jetzt, "Korrektur", satz("Die Wertungen des Großen Finales wurden verworfen, weil sich der Sieger des Kleinen Finales geändert hat."));
}

// Wer nach den heutigen Kreuzen und Ausfällen die angelegte Hoffnungsrunde tanzen müsste.
std::vector<int> ablauf_intern::uebrigeNachRunde(const Turnier &t, int ri)
{
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    const std::vector<int> direkt = mehrheitsfeld(t, r, static_cast<int>(direktQualifizierte(t, ri + 1).size()));
    std::vector<int> n = aktiveStarter(t, r);
    std::erase_if(n, [&](int nr) { return std::find(direkt.begin(), direkt.end(), nr) != direkt.end(); });
    std::sort(n.begin(), n.end());
    return n;
}

bool hoffnungsrundeWeichtAb(const Turnier &t, int ri)
{
    if (!folgtHoffnungsrunde(t, ri))
        return false;
    const Runde &r = t.runden[static_cast<size_t>(ri)], &h = t.runden[static_cast<size_t>(ri) + 1];
    // Fällt ein direkt Qualifiziertes nachträglich aus, bleibt die Festlegung für die anderen richtig.
    std::vector<int> ist = direktQualifizierte(t, ri + 1);
    const int direkt = static_cast<int>(ist.size());
    const std::vector<int> soll = mehrheitsfeld(t, r, direkt), uebrige = uebrigeNachRunde(t, ri);
    if (!h.feldBehalten.empty() && h.feldBehalten == uebrige)
        return false; // mit Begründung so gelassen
    const std::vector<int> grenzen = kreuzgrenzen(t, r);
    std::sort(ist.begin(), ist.end());
    return std::find(grenzen.begin(), grenzen.end(), direkt) == grenzen.end() || ist != soll || !feldPasst(h, uebrige);
}

// Hat die Runde das Feld `soll` (aufsteigend)? Wer nachgerückt ist, gehört dazu; ein Feld, trotz dem sie mit
// Begründung behalten wurde, ist entschieden.
bool feldPasst(const Runde &r, std::vector<int> soll)
{
    if (!r.feldBehalten.empty() && r.feldBehalten == soll)
        return true;
    for (const Nachruecker &n : r.nachgerueckt)
        if (std::find(soll.begin(), soll.end(), n.startnummer) == soll.end())
            soll.push_back(n.startnummer);
    std::sort(soll.begin(), soll.end());
    return soll == r.startnummern;
}

bool folgerundeWeichtAb(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    if (folgtHoffnungsrunde(t, ri))
        return hoffnungsrundeWeichtAb(t, ri);
    if (folgtKleinesFinale(t, ri)) {
        const Runde &r = t.runden[static_cast<size_t>(ri)], &klein = t.runden[static_cast<size_t>(ri) + 1];
        const std::vector<int> ist = direktImGrossenFinale(t, ri), soll = mehrheitsfeld(t, r, static_cast<int>(ist.size()));
        std::vector<int> uebrige = aktiveStarter(t, r);
        std::erase_if(uebrige, [&](int nr) { return std::find(soll.begin(), soll.end(), nr) != soll.end(); });
        std::sort(uebrige.begin(), uebrige.end());
        if (!klein.feldBehalten.empty() && klein.feldBehalten == uebrige)
            return false; // mit Begründung so gelassen
        const std::vector<int> grenzen = kreuzgrenzen(t, r);
        return std::find(grenzen.begin(), grenzen.end(), static_cast<int>(ist.size())) == grenzen.end() || ist != soll || !feldPasst(klein, uebrige);
    }
    if (nachMehrheit(t, ri, regeln)) {
        Schrittanfrage a;
        a.runde = ri;
        a.paare = anzahl;
        const Engineschritt s = naechsterSchritt(t, regeln, a);
        if (s.art != Schrittart::Phase)
            return true;
        const auto ziele = inTanzfolge(s.ziele);
        if (t.runden.size() < static_cast<size_t>(ri) + 1 + ziele.size())
            return true;
        for (std::size_t i = 0; i < ziele.size(); ++i) {
            const Runde &r = t.runden[static_cast<size_t>(ri) + 1 + i];
            if (r.phase != ziele[i].phase || !feldPasst(r, ziele[i].starter))
                return true;
        }
        return false;
    }
    // Seit einer Korrektur geht der Schnitt durch einen Gleichstand (F I 6.5.4.3): So darf niemand weiterkommen, auch
    // wenn die ersten `anzahl` nach Startnummer zufällig die angelegte Runde ergeben.
    // Dieselben Grenzen wie beim Anlegen (legeNaechsteRundeAnMit): Wer verletzt ist oder aufgibt, zählt hier mit, anders
    // als in kreuzgrenzen() für Abläufe mit eigener Auswahl (Formation, JMC, TAF).
    const Runde &r = t.runden[static_cast<size_t>(ri)], &folge = t.runden[static_cast<size_t>(ri) + 1];
    const std::vector<int> feld = folgefeld(t, ri, anzahl, regeln);
    if (!r.begegnungen && istKreuzrunde(r) && anzahl > 0 && (folge.feldBehalten.empty() || folge.feldBehalten != feld)) {
        const std::vector<int> grenzen = vorrundenergebnis(t, ri).moeglicheSchnitte;
        if (!grenzen.empty() && anzahl < grenzen.back() && std::find(grenzen.begin(), grenzen.end(), anzahl) == grenzen.end())
            return true;
    }
    return !feldPasst(folge, feld);
}

// feldNachKorrekturOffen für eine Auswahlrunde mit absoluter Wertung.
static bool ajsFeldOffen(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Runde &r = t.runden[static_cast<std::size_t>(ri)], &folge = t.runden[static_cast<std::size_t>(ri) + 1];
    if (!istAuswahlrunde(r) || r.schnitt < 2 || r.beendet.empty())
        return false;
    const AjsAuswertung e = werteAjsRunde(t, r);
    if (!e.auswertbar || r.schnitt > static_cast<int>(e.rangfolge.size()))
        return false;
    std::vector<int> feld;
    for (std::size_t i = 0; i < static_cast<std::size_t>(r.schnitt); ++i)
        feld.push_back(e.paare[e.rangfolge[i]].startnummer);
    if (ajsMitSkating(r.ajs.regeln)) // Freilose, wie beim Anlegen (legeFolgerundeNachAjsAn)
        for (int nr : wdsfGesetzteInFolgerunde(t, ri, regeln))
            if (std::find(feld.begin(), feld.end(), nr) == feld.end())
                feld.push_back(nr);
    const AjsAuswahl w = ajsWeiterkommende(e, r.schnitt, istPlatzierungsrunde(folge));
    std::sort(feld.begin(), feld.end());
    // Alle weiter geht nur bei Gleichstand bis zum letzten Paar (legeFolgerundeNachAjsAn). Löst eine Korrektur ihn auf, gibt es
    // hinter dem letzten keine Grenze mehr, an der es sonst auffiele.
    if (r.zuQualifizieren > 0 && r.schnitt > r.zuQualifizieren && r.schnitt == static_cast<int>(r.startnummern.size())
        && !punkteschnittphase(t, ri, regeln) && !ajsAlleGleichstehend(r, e, istPlatzierungsrunde(folge)))
        return folge.feldBehalten != feld;
    return !(w.mitAllen == r.schnitt || (w.wahl && w.ohne == r.schnitt)) ? folge.feldBehalten != feld : !feldPasst(folge, feld);
}

bool feldNachKorrekturOffen(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.siegerWeiter)
        return !r.beendet.empty() && siegerFehltImGrossenFinale(t, ri);
    if (istAjsRunde(r))
        return ajsFeldOffen(t, ri, regeln);
    if (folgtHoffnungsrunde(t, ri))
        return istKreuzrunde(r) && !r.beendet.empty() && hoffnungsrundeWeichtAb(t, ri);
    // Eine nur aus den Starterfeldern erkannte Hoffnungsrunde (Import) nennt ihre Zahlen nicht.
    const bool erkannt = (istHoffnungsrunde(t, ri) && r.direktWeiter.empty()) || istHoffnungsrunde(t, ri + 1);
    if (!istKreuzrunde(r) || r.schnitt < mindestschnitt(t, r) || r.beendet.empty() || erkannt)
        return false;
    // Ebenso bei Kreuzen: Kamen ohne Begründung alle weiter und bräuchte es dafür jetzt eine, hat eine Korrektur den Gleichstand aufgelöst.
    if (zielDerRunde(r) > 0 && r.schnitt > zielDerRunde(r) && r.schnitt == static_cast<int>(r.startnummern.size()) && r.schnittBegruendung.empty()
        && !r.begegnungen && !nachMehrheit(t, ri, regeln) && schnittBrauchtBegruendung(schnittanalyse(t, ri, regeln), r.schnitt)) {
        const Runde &folge = t.runden[static_cast<std::size_t>(ri) + 1];
        return folge.feldBehalten.empty() || folge.feldBehalten != folgefeld(t, ri, r.schnitt, regeln);
    }
    return folgerundeWeichtAb(t, ri, r.schnitt, regeln);
}

bool feldZurueckgehalten(const Turnier &t, int ri, const Regelwerk &regeln)
{
    return ri > 0 && ri < static_cast<int>(t.runden.size()) && !folgefeldWarnung(t, ri - 1, regeln).empty();
}

std::string folgefeldWarnung(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return {};
    bool offen = feldNachKorrekturOffen(t, ri, regeln);
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!offen && r.beendet.empty() && !r.siegerWeiter) { // nach „Zurück“: dieselbe Prüfung wie beim Weiter; der Sieger des Kleinen Finales kommt erst mit „Weiter“ dazu
        Turnier x = t;
        x.runden[static_cast<std::size_t>(ri)].beendet = "-";
        offen = feldNachKorrekturOffen(x, ri, regeln);
    }
    return offen ? satz("Veraltet: Nach einer Korrektur ergeben die Wertungen von „%1“ ein anderes Starterfeld als das der angelegten nächsten Runde. "
                        "Nicht aushängen oder ansagen. Im Ablauf zu dieser Runde zurückgehen und mit „Weiter“ die nächste Runde neu anlegen oder ihr Feld mit Begründung behalten.",
                        rundenName(t, ri))
                 : std::string();
}

namespace {

// Die Paare in der Folge ihrer Kreuze, ohne die Disqualifizierten; die Lage steht noch offen.
std::vector<Qualifikationszeile> kreuzzeilen(const Runde &r, const Vorrundenergebnis &e, bool nurMehrheit)
{
    std::vector<Qualifikationszeile> zeilen;
    std::vector<double> rang; // weniger ist besser, wie die Endplätze einer Endrunde
    for (int k : e.kreuze)
        rang.push_back(-k);
    for (int i : e.ausgeschlossen)
        rang[static_cast<size_t>(i)] = 1; // hinter allen Kreuzsummen
    const std::vector<Platzbereich> plaetze = plaetzeAusEndrunde(rang);
    const std::vector<int> da = antretendePaare(r);
    // Wer nicht angetreten ist, zählt beim Gleichstand nicht mit.
    const auto tanzte = [&](int nr) { return std::find(da.begin(), da.end(), nr) != da.end(); };
    for (int i : e.reihenfolge) {
        const Platzbereich &p = plaetze[static_cast<size_t>(i)];
        Qualifikationszeile z;
        z.startnummer = r.startnummern[static_cast<size_t>(i)];
        z.kreuze = e.kreuze[static_cast<size_t>(i)];
        z.platz = p;
        int gleich = 0;
        for (std::size_t k = 0; k < plaetze.size(); ++k)
            gleich += plaetze[k] == p && tanzte(r.startnummern[k]) ? 1 : 0;
        z.gleichstehende = tanzte(z.startnummer) ? gleich : p.bis - p.von + 1;
        z.gleichstandAmSchnitt = !nurMehrheit && tanzte(z.startnummer) && p.von <= zielDerRunde(r) && zielDerRunde(r) < p.von + gleich - 1;
        zeilen.push_back(z);
    }
    return zeilen;
}

void haengeDisqualifizierteAn(std::vector<Qualifikationszeile> &zeilen, const Runde &r, const Vorrundenergebnis &e)
{
    for (int i : e.ausgeschlossen) {
        Qualifikationszeile z;
        z.startnummer = r.startnummern[static_cast<size_t>(i)];
        z.kreuze = e.kreuze[static_cast<size_t>(i)];
        z.lage = Qualifikationszeile::Lage::Disqualifiziert;
        zeilen.push_back(z);
    }
}

// Felder der Folgerunden: eigener Ablauf aus der Engine (parallele Phasen), sonst wie beim Anlegen.
std::vector<Schrittziel> zieleDerFolgerunden(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    std::vector<Schrittziel> ziele;
    if (folgtHoffnungsrunde(t, ri)) { // schon festgelegt
        const Runde &h = t.runden[static_cast<size_t>(ri) + 1];
        Schrittziel direkt, uebrige;
        direkt.starter = h.direktWeiter;
        uebrige.starter = h.startnummern;
        uebrige.feld = "uebrige";
        uebrige.name = rundenName(t, ri + 1);
        ziele = {std::move(direkt), std::move(uebrige)};
    } else if (folgtKleinesFinale(t, ri)) {
        Schrittziel gross, klein;
        gross.starter = direktImGrossenFinale(t, ri);
        klein.starter = t.runden[static_cast<size_t>(ri) + 1].startnummern;
        klein.feld = "uebrige";
        klein.name = rundenName(t, ri + 1);
        ziele = {std::move(gross), std::move(klein)};
    } else if (!ablaufDesTurniers(t, regeln, false).implizit) {
        Schrittanfrage a;
        a.runde = ri;
        a.paare = anzahl;
        if (Engineschritt s = naechsterSchritt(t, regeln, a); s.art == Schrittart::Phase)
            ziele = std::move(s.ziele);
    }
    if (ziele.empty()) {
        Schrittziel z;
        z.starter = folgefeld(t, ri, anzahl, regeln);
        ziele.push_back(std::move(z));
    }
    return ziele;
}

// Plätze der Ausgeschiedenen, als wären diese Runden schon angelegt.
std::vector<AusgeschiedenesPaar> ausgeschiedeneBei(const Turnier &t, int ri, const std::vector<Schrittziel> &ziele)
{
    Turnier danach = t;
    danach.runden.resize(static_cast<size_t>(ri) + 1);
    for (const Schrittziel &z : ziele) {
        Runde neu;
        neu.art = Rundenart::Zwischenrunde;
        neu.startnummern = z.starter;
        danach.runden.push_back(std::move(neu));
    }
    return ausgeschiedenePaare(danach, ri);
}

void setzeLage(Qualifikationszeile &z, const std::vector<AusgeschiedenesPaar> &aus, const std::vector<Schrittziel> &ziele)
{
    if (z.lage == Qualifikationszeile::Lage::NichtAngetreten)
        return;
    const auto p = std::find_if(aus.begin(), aus.end(), [&](const AusgeschiedenesPaar &x) { return x.startnummer == z.startnummer; });
    if (p != aus.end()) {
        z.lage = Qualifikationszeile::Lage::Ausgeschieden;
        z.platz = {p->platzVon, p->platzBis};
        return;
    }
    z.lage = Qualifikationszeile::Lage::Weiter;
    for (const Schrittziel &x : ziele)
        if (x.feld == "uebrige" && std::find(x.starter.begin(), x.starter.end(), z.startnummer) != x.starter.end()) {
            z.lage = Qualifikationszeile::Lage::AndereRunde;
            z.runde = x.name;
        }
}

} // namespace

std::vector<Qualifikationszeile> qualifikationszeilen(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !istKreuzrunde(t.runden[static_cast<size_t>(ri)]))
        return {};
    const Runde &r = t.runden[static_cast<size_t>(ri)];
    const Vorrundenergebnis e = vorrundenergebnis(t, ri);
    std::vector<Qualifikationszeile> zeilen = kreuzzeilen(r, e, mehrheitsphase(t, ri, regeln) != nullptr);
    for (Qualifikationszeile &z : zeilen)
        if (nieGestartet(t, z.startnummer)) { // steht hinter allen, die getanzt haben
            z.lage = Qualifikationszeile::Lage::NichtAngetreten;
            z.platz = {};
        }
    if (anzahl >= mindestschnitt(t, r)) {
        const std::vector<Schrittziel> ziele = zieleDerFolgerunden(t, ri, anzahl, regeln);
        const std::vector<AusgeschiedenesPaar> aus = ausgeschiedeneBei(t, ri, ziele);
        for (Qualifikationszeile &z : zeilen)
            setzeLage(z, aus, ziele);
    }
    haengeDisqualifizierteAn(zeilen, r, e);
    return zeilen;
}

} // namespace tz
