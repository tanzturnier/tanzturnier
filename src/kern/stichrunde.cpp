#include "kern/stichrunde.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
#include "kern/rundenablauf.h"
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
    const std::vector<int> summen = kreuzsummenDerRunde(r);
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

// Teilt genau das Feld der Stichrunde den Platzbereich, um den sie ging?
bool passtZumErgebnis(const Gesamtergebnis &g, const Stichrunde &s)
{
    const Platzbereich platz{s.platzVon, s.platzBis};
    std::vector<int> gleiche;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.status == Ergebnisstatus::Platziert && imUmstrittenen(s, z.platz, platz))
            gleiche.push_back(z.startnummer);
    std::vector<int> feld = s.startnummern;
    std::sort(gleiche.begin(), gleiche.end());
    std::sort(feld.begin(), feld.end());
    return gleiche == feld;
}

} // namespace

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
        if (r.zweck == "meisterschaft" || r.zweck == "siegerDisqualifiziert" || r.zweck == "schnitt"
            || (!r.turnierformen.empty()
                && std::find(r.turnierformen.begin(), r.turnierformen.end(), t.turnierform) == r.turnierformen.end()))
            continue;
        const Platzbereich x = r.zweck == "platzEins" ? Platzbereich{1, 1} : Platzbereich{r.platzVon, r.platzBis};
        p = p.von == 0 ? x : Platzbereich{std::min(p.von, x.von), std::max(p.bis, x.bis)};
    }
    return p;
}

std::string stichrundenName(const Stichrunde &s)
{
    return s.zweck == Stichrundenzweck::PlatzEins ? satz("Stichrunde um Platz %1", std::max(1, s.platzVon))
           : s.zweck == Stichrundenzweck::Schnitt ? satz("Redance am Schnitt")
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

bool stichrundeUeberholt(const Turnier &t, const Stichrunde &s)
{
    if (s.zweck == Stichrundenzweck::Schnitt)
        return !gleicheKreuze(t, s);
    return s.zweck == Stichrundenzweck::PlatzEins && s.platzVon > 0
        && werteEndrundeImTurnier(t, t.runden.empty() ? Runde() : t.runden.back()).auswertbar
        && !passtZumErgebnis(vorDerStichrunde(t, s), s);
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
    if (plaetze.von == 0) {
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
    const bool redanceVorgesehen = regel([](const Stichrundenregel &r) { return r.zweck == "siegerDisqualifiziert"; });
    std::vector<int> angesetzt; // erster Platz schon angesetzter Stichrunden
    int wiederholung = 0;
    bool alleGewertet = true;
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins)
            continue;
        // Auch die unentschiedenen davor sind damit erledigt.
        if (redanceVorgesehen && stichrundeUeberholt(t, s) && siegerNachStichrundeDisqualifiziert(t))
            continue;
        wiederholung = std::max(wiederholung, s.wiederholung + 1);
        alleGewertet = alleGewertet && werteStichrundeImTurnier(t, s, regeln).auswertbar;
        if (stichrundeUeberholt(t, s)) {
            a.grund = satz("Die angesetzte %1 passt nicht mehr zum Ergebnis der Endrunde. Sie muss erst entfernt werden.",
                           stichrundenName(s));
            return a;
        }
        angesetzt.push_back(s.platzVon);
    }
    if (angesetzt.empty())
        if (Stichrundenanlass redance = redanceNachDisqualifikation(t, regeln); redance.moeglich)
            return redance;
    const bool nochmal = !angesetzt.empty() && alleGewertet && regel([](const Stichrundenregel &r) { return r.wiederholen; });
    if (nochmal) {
        angesetzt.clear(); // was danach noch gleich steht, tanzt wieder
        a.wiederholung = wiederholung;
    }
    const Gesamtergebnis g = nochmal ? gesamtergebnisImTurnier(t) : gesamtergebnisOhneStichrunden(t);
    for (const Ergebniszeile &z : g.zeilen) { // bester Platz zuerst
        if (z.status != Ergebnisstatus::Platziert || !z.platz.geteilt() || z.platz.von < plaetze.von || z.platz.von > plaetze.bis
            || z.letzteRunde != a.nachRunde || std::find(angesetzt.begin(), angesetzt.end(), z.platz.von) != angesetzt.end())
            continue;
        if (a.platz.von == 0)
            a.platz = z.platz;
        if (z.platz == a.platz)
            a.startnummern.push_back(z.startnummer);
    }
    std::sort(a.startnummern.begin(), a.startnummern.end());
    if (a.startnummern.size() < 2) {
        a.startnummern.clear();
        a.platz = {};
        a.wiederholung = 0;
        a.grund = !angesetzt.empty()    ? satz("Die Stichrunde um Platz %1 ist schon angesetzt.", angesetzt.front())
                  : plaetze.bis > 1 ? satz("Kein Platz von %1 bis %2 ist geteilt.", plaetze.von, plaetze.bis)
                                    : satz("Platz 1 ist nicht geteilt.");
        return a;
    }
    a.moeglich = true;
    return a;
}

