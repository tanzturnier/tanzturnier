#include "kern/stichrunde.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <map>

namespace tz {

namespace {

std::string nummernText(const std::vector<int> &l)
{
    std::string s;
    for (int nr : l)
        s += (s.empty() ? "Nr. " : ", ") + std::to_string(nr);
    return s;
}

// Die Regeldatei nennt einen Platzbaustein für die Stichrunde (heute "skating" →
// skating@1, kern/verfahren.h); "keine" oder Unbekanntes: keine Stichrunde.
bool stichrundenVorgesehen(const Regelwerk &regeln)
{
    const Auswertungsbaustein *b = auswertungAusRegeldatei(regeln.regeln.verfahrenFuer("stichrunde"));
    return b && b->werteTabelle;
}

int letzteEndrunde(const Turnier &t)
{
    return platzierungErreicht(t) ? static_cast<int>(t.runden.size()) - 1 : -1;
}

// Nach der Disqualifikation des Siegers tanzen die beiden Nächsten um Platz 1, ohne gleich zu stehen (TAF L.3.5).
bool imUmstrittenen(const Stichrunde &s, const Platzbereich &p, const Platzbereich &umstritten)
{
    return s.siegerDisqualifiziert ? !p.ohnePlatz() && p.von >= umstritten.von && p.bis <= umstritten.bis : p == umstritten;
}

// Haben genau die Starter des Redance am Schnitt noch dieselbe Kreuzsumme?
bool gleicheKreuze(const Turnier &t, const Stichrunde &s)
{
    if (s.nachRunde < 0 || s.nachRunde >= static_cast<int>(t.runden.size()) || s.startnummern.empty())
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(s.nachRunde)];
    // Wer nach dem Redance disqualifiziert wird, zählt nicht mehr mit; die Reihung der anderen bleibt.
    std::vector<int> feld;
    const std::vector<int> aktiv = aktiveStarter(t, r);
    for (int nr : s.startnummern)
        if (std::find(aktiv.begin(), aktiv.end(), nr) != aktiv.end())
            feld.push_back(nr);
    if (feld.empty())
        return false;
    if (istAjsRunde(r)) { // Buchstaben, Zahl der Buchstaben und Punktsumme gleich, ohne den Redance gerechnet
        const AjsAuswertung e = werteAjs(r.ajs, r.startnummern, static_cast<int>(effektiveTaenze(t, r).size()), r.ausfaelle);
        std::vector<int> gleiche;
        const auto erster = std::find_if(e.paare.begin(), e.paare.end(), [&](const AjsPaarergebnis &p) { return p.startnummer == feld.front(); });
        if (!e.auswertbar || erster == e.paare.end())
            return false;
        for (const AjsPaarergebnis &p : e.paare)
            if (!p.letzter && p.platz.von == erster->platz.von)
                gleiche.push_back(p.startnummer);
        std::sort(gleiche.begin(), gleiche.end());
        std::sort(feld.begin(), feld.end());
        return gleiche == feld;
    }
    const std::vector<int> summen = wertungskreuze(t, r);
    std::map<int, int> kreuze;
    for (int nr : aktiveStarter(t, r)) {
        const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin());
        kreuze[nr] = i < summen.size() ? summen[i] : 0;
    }
    std::vector<int> gleiche;
    const auto erster = kreuze.find(feld.front());
    if (erster == kreuze.end())
        return false;
    for (const auto &[nr, k] : kreuze)
        if (k == erster->second)
            gleiche.push_back(nr);
    std::sort(feld.begin(), feld.end());
    return gleiche == feld;
}

// Eigener Ablauf mit eigenen Regeln zur Stichrunde (Formation, JMC); sonst gilt F I samt Anhang 2 Regel 11.
bool eigeneStichrundenregeln(const Ablaufbezug &b) { return !b.implizit && b.ablauf && !b.ablauf->einzelfuehrung; }

bool giltFuer(const Stichrundenregel &r, const Turnier &t)
{
    const auto passt = [](const std::vector<std::string> &l, const std::string &x) { return l.empty() || std::find(l.begin(), l.end(), x) != l.end(); };
    return passt(r.turnierformen, t.turnierform) && passt(r.startgruppen, t.startgruppe);
}

// Fundstellen der Regel im Ablauf ("TSO G I 15.4"); beim Einzel leer, dort nennt sie regeln.fundstellen.
std::string ablauffundstelle(const Turnier &t, const Regelwerk &regeln, Stichrundenzweck zweck)
{
    if (regeln.fehlt)
        return {};
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (!eigeneStichrundenregeln(b))
        return {};
    std::string s;
    for (const Stichrundenregel &r : b.ablauf->stichrunde) {
        const bool quali = r.zweck == "qualifikation" || r.zweck == "meisterschaft" || r.zweck == "relegation";
        if (!giltFuer(r, t) || (quali && zweck == Stichrundenzweck::PlatzEins && !s.empty()) || (!quali && zweck != Stichrundenzweck::PlatzEins))
            continue;
        for (const std::string &f : r.fundstellen)
            s += (s.empty() ? "" : ", ") + f;
    }
    return s;
}

// TSO I 21.3: Geht die Grenze der Qualifikation durch die in einer Runde Ausgeschiedenen,
// tanzen sie alle eine Platzierungsrunde. Die Plätze nach Kreuzen entscheiden das nicht.
struct Grenzblock {
    int runde = -1; // -1 = die Grenze liegt nicht in einem solchen Block
    Platzbereich platz;
    std::vector<int> feld;        // aufsteigend
    std::vector<int> ausgefallen; // in dieser Runde ausgefallen: tanzen nicht mit, bleiben dahinter (I 22.4)
};

Grenzblock grenzblock(const Turnier &t, const Gesamtergebnis &g)
{
    const int m = t.meisterschaftsplaetze;
    Grenzblock b;
    const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [m](const Ergebniszeile &x) {
        return x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz() && x.platz.von <= m && x.platz.bis >= m;
    });
    if (m <= 0 || z == g.zeilen.end() || z->letzteRunde < 0 || z->letzteRunde >= static_cast<int>(t.runden.size())
        || !platzierungAusgewertet(t))
        return b;
    const Runde &r = t.runden[static_cast<std::size_t>(z->letzteRunde)];
    if (istPlatzierungsrunde(r))
        return b; // dort entscheiden die Plätze der Wertungsrichter
    for (const Ergebniszeile &x : g.zeilen) {
        if (x.status != Ergebnisstatus::Platziert || x.platz.ohnePlatz() || x.letzteRunde != z->letzteRunde)
            continue;
        b.platz.von = b.platz.von == 0 ? x.platz.von : std::min(b.platz.von, x.platz.von);
        const bool aus = std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [&](const Rundenausfall &a) { return a.startnummer == x.startnummer; });
        (aus ? b.ausgefallen : b.feld).push_back(x.startnummer);
    }
    b.platz.bis = b.platz.von + static_cast<int>(b.feld.size()) - 1;
    if (b.feld.size() < 2 || b.platz.bis <= m)
        return b; // alle, die noch antreten können, sind qualifiziert
    std::sort(b.feld.begin(), b.feld.end());
    b.runde = z->letzteRunde;
    return b;
}

// TSO I 21.3 mit 24.5 und 25.5: Wer von den Relegationsteilnehmern die `plaetze` Startplätze hat, ergibt sich aus den
// erreichten Runden. In der Endrunde zählt der Platz; wer in derselben Auswahlrunde ausschied, steht gleich.
struct Relegationslage {
    std::vector<int> sicher;    // Startplatz steht fest
    std::vector<int> feld;      // tanzen um den Rest, aufsteigend; leer = eindeutig
    int frei = 0;               // Startplätze für das Feld
    int runde = -1;             // in der das Feld ausschied
    bool offen = false;         // mehr Abgebrochene als Plätze: regelt die TSO nicht
};