Stichrundenanlass redanceAmSchnitt(const Turnier &t, int ri, int grenze, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Schnitt;
    a.nachRunde = ri;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || b.implizit || !b.ablauf || t.runden[static_cast<std::size_t>(ri)].begegnungen
        || (erfassungsart(t.runden[static_cast<std::size_t>(ri)]) != Erfassungsart::Kreuze && !ajsBuchstaben(t.runden[static_cast<std::size_t>(ri)].ajs.regeln))
        || std::none_of(b.ablauf->stichrunde.begin(), b.ablauf->stichrunde.end(), [](const Stichrundenregel &r) { return r.zweck == "schnitt"; })) {
        a.grund = satz("Das Regelwerk sieht hier keinen Redance am Schnitt vor.");
        return a;
    }
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (istAjsRunde(r)) { // Setzliste: jeder Gleichstand bis zur Grenze zählt, denn er entscheidet über die Paarung (TAF E.1.6)
        const AjsAuswertung e = werteAjsRunde(t, r);
        for (std::size_t i : e.rangfolge) {
            const AjsPaarergebnis &p = e.paare[i];
            if (p.letzter || p.platz.von > grenze)
                break;
            if (p.platz.von == p.platz.bis || !a.startnummern.empty())
                continue;
            for (const AjsPaarergebnis &x : e.paare)
                if (!x.letzter && x.platz == p.platz)
                    a.startnummern.push_back(x.startnummer);
            const bool schon = std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&](const Stichrunde &s) {
                return s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == ri
                       && std::any_of(s.startnummern.begin(), s.startnummern.end(), [&](int nr) { return std::find(a.startnummern.begin(), a.startnummern.end(), nr) != a.startnummern.end(); });
            });
            if (schon) {
                a.startnummern.clear();
                continue;
            }
            a.platz = p.platz;
            a.freiePlaetze = std::min(p.platz.bis, grenze) - p.platz.von + 1;
        }
        a.moeglich = !a.startnummern.empty();
        std::sort(a.startnummern.begin(), a.startnummern.end());
        if (!a.moeglich)
            a.grund = satz("In der Setzliste steht niemand gleich.");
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
    for (const Stichrunde &s : t.stichrunden)
        if (s.zweck == Stichrundenzweck::Schnitt && s.nachRunde == ri
            && std::any_of(s.startnummern.begin(), s.startnummern.end(), [&](int nr) { return std::binary_search(a.startnummern.begin(), a.startnummern.end(), nr); })) {
            a.grund = werteStichrundeImTurnier(t, s, regeln).auswertbar && !stichrundeUeberholt(t, s)
                          ? satz("Auch nach dem Redance stehen am Schnitt noch Paare gleich.")
                          : satz("Der Redance am Schnitt ist schon angesetzt.");
            return a;
        }
    a.moeglich = true;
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

Stichrundenanlass stichrundeZurMeisterschaft(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Meisterschaft;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    if (t.meisterschaftsplaetze <= 0) {
        a.grund = satz("Keine Meisterschaftsqualifikation (keine berechtigten Plätze eingetragen).");
        return a;
    }
    if (!stichrundenVorgesehen(regeln)) {
        a.grund = satz("Das Regelwerk sieht keine Stichrunde vor.");
        return a;
    }
    if (stichrundeIndex(t, Stichrundenzweck::Meisterschaft) >= 0) {
        a.grund = satz("Die Stichrunde zur Meisterschaftsqualifikation ist schon angesetzt.");
        return a;
    }
    const Stichrundenbedarf b = pruefeStichrunde(gesamtergebnisOhneStichrunden(t), t.meisterschaftsplaetze);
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

bool legeStichrundeAn(Turnier &t, const Stichrundenanlass &a, const std::string &jetzt, const std::string &durch,
                      const Regelwerk &regeln, std::string *fehler)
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
    s.wertungen.assign(s.taenze.size(),
                       std::vector<std::vector<int>>(s.startnummern.size(), std::vector<int>(s.wertungsrichterIds.size(), 0)));
    t.stichrunden.push_back(s);
    t.ablauf.platzGeteilt.clear(); // die Stichrunde ersetzt die frühere Entscheidung
    std::string text;
    if (a.siegerDisqualifiziert)
        text = satz("%1 angesetzt, weil der Sieger disqualifiziert ist (%2; Entscheidung: %3): %4, in allen Turniertänzen (Annahme).",
                    stichrundenName(s), tsoFundstelle(regeln, Fundstelle::Disqualifikation), durch, nummernText(s.startnummern));
    else if (a.zweck == Stichrundenzweck::Schnitt)
        text = satz("Redance oder Paper-Redance nach der %1 angesetzt (Kreuzgleichstand, Entscheidung: %2): %3 um %4 freie Plätze in der nächsten Runde.",
                    rundenName(t, a.nachRunde), durch, nummernText(s.startnummern), s.freiePlaetze);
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
    // Je Tanz und Wertungsrichter jeder Platz genau einmal (Skating System Regel 4).
    for (std::size_t d = 0; d < taenze; ++d)
        for (std::size_t w = 0; w < wr; ++w) {
            std::vector<int> plaetze;
            for (std::size_t i = 0; i < n; ++i)
                plaetze.push_back(s.wertungen[d][i][w]);
            std::sort(plaetze.begin(), plaetze.end());
            for (std::size_t i = 0; i < n; ++i)
                if (plaetze[i] != static_cast<int>(i) + 1) {
                    a.fehler.push_back(satz("Tanz %1, Wertungsrichter %2: Plätze 1 bis %3 je genau einmal vergeben.",
                                            taenzeDerStichrunde(t, s)[d], w + 1, n));
                    break;
                }
        }
    if (!a.fehler.empty())
        return a;
    a.auswertbar = true;
    a.ergebnis = werteStichrunde(s.wertungen, s.startnummern, std::max(1, s.freiePlaetze),
                                 static_cast<int>(s.zweck == Stichrundenzweck::Schnitt ? taenze : t.taenze.size()), regeln);
    return a;
}