Relegationslage relegationslage(const Turnier &t, int plaetze)
{
    Relegationslage l;
    if (plaetze <= 0 || t.relegation.empty() || !platzierungAusgewertet(t))
        return l;
    std::vector<Ergebniszeile> z;
    for (const Ergebniszeile &x : gesamtergebnisImTurnier(t).zeilen)
        if (x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz() && x.letzteRunde >= 0 && x.letzteRunde < static_cast<int>(t.runden.size())
            && std::find(t.relegation.begin(), t.relegation.end(), x.startnummer) != t.relegation.end())
            z.push_back(x);
    std::stable_sort(z.begin(), z.end(), [](const auto &a, const auto &b) { return a.platz.von < b.platz.von; });
    for (std::size_t i = 0; i < z.size() && static_cast<int>(l.sicher.size()) < plaetze;) {
        const Runde &r = t.runden[static_cast<std::size_t>(z[i].letzteRunde)];
        const bool nachPlatz = istPlatzierungsrunde(r);
        std::vector<int> tanzen, ausgefallen;
        std::size_t j = i;
        for (; j < z.size() && (nachPlatz ? z[j].platz == z[i].platz : z[j].letzteRunde == z[i].letzteRunde); ++j) {
            const int nr = z[j].startnummer;
            const bool aus = std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) { return a.startnummer == nr; });
            (aus && !nachPlatz ? ausgefallen : tanzen).push_back(nr);
        }
        const int frei = plaetze - static_cast<int>(l.sicher.size());
        if (static_cast<int>(tanzen.size()) > frei) {
            l.feld = std::move(tanzen);
            std::sort(l.feld.begin(), l.feld.end());
            l.frei = frei;
            l.runde = z[i].letzteRunde;
            return l;
        }
        l.sicher.insert(l.sicher.end(), tanzen.begin(), tanzen.end());
        // Wer abbrach, steht dahinter (I 22.4), aber vor allen, die früher ausschieden.
        if (static_cast<int>(l.sicher.size() + ausgefallen.size()) > plaetze) {
            l.offen = static_cast<int>(l.sicher.size()) < plaetze;
            return l;
        }
        l.sicher.insert(l.sicher.end(), ausgefallen.begin(), ausgefallen.end());
        i = j;
    }
    return l;
}

// DTV (C 19.1): Wer nach einer ausgewerteten Stichrunde um einen Platz disqualifiziert wird, lässt seinen Platz
// frei, die Stichrunde gilt für die übrigen weiter. WDSF und TAF rücken auf, dort zählt sie dann nicht mehr.
std::vector<int> nachStichrundeDisqualifiziert(const Turnier &t, const Stichrunde &s)
{
    std::vector<int> l;
    if (s.zweck != Stichrundenzweck::PlatzEins || s.siegerDisqualifiziert || verbandDesTurniers(t) != Verband::DTV
        || !annahmen().endrundeDisqualifiziertBleibtLetzter)
        return l;
    const std::vector<int> dq = disqualifizierte(t);
    for (int nr : s.startnummern)
        if (std::find(dq.begin(), dq.end(), nr) != dq.end())
            l.push_back(nr);
    if (!l.empty() && !werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar)
        l.clear(); // noch nicht getanzt: Die übrigen stehen neu gleich oder gar nicht mehr
    return l;
}

// Trägt die Stichrunde noch zum Ergebnis? Teilt genau ihr Feld den Platzbereich, um den sie
// ging, bzw. sind es noch dieselben Ausgeschiedenen (Qualifikation)?
bool passtZumErgebnis(const Turnier &t, const Gesamtergebnis &g, const Stichrunde &s)
{
    const Platzbereich platz{s.platzVon, s.platzBis};
    if (s.zweck == Stichrundenzweck::Qualifikation) {
        const Grenzblock b = grenzblock(t, g);
        std::vector<int> feld = s.startnummern;
        std::sort(feld.begin(), feld.end());
        return b.runde == s.nachRunde && b.platz == platz && b.feld == feld;
    }
    const std::vector<int> dq = nachStichrundeDisqualifiziert(t, s);
    const Platzbereich geteilt{platz.von, platz.bis - static_cast<int>(dq.size())};
    std::vector<int> gleiche;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.status == Ergebnisstatus::Platziert && imUmstrittenen(s, z.platz, geteilt))
            gleiche.push_back(z.startnummer);
    std::vector<int> feld = s.startnummern;
    std::erase_if(feld, [&](int nr) { return std::find(dq.begin(), dq.end(), nr) != dq.end(); });
    std::sort(gleiche.begin(), gleiche.end());
    std::sort(feld.begin(), feld.end());
    return !feld.empty() && gleiche == feld;
}

// Die Stichrunde als Runde, für die Gruppenlogik aus kern/formation.
Runde alsRunde(const Turnier &t, const Stichrunde &s)
{
    Runde r;
    r.startnummern = s.startnummern;
    r.wertungsrichterIds = richterDerStichrunde(t, s);
    r.wrGruppen = s.wrGruppen;
    r.gleichstandGruppe = s.gleichstandGruppe;
    return r;
}

} // namespace

const Stichrundenregel *qualifikationsregel(const Turnier &t, const Regelwerk &regeln)
{
    if (regeln.fehlt || !stichrundenVorgesehen(regeln))
        return nullptr;
    static const Stichrundenregel einzel = [] {
        Stichrundenregel r;
        r.zweck = "meisterschaft"; // F I 6.5.6
        return r;
    }();
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf)
        return &einzel;
    for (const Stichrundenregel &r : b.ablauf->stichrunde)
        if ((r.zweck == "meisterschaft" || r.zweck == "qualifikation" || r.zweck == "relegation") && giltFuer(r, t))
            return &r;
    return nullptr;
}

const Stichrundenregel *relegationsregel(const Turnier &t, const Regelwerk &regeln)
{
    const Stichrundenregel *q = qualifikationsregel(t, regeln);
    return q && q->zweck == "relegation" && !q->berechtigt.empty() ? q : nullptr;
}

std::string relegationsstand(const Turnier &t, const Regelwerk &regeln)
{
    const Stichrundenregel *r = relegationsregel(t, regeln);
    if (!r || t.relegation.empty() || !platzierungAusgewertet(t))
        return {};
    const Relegationslage l = relegationslage(t, r->berechtigt.front());
    std::vector<int> nummern = l.sicher;
    bool geteilt = l.offen;
    if (!l.feld.empty()) {
        const int i = stichrundeIndex(t, Stichrundenzweck::Relegation);
        if (i < 0 || stichrundeUeberholt(t, t.stichrunden[static_cast<std::size_t>(i)]))
            return {};
        const Stichrundenauswertung a = werteStichrundeImTurnier(t, t.stichrunden[static_cast<std::size_t>(i)], regeln);
        if (!a.auswertbar)
            return {};
        nummern.insert(nummern.end(), a.ergebnis.berechtigt.begin(), a.ergebnis.berechtigt.end());
        geteilt = !a.ergebnis.weiterGeteilt.empty();
    }
    std::string s = satz("Relegation: Startplätze in der 1. Bundesliga: %1 (%2).", nummern.empty() ? std::string("–") : nummernText(nummern),
                         ablauffundstelle(t, regeln, Stichrundenzweck::Relegation));
    if (geteilt)
        s += satz(" Um den letzten Platz stehen weiter mehrere gleich.");
    return s;
}

bool meisterschaftsplaetzeMoeglich(const Turnier &t, const Regelwerk &regeln)
{
    const Stichrundenregel *q = qualifikationsregel(t, regeln);
    if (!q)
        return false;
    if (q->zweck == "relegation")
        return false;
    const auto &l = regeln.regeln.doppelstart.meisterschaftsformen;
    return q->zweck == "qualifikation" || std::find(l.begin(), l.end(), t.turnierform) != l.end();
}

bool stichrundeNachWahl(const Turnier &t, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    return b.implizit || (b.ablauf && std::any_of(b.ablauf->stichrunde.begin(), b.ablauf->stichrunde.end(), [&](const Stichrundenregel &r) {
                              return r.zweck == "platzEins" && !r.baustein.durch.empty() && !r.wiederholen && giltFuer(r, t);
                          }));
}

std::string zustaendigFuerPlatzEins(const Regelwerk &regeln)
{
    const std::string &z = regeln.regeln.zustaendig.gleichstandPlatzEins;
    if (z == "veranstalter")
        return "Veranstalter";
    if (z == "chairperson")
        return "Chairperson";
    return regeln.verband == "TAF" ? "Supervisor" : "Turnierleiter";
}

Platzbereich stichrundenplaetze(const Turnier &t, const Regelwerk &regeln)
{
    if (regeln.fehlt || !stichrundenVorgesehen(regeln))
        return {};
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf)
        return {1, 1};
    Platzbereich p;
    for (const Stichrundenregel &r : b.ablauf->stichrunde) {
        if (r.zweck == "meisterschaft" || r.zweck == "qualifikation" || r.zweck == "relegation" || r.zweck == "siegerDisqualifiziert" || r.zweck == "schnitt" || !giltFuer(r, t))
            continue;
        const Platzbereich x = r.zweck == "platzEins" ? Platzbereich{1, 1} : Platzbereich{r.platzVon, r.platzBis};
        p = p.von == 0 ? x : Platzbereich{std::min(p.von, x.von), std::max(p.bis, x.bis)};
    }
    return p;
}

std::string stichrundenName(const Stichrunde &s)
{
    return s.zweck == Stichrundenzweck::PlatzEins       ? satz("Stichrunde um Platz %1", std::max(1, s.platzVon))
           : s.zweck == Stichrundenzweck::Qualifikation ? satz("Platzierungsrunde zur Qualifikation")
           : s.zweck == Stichrundenzweck::Relegation    ? satz("Platzierungsrunde zur Relegation")
           : s.zweck == Stichrundenzweck::Schnitt       ? satz("Redance am Schnitt")
                                                        : satz("Stichrunde zur Meisterschaftsqualifikation");
}

int stichrundeIndex(const Turnier &t, Stichrundenzweck zweck)
{
    for (std::size_t i = 0; i < t.stichrunden.size(); ++i)
        if (t.stichrunden[i].zweck == zweck)
            return static_cast<int>(i);
    return -1;
}

// Ergebnis, auf das sich die Stichrunde bezieht: ohne Stichrunden, bei einer Wiederholung mit den früheren.
static Gesamtergebnis vorDerStichrunde(const Turnier &t, const Stichrunde &s)
{
    Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
    if (s.wiederholung > 0) {
        Turnier davor = t;
        std::erase_if(davor.stichrunden, [&](const Stichrunde &x) { return x.wiederholung >= s.wiederholung; });
        wendeStichrundenAn(g, davor);
    }
    return g;
}

// Der Sieger dieser Stichrunde ist inzwischen disqualifiziert: Sie ist verbraucht, die beiden Nächsten tanzen (TAF L.3.5).
static bool siegerDerStichrundeDisqualifiziert(const Turnier &t, const Stichrunde &s)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, Regelwerk());
    const std::vector<int> dq = disqualifizierte(t);
    bool sieger = false;
    for (std::size_t i = 0; a.auswertbar && i < s.startnummern.size() && i < a.ergebnis.rang.size(); ++i)
        if (a.ergebnis.rang[i].von == 1) {
            if (std::find(dq.begin(), dq.end(), s.startnummern[i]) == dq.end())
                return false;
            sieger = true;
        }
    return sieger && s.zweck == Stichrundenzweck::PlatzEins && s.platzVon == 1;
}

static bool siegerNachStichrundeDisqualifiziert(const Turnier &t)
{
    return std::any_of(t.stichrunden.begin(), t.stichrunden.end(),
                       [&](const Stichrunde &s) { return siegerDerStichrundeDisqualifiziert(t, s); });
}

// Annahme (BC3-3, die TSO schweigt dazu): Wird nach der Stichrunde nur disqualifiziert, wer in ihr nicht berechtigt
// wurde, gilt die getanzte Reihung für die übrigen weiter. Trifft es einen Berechtigten, entscheidet die Turnierleitung neu.
static bool meisterschaftGiltWeiter(const Turnier &t, const Stichrunde &s, const Gesamtergebnis &g)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, Regelwerk());
    if (!a.auswertbar || !a.ergebnis.weiterGeteilt.empty())
        return false;
    const std::vector<int> dq = disqualifizierte(t);
    const auto in = [](const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); };
    std::vector<int> feld = s.startnummern, heute;
    std::erase_if(feld, [&](int nr) { return in(dq, nr); });
    if (feld.size() == s.startnummern.size() || std::any_of(a.ergebnis.berechtigt.begin(), a.ergebnis.berechtigt.end(), [&](int nr) { return in(dq, nr); }))
        return false;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.status == Ergebnisstatus::Platziert && z.platz.von == s.platzVon)
            heute.push_back(z.startnummer);
    std::sort(feld.begin(), feld.end());
    std::sort(heute.begin(), heute.end());
    return feld == heute && t.meisterschaftsplaetze - s.platzVon + 1 == s.freiePlaetze;
}

bool stichrundeUeberholt(const Turnier &t, const Stichrunde &s)
{
    if (t.voll) // öffentliche Fassung (kern/paarsperre.h)
        return stichrundeUeberholt(*t.voll, s);
    if (s.zweck == Stichrundenzweck::Relegation) {
        const Relegationslage l = relegationslage(t, s.platzVon - 1 + s.freiePlaetze);
        return platzierungAusgewertet(t) && (l.feld != s.startnummern || l.frei != s.freiePlaetze || l.runde != s.nachRunde);
    }
    if (s.zweck == Stichrundenzweck::Schnitt)
        return !gleicheKreuze(t, s);
    if (s.zweck == Stichrundenzweck::Meisterschaft) { // dieselben Paare teilen noch den letzten berechtigten Platz?
        if (!platzierungAusgewertet(t) || t.meisterschaftsplaetze <= 0)
            return false;
        const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
        if (meisterschaftGiltWeiter(t, s, g))
            return false;
        const Stichrundenbedarf b = pruefeStichrunde(g, t.meisterschaftsplaetze);
        std::vector<int> feld = s.startnummern, heute = b.startnummern;
        std::sort(feld.begin(), feld.end());
        std::sort(heute.begin(), heute.end());
        return !b.noetig || heute != feld || b.freiePlaetze != s.freiePlaetze;
    }
    return aendertPlaetze(s) && s.platzVon > 0
        && werteEndrundeImTurnier(t, t.runden.empty() ? Runde() : t.runden.back()).auswertbar
        && !passtZumErgebnis(t, vorDerStichrunde(t, s), s);
}

// F I 6.5.6.1: Gleichstand über den letzten berechtigten Platz unter Paaren, deren Platz aus einer Vor- oder
// Zwischenrunde stammt. Wer von ihnen weitertanzt, bekommt seinen Platz erst dort. Gezählt wird immer im
// Gesamtergebnis: Der frei bleibende Platz eines Disqualifizierten zählt mit (Annahme F4, kern/annahmen.h).
static Stichrundenbedarf meisterschaftsbedarf(const Turnier &t, const Regelwerk &regeln)
{
    const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
    const Stichrundenbedarf b = pruefeStichrunde(g, t.meisterschaftsplaetze);
    if (!b.noetig)
        return b;
    const auto z = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &x) { return x.startnummer == b.startnummern.front(); });
    const int ri = z->letzteRunde;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return b;
    std::vector<int> feld;
    if (ri + 1 < static_cast<int>(t.runden.size())) {
        feld = t.runden[static_cast<std::size_t>(ri) + 1].startnummern;
    } else if (istAuswahlrunde(t.runden.back())) {
        const int schnitt = t.runden.back().schnitt;
        feld = feldDerFolgerunde(t, ri, schnitt > 0 ? schnitt : static_cast<int>(schnittanalyse(t, ri, regeln).basis.starter.size()), regeln);
    }
    const bool weiter = std::any_of(b.startnummern.begin(), b.startnummern.end(),
                                    [&](int nr) { return std::find(feld.begin(), feld.end(), nr) != feld.end(); });
    return weiter ? Stichrundenbedarf{} : b;
}

// Zweck „siegerDisqualifiziert“ im Ablauf: Hatte die ausgewertete Endrunde nur Disqualifizierte auf Platz 1, tanzen
// die dann Ersten und Zweiten um den Sieg. Annahme TAF-A13: bei geteiltem Zweiten alle Zweiten.
static Stichrundenanlass redanceNachDisqualifikation(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit || !b.ablauf || std::none_of(b.ablauf->stichrunde.begin(), b.ablauf->stichrunde.end(), [](const Stichrundenregel &r) {
            return r.zweck == "siegerDisqualifiziert";
        }))
        return a;
    const Runde &r = t.runden.back();
    const std::vector<Endplatz> plaetze = werteEndrundeImTurnier(t, r).ergebnis.plaetze;
    const std::vector<int> dq = disqualifizierte(t);
    double bester = 0;
    for (const Endplatz &p : plaetze)
        bester = bester == 0 ? p.platz : std::min(bester, p.platz);
    const bool nachStichrunde = siegerNachStichrundeDisqualifiziert(t);
    for (std::size_t i = 0; !nachStichrunde && i < plaetze.size() && i < r.startnummern.size(); ++i)
        if (plaetze[i].platz == bester && std::find(dq.begin(), dq.end(), r.startnummern[i]) == dq.end())
            return a;
    std::vector<const Ergebniszeile *> vorn;
    const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t, &regeln);
    int naechster = 0; // Platz 2; im Battle der erste aus dem Battle um Platz 3
    const auto dabei = [&](const Ergebniszeile &z) {
        return z.status == Ergebnisstatus::Platziert && z.letzteRunde >= 0 && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(z.letzteRunde)]);
    };
    for (const Ergebniszeile &z : g.zeilen)
        if (dabei(z) && z.platz.von > 1 && (naechster == 0 || z.platz.von < naechster))
            naechster = z.platz.von;
    for (const Ergebniszeile &z : g.zeilen)
        if (dabei(z) && (z.platz.von == 1 || z.platz.von == naechster))
            vorn.push_back(&z);
    if (vorn.size() < 2 || vorn.front()->platz.geteilt()) // geteilter Platz 1: die gewöhnliche Stichrunde
        return a;
    for (const Ergebniszeile *z : vorn)
        a.startnummern.push_back(z->startnummer);
    std::sort(a.startnummern.begin(), a.startnummern.end());
    a.siegerDisqualifiziert = true;
    a.nachRunde = static_cast<int>(t.runden.size()) - 1;
    a.freiePlaetze = 1;
    a.platz = {1, std::max(naechster, static_cast<int>(vorn.size()))};
    a.moeglich = true;
    return a;
}