std::string stichrundeUnvollstaendig(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
    const std::string was = stichrundenName(s);
    if (s.zweck == Stichrundenzweck::Schnitt && stichrundeUeberholt(t, s))
        return satz("%1: passt nach einer Korrektur nicht mehr zu den Kreuzen und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.", was);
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

void wendeStichrundenAn(Gesamtergebnis &g, const Turnier &t)
{
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins || s.platzVon <= 0)
            continue;
        // Nur die Prüfung der Eingaben; Hinweise mit Fundstellen braucht es hier nicht.
        Stichrundenauswertung a;
        {
            Regelwerk ohne;
            a = werteStichrundeImTurnier(t, s, ohne);
        }
        // Nach einer Korrektur der Endrunde können andere Paare gleich stehen; die
        // alte Stichrunde sagt über sie nichts, der Platz bleibt dann geteilt.
        if (!a.auswertbar || !passtZumErgebnis(g, s))
            continue;
        std::map<int, Platzbereich> rang;
        for (std::size_t i = 0; i < s.startnummern.size() && i < a.ergebnis.rang.size(); ++i)
            rang[s.startnummern[i]] = a.ergebnis.rang[i];
        const Platzbereich vorher{s.platzVon, s.platzBis};
        std::vector<std::size_t> block;
        for (std::size_t i = 0; i < g.zeilen.size(); ++i) {
            Ergebniszeile &z = g.zeilen[i];
            const auto it = rang.find(z.startnummer);
            if (it == rang.end() || z.status != Ergebnisstatus::Platziert || !imUmstrittenen(s, z.platz, vorher))
                continue;
            z.platz = {vorher.von + it->second.von - 1, vorher.von + it->second.bis - 1};
            z.nachStichrunde = true;
            block.push_back(i);
        }
        if (block.empty())
            continue;
        // Block nach dem neuen Platz ordnen (die Zeilen stehen zusammenhängend).
        const std::size_t von = block.front(), bis = block.back() + 1;
        std::stable_sort(g.zeilen.begin() + static_cast<long>(von), g.zeilen.begin() + static_cast<long>(bis),
                         [](const Ergebniszeile &x, const Ergebniszeile &y) {
                             if (x.platz.von != y.platz.von)
                                 return x.platz.von < y.platz.von;
                             return x.startnummer < y.startnummer;
                         });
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
    for (const auto &[p, nr] : l)
        b.reihe.push_back({s.zweck == Stichrundenzweck::PlatzEins
                               ? Platzbereich{s.platzVon + p.von - 1, s.platzVon + p.bis - 1}
                               : p,
                           nr});
    b.berechtigt = a.ergebnis.berechtigt;
    b.weiterGeteilt = a.ergebnis.weiterGeteilt;
    b.imErgebnis = {s.platzVon, s.platzBis};
    return b;
}

std::string stichrundenText(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenbericht b = stichrundenBericht(t, s, regeln);
    if (!b.vorhanden)
        return {};
    std::string reihe;
    for (const auto &[p, nr] : b.reihe)
        reihe += (reihe.empty() ? "" : ", ") + platzText(p) + " Nr. " + std::to_string(nr);
    if (b.zweck == Stichrundenzweck::PlatzEins) {
        std::string x = satz("%1 (Skating): %2.", stichrundenName(s), reihe);
        if (b.platzEinsGeteilt)
            x += b.fundstelleGeteilt.empty() ? satz(" Auch nach der Stichrunde gleich.")
                                             : satz(" Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie %1).", b.fundstelleGeteilt);
        return x;
    }
    if (b.zweck == Stichrundenzweck::Schnitt) {
        std::string x = satz("Redance am Schnitt nach der %1 (Skating): Rang %2. Weiter: %3", rundenName(t, s.nachRunde), reihe,
                             (b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt)));
        return x + (b.weiterGeteilt.empty() ? satz(".") : satz("; weiterhin gleich: %1.", nummernText(b.weiterGeteilt)));
    }
    std::string x = satz("Stichrunde zur Meisterschaftsqualifikation (Skating): Rang %1. Berechtigt: %2", reihe,
                         (b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt)));
    if (!b.weiterGeteilt.empty())
        x += satz("; weiterhin geteilt (%1): %2", b.fundstelleGeteilt, nummernText(b.weiterGeteilt));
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
    // Leeres Regelwerk: geprüft werden nur die Eingaben, wie in wendeStichrundenAn.
    const bool offen = std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&t](const Stichrunde &s) {
        return s.zweck == Stichrundenzweck::PlatzEins
            && (!werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar || stichrundeUeberholt(t, s));
    });
    if (!offen || !platzierungAusgewertet(t))
        return false;
    if (std::any_of(t.stichrunden.begin(), t.stichrunden.end(), [&t](const Stichrunde &s) {
            return s.siegerDisqualifiziert && !stichrundeUeberholt(t, s) && !werteStichrundeImTurnier(t, s, Regelwerk()).auswertbar;
        }))
        return true;
    // Hat eine Korrektur den Gleichstand aufgelöst, hält die alte Stichrunde nichts mehr auf.
    const Gesamtergebnis g = gesamtergebnisImTurnier(t);
    return std::any_of(g.zeilen.begin(), g.zeilen.end(),
                       [](const Ergebniszeile &z) { return z.platz.von == 1 && z.platz.bis > 1; });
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