namespace {

// Die schon angesetzten Stichrunden um Platz 1.
struct Angesetzte {
    std::vector<int> plaetze; // je erster Platz
    int wiederholung = 0;
    bool alleGewertet = true;
    const Stichrunde *ueberholt = nullptr;
};

Angesetzte angesetzteUmPlatzEins(const Turnier &t, bool redanceVorgesehen, const Regelwerk &regeln)
{
    Angesetzte a;
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins)
            continue;
        // Auch die unentschiedenen davor sind damit erledigt.
        const bool ueberholt = stichrundeUeberholt(t, s);
        if (redanceVorgesehen && ueberholt && siegerNachStichrundeDisqualifiziert(t))
            continue;
        a.wiederholung = std::max(a.wiederholung, s.wiederholung + 1);
        a.alleGewertet = a.alleGewertet && werteStichrundeImTurnier(t, s, regeln).auswertbar;
        if (ueberholt) {
            a.ueberholt = &s;
            return a;
        }
        a.plaetze.push_back(s.platzVon);
    }
    return a;
}

// Sucht den besten geteilten Platz, um den es geht: in `plaetze` oder über den letzten von `grenze` berechtigten Plätzen.
void sucheGeteiltenPlatz(Stichrundenanlass &a, const Gesamtergebnis &g, const Platzbereich &plaetze, int grenze, const std::vector<int> &angesetzt)
{
    for (const Ergebniszeile &z : g.zeilen) { // bester Platz zuerst
        const bool darum = (z.platz.von >= plaetze.von && z.platz.von <= plaetze.bis) || (z.platz.von <= grenze && z.platz.bis > grenze);
        if (z.status != Ergebnisstatus::Platziert || !z.platz.geteilt() || !darum
            || z.letzteRunde != a.nachRunde || std::find(angesetzt.begin(), angesetzt.end(), z.platz.von) != angesetzt.end())
            continue;
        if (a.platz.von == 0)
            a.platz = z.platz;
        if (z.platz == a.platz)
            a.startnummern.push_back(z.startnummer);
    }
    std::sort(a.startnummern.begin(), a.startnummern.end());
    a.moeglich = a.startnummern.size() >= 2;
    if (a.moeglich)
        return;
    a.startnummern.clear();
    a.platz = {};
    a.wiederholung = 0;
    a.grund = !angesetzt.empty()    ? satz("Die Stichrunde um Platz %1 ist schon angesetzt.", angesetzt.front())
              : plaetze.bis == 0 ? satz("Kein Gleichstand über den letzten berechtigten Platz.")
              : plaetze.bis > 1 ? satz("Kein Platz von %1 bis %2 ist geteilt.", plaetze.von, plaetze.bis)
                                : satz("Platz 1 ist nicht geteilt.");
}

} // namespace

Stichrundenanlass stichrundeUmPlatzEins(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::PlatzEins;
    a.freiePlaetze = 1;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    const Platzbereich plaetze = stichrundenplaetze(t, regeln);
    // Qualifikation nach eigenem Ablauf (I 17.8): auch um den letzten berechtigten Platz.
    const Stichrundenregel *quali = t.meisterschaftsplaetze > 0 ? qualifikationsregel(t, regeln) : nullptr;
    const int grenze = quali && quali->zweck == "qualifikation" ? t.meisterschaftsplaetze : 0;
    if (plaetze.von == 0 && grenze == 0) {
        a.grund = satz("Das Regelwerk %1 sieht keine Stichrunde vor; der Platz bleibt geteilt.",
                       (regeln.anzeigename.empty() ? regeln.fassung : regeln.anzeigename));
        return a;
    }
    a.nachRunde = letzteEndrunde(t);
    if (a.nachRunde < 0) {
        a.grund = satz("Keine Endrunde.");
        return a;
    }
    if (!werteEndrundeImTurnier(t, t.runden.back()).auswertbar) {
        a.grund = satz("Die Endrunde ist noch nicht ausgewertet.");
        return a;
    }
    const Ablaufbezug bezug = ablaufDesTurniers(t, regeln, false);
    const auto regel = [&](const auto &passt) {
        return !bezug.implizit && bezug.ablauf && std::any_of(bezug.ablauf->stichrunde.begin(), bezug.ablauf->stichrunde.end(), passt);
    };
    Angesetzte angesetzt = angesetzteUmPlatzEins(t, regel([](const Stichrundenregel &r) { return r.zweck == "siegerDisqualifiziert"; }), regeln);
    if (angesetzt.ueberholt) {
        a.grund = satz("Die angesetzte %1 passt nicht mehr zum Ergebnis der Endrunde. Sie muss erst entfernt werden.",
                       stichrundenName(*angesetzt.ueberholt));
        return a;
    }
    if (angesetzt.plaetze.empty())
        if (Stichrundenanlass redance = redanceNachDisqualifikation(t, regeln); redance.moeglich)
            return redance;
    const bool nochmal = !angesetzt.plaetze.empty() && angesetzt.alleGewertet && regel([](const Stichrundenregel &r) { return r.wiederholen; });
    if (nochmal) {
        angesetzt.plaetze.clear(); // was danach noch gleich steht, tanzt wieder
        a.wiederholung = angesetzt.wiederholung;
    }
    sucheGeteiltenPlatz(a, nochmal ? gesamtergebnisImTurnier(t) : gesamtergebnisOhneStichrunden(t), plaetze, grenze, angesetzt.plaetze);
    return a;
}

std::string redanceOffen(const Turnier &t, int ri, int grenze, const Regelwerk &regeln)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !ajsBuchstaben(t.runden[static_cast<std::size_t>(ri)].ajs.regeln))
        return {};
    std::vector<int> gleich;
    if (const Stichrundenanlass a = redanceAmSchnitt(t, ri, grenze, regeln); a.moeglich)
        gleich = a.startnummern;
    for (const Stichrunde &s : t.stichrunden)
        if (gleich.empty() && s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == ri && !werteStichrundeImTurnier(t, s, regeln).auswertbar)
            gleich = s.startnummern;
    if (gleich.empty())
        return {};
    std::string nr;
    for (int n : gleich)
        nr += (nr.empty() ? "" : ", ") + std::to_string(n);
    return satz("Nr. %1 stehen in der Setzliste gleich. Der Setzplatz bestimmt den Gegner: Erst den Redance tanzen und eintragen oder den Verzicht begründen.", nr);
}

namespace {

bool redanceVorgesehen(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || b.implizit || !b.ablauf)
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    return !r.begegnungen && (erfassungsart(r) == Erfassungsart::Kreuze || ajsBuchstaben(r.ajs.regeln))
           && std::any_of(b.ablauf->stichrunde.begin(), b.ablauf->stichrunde.end(), [](const Stichrundenregel &x) { return x.zweck == "schnitt"; });
}

// Schon angesetzter Redance nach Runde `ri` mit einem dieser Paare.
const Stichrunde *redanceMit(const Turnier &t, int ri, const std::vector<int> &nummern)
{
    for (const Stichrunde &s : t.stichrunden)
        if (s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == ri
            && std::any_of(s.startnummern.begin(), s.startnummern.end(), [&](int nr) { return std::find(nummern.begin(), nummern.end(), nr) != nummern.end(); }))
            return &s;
    return nullptr;
}

// Setzliste: jeder Gleichstand bis zur Grenze zählt, denn er entscheidet über die Paarung (TAF E.1.6).
void sucheGleicheDerSetzliste(Stichrundenanlass &a, const Turnier &t, int grenze)
{
    const AjsAuswertung e = werteAjsRunde(t, t.runden[static_cast<std::size_t>(a.nachRunde)]);
    for (std::size_t i : e.rangfolge) {
        const AjsPaarergebnis &p = e.paare[i];
        if (p.letzter || p.platz.von > grenze)
            break;
        if (p.platz.von == p.platz.bis)
            continue;
        for (const AjsPaarergebnis &x : e.paare)
            if (!x.letzter && x.platz == p.platz)
                a.startnummern.push_back(x.startnummer);
        if (!redanceMit(t, a.nachRunde, a.startnummern)) {
            a.platz = p.platz;
            a.freiePlaetze = std::min(p.platz.bis, grenze) - p.platz.von + 1;
            break;
        }
        a.startnummern.clear();
    }
    a.moeglich = !a.startnummern.empty();
    std::sort(a.startnummern.begin(), a.startnummern.end());
    if (!a.moeglich)
        a.grund = satz("In der Setzliste steht niemand gleich.");
}

} // namespace

Stichrundenanlass redanceAmSchnitt(const Turnier &t, int ri, int grenze, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Schnitt;
    a.nachRunde = ri;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    if (!redanceVorgesehen(t, ri, regeln)) {
        a.grund = satz("Das Regelwerk sieht hier keinen Redance am Schnitt vor.");
        return a;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (istAjsRunde(r)) {
        sucheGleicheDerSetzliste(a, t, grenze);
        return a;
    }
    const std::vector<int> grenzen = kreuzgrenzen(t, r);
    const int n = static_cast<int>(aktiveStarter(t, r).size());
    if (grenze < 1 || grenze >= n || std::find(grenzen.begin(), grenzen.end(), grenze) != grenzen.end()) {
        a.grund = satz("Am Schnitt stehen keine Paare mit gleich vielen Kreuzen.");
        return a;
    }
    int davor = 0, bis = n;
    for (int k : grenzen) {
        if (k < grenze)
            davor = k;
        else {
            bis = k;
            break;
        }
    }
    const std::vector<int> mit = mehrheitsfeld(t, r, bis), ohne = mehrheitsfeld(t, r, davor);
    std::set_difference(mit.begin(), mit.end(), ohne.begin(), ohne.end(), std::back_inserter(a.startnummern));
    a.platz = {davor + 1, bis};
    a.freiePlaetze = grenze - davor;
    const Stichrunde *s = redanceMit(t, ri, a.startnummern);
    a.moeglich = !s;
    if (s)
        a.grund = werteStichrundeImTurnier(t, *s, regeln).auswertbar && !stichrundeUeberholt(t, *s)
                      ? satz("Auch nach dem Redance stehen am Schnitt noch Paare gleich.")
                      : satz("Der Redance am Schnitt ist schon angesetzt.");
    return a;
}

int redanceIndex(const Turnier &t, int ri)
{
    for (std::size_t i = 0; i < t.stichrunden.size(); ++i)
        if (t.stichrunden[i].zweck == Stichrundenzweck::Schnitt && t.stichrunden[i].nachRunde == ri)
            return static_cast<int>(i);
    return -1;
}

std::map<int, int> reihungNachRedance(const Turnier &t, const Runde &r)
{
    if (r.voll) // öffentliche Fassung (kern/paarsperre.h)
        return reihungNachRedance(t.voll ? *t.voll : t, *r.voll);
    if (r.begegnungen) { // Verlierer im K.-o.: Reihenfolge der Setzliste (Annahme TAF-A32)
        for (std::size_t i = 0; i < t.runden.size(); ++i)
            if (&t.runden[i] == &r)
                return setzplaetze(t, static_cast<int>(i));
        return {};
    }
    std::map<int, int> rang;
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::Schnitt || s.nachRunde < 0 || s.nachRunde >= static_cast<int>(t.runden.size())
            || &t.runden[static_cast<std::size_t>(s.nachRunde)] != &r || !gleicheKreuze(t, s))
            continue;
        const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, Regelwerk()); // nur die Eingaben, wie wendeStichrundenAn
        if (a.auswertbar)
            for (std::size_t i = 0; i < s.startnummern.size() && i < a.ergebnis.rang.size(); ++i)
                rang[s.startnummern[i]] = a.ergebnis.rang[i].von;
    }
    return rang;
}

namespace {

// Ist die Stichrunde schon angesetzt: warum keine zweite nötig ist; sonst leer.
std::string schonAngesetzt(const Turnier &t, Stichrundenzweck zweck, const std::string &grund)
{
    const int i = stichrundeIndex(t, zweck);
    if (i < 0)
        return {};
    const Stichrunde &s = t.stichrunden[static_cast<std::size_t>(i)];
    return stichrundeUeberholt(t, s) ? satz("Die angesetzte %1 passt nicht mehr zum Ergebnis. Sie muss erst entfernt werden.", stichrundenName(s)) : grund;
}

Stichrundenanlass zurRelegation(const Turnier &t, const Stichrundenregel &regel)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Relegation;
    if (t.relegation.empty()) {
        a.grund = satz("Es ist nicht angegeben, wer die Relegation tanzt.");
        return a;
    }
    a.grund = schonAngesetzt(t, a.zweck, satz("Die Platzierungsrunde zur Relegation ist schon angesetzt."));
    if (!a.grund.empty())
        return a;
    if (!platzierungAusgewertet(t)) {
        a.grund = satz("Die Endrunde ist noch nicht ausgewertet.");
        return a;
    }
    const Relegationslage l = relegationslage(t, regel.berechtigt.front());
    if (l.feld.empty()) {
        a.grund = satz("Das Ergebnis der Relegation ist eindeutig; eine Platzierungsrunde ist nicht nötig.");
        return a;
    }
    a.nachRunde = l.runde;
    a.startnummern = l.feld;
    const int von = static_cast<int>(l.sicher.size()) + 1;
    a.platz = {von, von + static_cast<int>(l.feld.size()) - 1}; // Rang unter den Relegationsteilnehmern
    a.freiePlaetze = l.frei;
    a.moeglich = true;
    return a;
}

Stichrundenanlass zurQualifikation(const Turnier &t)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Qualifikation;
    a.grund = schonAngesetzt(t, a.zweck, satz("Die Platzierungsrunde zur Qualifikation ist schon angesetzt."));
    if (!a.grund.empty())
        return a;
    if (!platzierungAusgewertet(t)) {
        a.grund = satz("Die Endrunde ist noch nicht ausgewertet.");
        return a;
    }
    const Grenzblock b = grenzblock(t, gesamtergebnisOhneStichrunden(t));
    if (b.runde < 0) {
        a.grund = satz("Das Ergebnis der Qualifikation ist eindeutig; eine Platzierungsrunde ist nicht nötig.");
        return a;
    }
    a.nachRunde = b.runde;
    a.startnummern = b.feld;
    a.platz = b.platz;
    a.freiePlaetze = t.meisterschaftsplaetze - b.platz.von + 1;
    a.moeglich = true;
    return a;
}

} // namespace

Stichrundenanlass stichrundeZurMeisterschaft(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Meisterschaft;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    if (const Stichrundenregel *r = relegationsregel(t, regeln))
        return zurRelegation(t, *r);
    if (t.meisterschaftsplaetze <= 0) {
        a.grund = satz("Keine Meisterschaftsqualifikation (keine berechtigten Plätze eingetragen).");
        return a;
    }
    if (!stichrundenVorgesehen(regeln)) {
        a.grund = satz("Das Regelwerk sieht keine Stichrunde vor.");
        return a;
    }
    const Stichrundenregel *regel = qualifikationsregel(t, regeln);
    if (!regel) {
        a.grund = satz("Das Regelwerk sieht für diese Turnierform keine Stichrunde zur Qualifikation vor.");
        return a;
    }
    if (regel->zweck == "qualifikation")
        return zurQualifikation(t);
    a.grund = schonAngesetzt(t, a.zweck, satz("Die Stichrunde zur Meisterschaftsqualifikation ist schon angesetzt."));
    if (!a.grund.empty())
        return a;
    const Stichrundenbedarf b = meisterschaftsbedarf(t, regeln);
    if (b.gleichstandInEndrunde) {
        a.grund = satz("Der Gleichstand über den letzten berechtigten Platz liegt in der Endrunde: dort gilt der geteilte Platz, "
                       "eine Stichrunde ist nur für Vor- und Zwischenrunden vorgesehen (%1).",
                       tsoFundstelle(regeln, Fundstelle::StichrundePflicht));
        return a;
    }
    if (!b.noetig) {
        a.grund = satz("Kein Gleichstand über den letzten berechtigten Platz.");
        return a;
    }
    a.startnummern = b.startnummern;
    std::sort(a.startnummern.begin(), a.startnummern.end());
    a.platz = b.umstritten;
    a.freiePlaetze = b.freiePlaetze;
    const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == a.startnummern.front())
            a.nachRunde = z.letzteRunde;
    a.moeglich = true;
    return a;
}

std::vector<int> stichrundeNachRunde(const Turnier &t, int ri, int weiter, const Regelwerk &regeln)
{
    const Stichrundenregel *q = qualifikationsregel(t, regeln);
    if (!q || q->zweck != "meisterschaft" || t.meisterschaftsplaetze <= 0 || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    if (t.voll) // öffentliche Fassung (kern/paarsperre.h)
        return stichrundeNachRunde(*t.voll, ri, weiter, regeln);
    Turnier bisher = t; // die schon angelegte nächste Runde kann ein anderes Feld haben
    bisher.runden.resize(static_cast<std::size_t>(ri) + 1);
    bisher.runden.back().schnitt = weiter;
    std::vector<int> l = meisterschaftsbedarf(bisher, regeln).startnummern;
    std::sort(l.begin(), l.end());
    return l;
}

bool legeStichrundeAn(Turnier &t, const Stichrundenanlass &a, const std::string &jetzt, const std::string &durch,
                      const Regelwerk &regeln, std::string *fehler, std::uint64_t startwert)
{
    auto nein = [&](const std::string &g) {
        if (fehler)
            *fehler = g;
        return false;
    };
    if (!a.moeglich)
        return nein(a.grund.empty() ? satz("Keine Stichrunde möglich.") : a.grund);
    if (a.zweck == Stichrundenzweck::PlatzEins && durch.empty())
        return nein(satz("Wer über die Stichrunde entschieden hat, muss angegeben sein (%1).", zustaendigFuerPlatzEins(regeln)));
    if (t.taenze.empty())
        return nein(satz("Für das Turnier sind keine Tänze festgelegt."));
    if (t.wertungsrichterIds.empty())
        return nein(satz("Dem Turnier sind keine Wertungsrichter zugeteilt."));
    Stichrunde s;
    s.zweck = a.zweck;
    s.nachRunde = a.nachRunde;
    s.startnummern = a.startnummern;
    s.freiePlaetze = a.freiePlaetze;
    s.platzVon = a.platz.von;
    s.platzBis = a.platz.bis;
    s.siegerDisqualifiziert = a.siegerDisqualifiziert;
    s.wiederholung = a.wiederholung;
    s.taenze = a.zweck == Stichrundenzweck::Schnitt ? effektiveTaenze(t, t.runden[static_cast<std::size_t>(a.nachRunde)])
                                                    : t.taenze; // 6.5.6.2 (bei Platz eins: Annahme)
    s.wertungsrichterIds = t.wertungsrichterIds;
    s.angesetzt = jetzt;
    s.angesetztDurch = durch;
    // Wertungsrichter nach Gruppen wie in der Runde davor, neu gelost (Formation, G I 18.1).
    if (a.nachRunde >= 0 && a.nachRunde < static_cast<int>(t.runden.size())) {
        const Runde &davor = t.runden[static_cast<std::size_t>(a.nachRunde)];
        s.wrGruppen = davor.wrGruppen;
        s.gleichstandGruppe = davor.gleichstandGruppe;
        verteileWrGruppen(s.wrGruppen, s.wertungsrichterIds, startwert);
        // Nach der Auswertung sind Ausfall, Ersatz und Losen ausgeblendet; der Weg dorthin führt über die Wertung.
        if (!wrGruppenHindernis(t, alsRunde(t, s)).empty())
            return nein(satz("Die Stichrunde braucht eine gerade Zahl von Wertungsrichtern für gleich große WR-Gruppen, im Wertungsgericht stehen %1. "
                             "Auswege: mit „‹ Zurück“ in die Wertung der Runde gehen und dort unter „Sonderfall …“, „Wertungsrichter: Ausfall / "
                             "Tausch …“ einen Ersatz einsetzen oder einen weiteren Wertungsrichter herausnehmen. Die Wertungen der Runde bleiben, "
                             "wenn „Auch in der laufenden Runde“ nicht angekreuzt ist. Danach wieder auswerten und die Stichrunde ansetzen; die "
                             "Gruppen lost das Programm dabei neu.",
                             static_cast<int>(s.wertungsrichterIds.size())));
    }
    s.wertungen.assign(s.taenze.size(),
                       std::vector<std::vector<int>>(s.startnummern.size(), std::vector<int>(s.wertungsrichterIds.size(), 0)));
    t.stichrunden.push_back(s);
    t.ablauf.platzGeteilt.clear(); // die Stichrunde ersetzt die frühere Entscheidung
    std::string text;
    const std::string eigene = ablauffundstelle(t, regeln, a.zweck);
    if (a.siegerDisqualifiziert)
        text = satz("%1 angesetzt, weil der Sieger disqualifiziert ist (%2; Entscheidung: %3): %4, in allen Turniertänzen (Annahme).",
                    stichrundenName(s), tsoFundstelle(regeln, Fundstelle::Disqualifikation), durch, nummernText(s.startnummern));
    else if (a.zweck == Stichrundenzweck::Schnitt)
        text = satz("Redance oder Paper-Redance nach der %1 angesetzt (Kreuzgleichstand, Entscheidung: %2): %3 um %4 freie Plätze in der nächsten Runde.",
                    rundenName(t, a.nachRunde), durch, nummernText(s.startnummern), s.freiePlaetze);
    else if (a.zweck == Stichrundenzweck::Qualifikation)
        text = satz("%1 angesetzt (%2): %3 um Platz %4, davon %5 berechtigt.", stichrundenName(s), eigene, nummernText(s.startnummern),
                    platzText(a.platz), a.freiePlaetze);
    else if (a.zweck == Stichrundenzweck::Relegation)
        text = satz("%1 angesetzt (%2): %3 um %4 Startplätze. Das Ergebnis der Meisterschaft bleibt.", stichrundenName(s), eigene,
                    nummernText(s.startnummern), a.freiePlaetze);
    else if (!eigene.empty())
        text = satz("%1 angesetzt (%2): %3 auf Platz %4. Nur der geteilte Platz wird entschieden.", stichrundenName(s), eigene,
                    nummernText(s.startnummern), platzText(a.platz));
    else if (a.zweck == Stichrundenzweck::PlatzEins)
        text = satz("%1 angesetzt (Gleichstand nach Skating, %2; Entscheidung: %3, %4): %5, in allen Turniertänzen (Annahme). "
                    "Nur der geteilte Platz wird entschieden.",
                    stichrundenName(s), tsoFundstelle(regeln, Fundstelle::GleichstandPlatzEins), zustaendigFuerPlatzEins(regeln),
                    durch, nummernText(s.startnummern));
    else
        text = satz("Stichrunde zur Meisterschaftsqualifikation angesetzt (%1): %2 auf Platz %3, %4 Platz/Plätze noch "
                    "berechtigt, alle Turniertänze (%5)%6.",
                    tsoFundstelle(regeln, Fundstelle::StichrundePflicht), nummernText(s.startnummern), platzText(a.platz),
                    a.freiePlaetze, tsoFundstelle(regeln, Fundstelle::StichrundeAlleTaenze), (durch.empty() ? "" : "; " + durch));
    vermerke(t, jetzt, "Stichrunde", text);
    unterlagenVeraltet(t); // im gedruckten Bericht fehlt sie
    return true;
}

bool entferneStichrunde(Turnier &t, int index, const std::string &jetzt, const std::string &grund)
{
    if (index < 0 || index >= static_cast<int>(t.stichrunden.size()))
        return false;
    const Stichrunde s = t.stichrunden[static_cast<std::size_t>(index)];
    t.stichrunden.erase(t.stichrunden.begin() + index);
    unterlagenVeraltet(t);
    vermerke(t, jetzt, "Stichrunde",
             satz("%1 entfernt%2.", stichrundenName(s), (grund.empty() ? "" : ": " + grund)));
    return true;
}

const std::vector<std::string> &taenzeDerStichrunde(const Turnier &t, const Stichrunde &s)
{
    return s.taenze.empty() ? t.taenze : s.taenze;
}

const std::vector<int> &richterDerStichrunde(const Turnier &t, const Stichrunde &s)
{
    return s.wertungsrichterIds.empty() ? t.wertungsrichterIds : s.wertungsrichterIds;
}

namespace {

// Gleichstand in der Stichrunde: wie in der Endrunde zuerst die Wertungen der unteren
// Wertungsrichter (G I 19.3, G II 69.3), dann geteilt. Danach die Berechtigung neu.
void entscheideMitGruppe(Stichrundenergebnis &e, const Turnier &t, const Stichrunde &s)
{
    Endrundenauswertung x;
    x.auswertbar = true;
    x.wertungen = s.wertungen;
    x.ergebnis = e.auswertung;
    loeseGleichstandMitGruppe(x, t, alsRunde(t, s));
    e.auswertung = x.ergebnis;
    e.hinweise.insert(e.hinweise.end(), x.hinweise.begin(), x.hinweise.end());
    verteileBerechtigung(e, s.startnummern, std::max(1, s.freiePlaetze));
}

} // namespace

std::vector<int> ausgefallenImTanz(const Stichrunde &s, std::size_t tanz)
{
    std::vector<int> aus;
    for (std::size_t i = 0; i < s.startnummern.size(); ++i)
        if (std::any_of(s.ausfaelle.begin(), s.ausfaelle.end(),
                        [&](const Rundenausfall &a) { return a.startnummer == s.startnummern[i] && a.abTanz <= static_cast<int>(tanz); }))
            aus.push_back(static_cast<int>(i));
    return aus;
}

void setzeAusgefalleneAnsEnde(TanzWertungen &tanz, std::size_t richter, const std::vector<int> &aus)
{
    const int n = static_cast<int>(tanz.size());
    std::vector<int> frei, rest; // bisherige Plätze der Ausgefallenen und der übrigen
    for (int i = 0; i < n; ++i)
        if (const int p = tanz[static_cast<std::size_t>(i)][richter]; p > 0)
            (std::binary_search(aus.begin(), aus.end(), i) ? frei : rest).push_back(p);
    // Alle übrigen da und verschieden: Ihre Reihenfolge steht fest, auch wenn das Feld des ausgefallenen Paares leer ist.
    std::sort(rest.begin(), rest.end());
    const bool eindeutig = rest.size() + aus.size() == tanz.size() && std::adjacent_find(rest.begin(), rest.end()) == rest.end();
    for (int i = 0; i < n; ++i) {
        int &p = tanz[static_cast<std::size_t>(i)][richter];
        if (std::binary_search(aus.begin(), aus.end(), i))
            p = n;
        else if (eindeutig)
            p = static_cast<int>(std::lower_bound(rest.begin(), rest.end(), p) - rest.begin()) + 1;
        else if (p > 0) // doppelte Plätze bleiben doppelt und fallen weiter auf
            p -= static_cast<int>(std::count_if(frei.begin(), frei.end(), [p](int f) { return f < p; }));
    }
}

bool stichrundenplaetzeStimmen(const Stichrunde &s, std::size_t tanz, std::size_t richter)
{
    const TanzWertungen &w = s.wertungen[tanz];
    const std::vector<int> aus = ausgefallenImTanz(s, tanz);
    std::vector<int> plaetze;
    for (std::size_t i = 0; i < w.size(); ++i) {
        const int p = richter < w[i].size() ? w[i][richter] : 0;
        if (!std::binary_search(aus.begin(), aus.end(), static_cast<int>(i)))
            plaetze.push_back(p);
        else if (p != static_cast<int>(w.size()))
            return false;
    }
    return pruefePlaetze(plaetze).leer();
}

std::vector<std::string> stichrundenausfallSaetze(const Turnier &t, const Stichrunde &s)
{
    std::vector<std::string> l;
    const auto &taenze = taenzeDerStichrunde(t, s);
    for (int nr : s.startnummern)
        for (const Rundenausfall &a : s.ausfaelle)
            if (a.startnummer == nr)
                l.push_back(a.abTanz <= 0 || a.abTanz >= static_cast<int>(taenze.size())
                                ? satz("Nr. %1 ist zur Stichrunde nicht angetreten: letzter Platz in allen Tänzen.", nr)
                                : satz("Nr. %1 hat die Stichrunde abgebrochen: letzter Platz ab %2.", nr, taenze[static_cast<std::size_t>(a.abTanz)]));
    return l;
}

Stichrundenauswertung werteStichrundeImTurnier(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    Stichrundenauswertung a;
    const std::size_t n = s.startnummern.size();
    const std::size_t taenze = taenzeDerStichrunde(t, s).size();
    const std::size_t wr = richterDerStichrunde(t, s).size();
    a.vollstaendig = n >= 2 && s.wertungen.size() == taenze && taenze > 0 && wr > 0;
    for (const auto &tanz : s.wertungen) {
        if (tanz.size() != n) {
            a.vollstaendig = false;
            continue;
        }
        for (const auto &zeile : tanz) {
            if (zeile.size() != wr)
                a.vollstaendig = false;
            for (int w : zeile)
                a.vollstaendig = a.vollstaendig && w >= 1 && w <= static_cast<int>(n);
        }
    }
    if (!a.vollstaendig)
        return a;
    // Je Tanz und Wertungsrichter jeder Platz genau einmal (Skating System Regel 4), ohne die ausgefallenen Paare.
    for (std::size_t d = 0; d < taenze; ++d)
        for (std::size_t w = 0; w < wr; ++w)
            if (!stichrundenplaetzeStimmen(s, d, w))
                a.fehler.push_back(satz("Tanz %1, Wertungsrichter %2: Plätze 1 bis %3 je genau einmal vergeben.", taenzeDerStichrunde(t, s)[d], w + 1,
                                        n - ausgefallenImTanz(s, d).size()));
    if (!a.fehler.empty())
        return a;
    a.auswertbar = true;
    a.ergebnis = werteStichrunde(s.wertungen, s.startnummern, std::max(1, s.freiePlaetze),
                                 static_cast<int>(s.zweck == Stichrundenzweck::Schnitt ? taenze : t.taenze.size()), regeln);
    // Der gemeinsame letzte Platz ist oben geprüft und kein Eingabefehler.
    for (const std::string &h : pruefeEndrunde(s.wertungen))
        std::erase(a.ergebnis.hinweise, h);
    if (!s.gleichstandGruppe.empty())
        entscheideMitGruppe(a.ergebnis, t, s);
    return a;
}

std::string stichrundeUnvollstaendig(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
    const std::string was = stichrundenName(s);
    if (s.zweck == Stichrundenzweck::Schnitt && stichrundeUeberholt(t, s))
        return satz("%1: passt nach einer Korrektur nicht mehr zu den Kreuzen und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.", was);
    if (s.zweck == Stichrundenzweck::Meisterschaft && stichrundeUeberholt(t, s))
        return satz("%1: passt nicht mehr zum Ergebnis und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.", was);
    if (stichrundeUeberholt(t, s))
        return satz(
            "%1: passt nicht mehr zum Ergebnis der Endrunde und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.",
            was);
    if (a.auswertbar)
        return {};
    if (!a.fehler.empty())
        return was + ": " + a.fehler.front();
    return satz("%1: Wertung noch nicht vollständig eingegeben.", was);
}

namespace {

// Setzt die Plätze einer gewerteten Stichrunde ins Gesamtergebnis; `raenge`: je Startnummer der Runde.
void wendeAn(Gesamtergebnis &g, const Turnier &t, const Stichrunde &s, const std::vector<Platzbereich> &raenge)
{
    std::map<int, Platzbereich> rang;
    for (std::size_t i = 0; i < s.startnummern.size() && i < raenge.size(); ++i)
        rang[s.startnummern[i]] = raenge[i];
    const std::vector<int> dq = nachStichrundeDisqualifiziert(t, s);
    const Platzbereich vorher{s.platzVon, s.platzBis - static_cast<int>(dq.size())};
    for (Ergebniszeile &z : g.zeilen)
        if (z.freierPlatz > 0 && std::find(dq.begin(), dq.end(), z.startnummer) != dq.end() && rang.contains(z.startnummer))
            z.freierPlatz = s.platzVon + rang.at(z.startnummer).bis - 1;
    for (auto &[nr, p] : rang) // auch in der Stichrunde gleich: Der letzte ihrer Plätze bleibt frei
        p.bis -= static_cast<int>(std::count_if(dq.begin(), dq.end(), [&, von = p.von](int x) { return x != nr && rang.at(x).von == von; }));
    const bool quali = s.zweck == Stichrundenzweck::Qualifikation;
    const std::vector<int> dahinter = quali ? grenzblock(t, g).ausgefallen : std::vector<int>{};
    std::vector<std::size_t> block;
    for (std::size_t i = 0; i < g.zeilen.size(); ++i) {
        Ergebniszeile &z = g.zeilen[i];
        if (std::find(dahinter.begin(), dahinter.end(), z.startnummer) != dahinter.end()) {
            z.platz = {vorher.bis + 1, vorher.bis + static_cast<int>(dahinter.size())};
            block.push_back(i);
            continue;
        }
        const auto it = rang.find(z.startnummer);
        if (it == rang.end() || z.status != Ergebnisstatus::Platziert || (!quali && !imUmstrittenen(s, z.platz, vorher)))
            continue;
        z.platz = {vorher.von + it->second.von - 1, vorher.von + it->second.bis - 1};
        z.nachStichrunde = true;
        block.push_back(i);
    }
    if (block.empty())
        return;
    // Block nach dem neuen Platz ordnen (die Zeilen stehen zusammenhängend).
    const std::size_t von = block.front(), bis = block.back() + 1;
    std::stable_sort(g.zeilen.begin() + static_cast<long>(von), g.zeilen.begin() + static_cast<long>(bis),
                     [](const Ergebniszeile &x, const Ergebniszeile &y) {
                         if (x.platz.von != y.platz.von)
                             return x.platz.von < y.platz.von;
                         return x.startnummer < y.startnummer;
                     });
}

} // namespace

void wendeStichrundenAn(Gesamtergebnis &g, const Turnier &t)
{
    for (const Stichrunde &s : t.stichrunden) {
        if (!aendertPlaetze(s) || s.platzVon <= 0)
            continue;
        // Nur die Prüfung der Eingaben; Hinweise mit Fundstellen braucht es hier nicht.
        const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, Regelwerk());
        // Nach einer Korrektur der Endrunde können andere Paare gleich stehen; die
        // alte Stichrunde sagt über sie nichts, der Platz bleibt dann geteilt.
        if (a.auswertbar && passtZumErgebnis(t, g, s))
            wendeAn(g, t, s, a.ergebnis.rang);
    }
    zaehleGeschlagene(g);
}

Stichrundenbericht stichrundenBericht(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    Stichrundenbericht b;
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
    if (!a.auswertbar || stichrundeUeberholt(t, s))
        return b;
    b.vorhanden = true;
    b.zweck = s.zweck;
    if (ablauffundstelle(t, regeln, s.zweck).empty()) // eigener Ablauf: 6.5.6.3 gilt dort nicht
        b.fundstelleGeteilt = tsoFundstelle(regeln, Fundstelle::StichrundeGeteilt);
    std::vector<std::pair<Platzbereich, int>> l;
    for (std::size_t i = 0; i < s.startnummern.size() && i < a.ergebnis.rang.size(); ++i)
        l.push_back({a.ergebnis.rang[i], s.startnummern[i]});
    std::sort(l.begin(), l.end(), [](const auto &x, const auto &y) {
        return x.first.von != y.first.von ? x.first.von < y.first.von : x.second < y.second;
    });
    b.platzEinsGeteilt = s.zweck == Stichrundenzweck::PlatzEins && l.size() >= 2
                         && (l[0].first.geteilt()
                             || (s.platzVon > 1 && std::any_of(l.begin(), l.end(), [](const auto &x) { return x.first.geteilt(); })));
    if (const Ablaufbezug bezug = regeln.fehlt ? Ablaufbezug{} : ablaufDesTurniers(t, regeln, false); b.platzEinsGeteilt && bezug.ablauf && !bezug.implizit)
        b.nochEine = std::any_of(bezug.ablauf->stichrunde.begin(), bezug.ablauf->stichrunde.end(), [](const Stichrundenregel &r) { return r.wiederholen; });
    for (const auto &[p, nr] : l)
        b.reihe.push_back({aendertPlaetze(s)
                               ? Platzbereich{s.platzVon + p.von - 1, s.platzVon + p.bis - 1}
                               : p,
                           nr});
    b.berechtigt = a.ergebnis.berechtigt;
    b.weiterGeteilt = a.ergebnis.weiterGeteilt;
    b.imErgebnis = {s.platzVon, s.platzBis};
    return b;
}

static std::string textUmPlatzEins(const Stichrundenbericht &b, const std::string &name, const std::string &reihe)
{
    const std::string x = satz("%1 (Skating): %2.", name, reihe);
    if (b.nochEine)
        return x + satz(" Auch nach der Stichrunde gleich.");
    if (!b.platzEinsGeteilt)
        return x;
    return x + (b.fundstelleGeteilt.empty() ? satz(" Auch nach der Stichrunde gleich: Der Platz bleibt geteilt.")
                                           : satz(" Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie %1).", b.fundstelleGeteilt));
}

std::string stichrundenText(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenbericht b = stichrundenBericht(t, s, regeln);
    if (!b.vorhanden)
        return {};
    std::string reihe;
    for (const auto &[p, nr] : b.reihe)
        reihe += (reihe.empty() ? "" : ", ") + platzText(p) + " Nr. " + std::to_string(nr);
    const std::string berechtigt = b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt);
    const std::string gleich = b.weiterGeteilt.empty() ? std::string() : nummernText(b.weiterGeteilt);
    const std::string umDenLetzten = gleich.empty() ? std::string(".") : satz("; weiterhin gleich um den letzten Platz: %1", gleich) + ".";
    switch (b.zweck) {
    case Stichrundenzweck::PlatzEins:
        return textUmPlatzEins(b, stichrundenName(s), reihe);
    case Stichrundenzweck::Schnitt:
        return satz("Redance am Schnitt nach der %1 (Skating): Rang %2. Weiter: %3", rundenName(t, s.nachRunde), reihe, berechtigt)
               + (gleich.empty() ? std::string(".") : satz("; weiterhin gleich: %1.", gleich));
    case Stichrundenzweck::Qualifikation:
        return satz("Platzierungsrunde zur Qualifikation: Platz %1. Qualifiziert: %2", reihe, berechtigt) + umDenLetzten;
    case Stichrundenzweck::Relegation:
        return satz("Platzierungsrunde zur Relegation: Rang %1. Startplatz in der 1. Bundesliga: %2", reihe, berechtigt) + umDenLetzten;
    case Stichrundenzweck::Meisterschaft:
        break;
    }
    std::string x = satz("Stichrunde zur Meisterschaftsqualifikation (Skating): Rang %1. Berechtigt: %2", reihe, berechtigt);
    if (!gleich.empty())
        x += satz("; weiterhin geteilt (%1): %2", b.fundstelleGeteilt, gleich);
    x += satz(". Im Ergebnis bleibt der geteilte Platz %1 stehen; die Stichrunde entscheidet nur die Berechtigung (%2 und "
              "folgende Ziffer).",
              platzText(b.imErgebnis), b.fundstelleGeteilt);
    return x;
}

bool bleibtGeteilt(const Turnier &t, const Stichrundenanlass &a)
{
    return a.moeglich && t.ablauf.platzGeteilt == a.startnummern; // beide aufsteigend
}

bool stichrundeUmPlatzEinsOffen(const Turnier &t)
{
    if (t.stichrunden.empty() || !platzierungAusgewertet(t))
        return false;
    if (std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&t](const Stichrunde &s) {
            return s.siegerDisqualifiziert && !stichrundeUeberholt(t, s) && !werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar;
        }))
        return true;
    // Hat eine Korrektur den Gleichstand aufgelöst, hält die alte Stichrunde nichts mehr auf.
    const Gesamtergebnis g = gesamtergebnisImTurnier(t);
    return std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&](const Stichrunde &s) {
        // Leeres Regelwerk: geprüft werden nur die Eingaben, wie in wendeStichrundenAn.
        if (!aendertPlaetze(s) || (werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar && !stichrundeUeberholt(t, s)))
            return false;
        if (s.zweck == Stichrundenzweck::Qualifikation)
            return grenzblock(t, g).runde >= 0;
        const int platz = std::max(1, s.platzVon);
        return std::any_of(g.zeilen.begin(), g.zeilen.end(), [platz](const Ergebniszeile &z) { return z.platz.von == platz && z.platz.bis > platz; });
    });
}

std::string stichrundeHaeltErgebnisAuf(const Turnier &t, const Regelwerk &regeln)
{
    // Hat eine Korrektur den Gleichstand aufgelöst, hält die alte Stichrunde wie in weiterHindernis nichts mehr auf (R4-MT-3).
    const auto erledigt = [&t](const Stichrunde &s) {
        return s.zweck != Stichrundenzweck::Relegation && stichrundeUeberholt(t, s) && !stichrundeUmPlatzEinsOffen(t);
    };
    for (const Stichrunde &s : t.stichrunden)
        if (aendertPlaetze(s) && !werteStichrundeImTurnier(t, s, regeln).auswertbar && !erledigt(s))
            return s.zweck == Stichrundenzweck::Qualifikation
                       ? satz("Die Platzierungsrunde zur Qualifikation ist noch nicht ausgewertet; das Endergebnis steht noch nicht fest.")
                       : satz("Die Stichrunde um Platz %1 ist noch nicht ausgewertet; das Endergebnis steht noch nicht fest.",
                              std::max(1, s.platzVon));
    if (stichrundeUmPlatzEins(t, regeln).siegerDisqualifiziert)
        return satz("Der Sieger ist disqualifiziert. Zuerst tanzen die beiden Nächsten um Platz 1; bis dahin steht das Endergebnis nicht fest.");
    // MT3-1: Vorgesehene Stichrunde, weder angesetzt noch „geteilt“ entschieden. Nur im laufenden Ablauf,
    // dort lässt sich die Entscheidung treffen (wie anzeigestand in kern/stammdaten.cpp).
    if (t.ablauf.zustand == Ablaufzustand::Laeuft)
        if (const Stichrundenanlass a = stichrundeUmPlatzEins(t, regeln); a.moeglich && !bleibtGeteilt(t, a))
            return satz("Platz %1 ist geteilt: Stichrunde noch nicht entschieden.", a.platz.von);
    return {};
}

int ausgewerteteStichrunden(const Turnier &t, const Regelwerk &regeln)
{
    return static_cast<int>(std::count_if(t.stichrunden.begin(), t.stichrunden.end(),
                                          [&](const Stichrunde &s) { return werteStichrundeImTurnier(t, s, regeln).auswertbar; }));
}

bool erneuterUploadNoetig(const Turnier &t, const Regelwerk &regeln)
{
    return t.ablauf.esvStichrunden >= 0 && ausgewerteteStichrunden(t, regeln) > t.ablauf.esvStichrunden;
}

} // namespace tz
