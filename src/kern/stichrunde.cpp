#include "kern/stichrunde.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/fundstellen.h"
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
    std::vector<int> gleiche;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.status == Ergebnisstatus::Platziert && z.platz == platz)
            gleiche.push_back(z.startnummer);
    std::vector<int> feld = s.startnummern;
    std::sort(gleiche.begin(), gleiche.end());
    std::sort(feld.begin(), feld.end());
    return gleiche == feld;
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

std::string zustaendigFuerPlatzEins(const Regelwerk &regeln)
{
    const std::string &z = regeln.regeln.zustaendig.gleichstandPlatzEins;
    if (z == "veranstalter")
        return "Veranstalter";
    if (z == "chairperson")
        return "Chairperson";
    return "Turnierleiter";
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
        if (r.zweck == "meisterschaft" || r.zweck == "qualifikation" || r.zweck == "relegation" || !giltFuer(r, t))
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
                                                        : satz("Stichrunde zur Meisterschaftsqualifikation");
}

int stichrundeIndex(const Turnier &t, Stichrundenzweck zweck)
{
    for (std::size_t i = 0; i < t.stichrunden.size(); ++i)
        if (t.stichrunden[i].zweck == zweck)
            return static_cast<int>(i);
    return -1;
}

bool stichrundeUeberholt(const Turnier &t, const Stichrunde &s)
{
    if (t.voll) // öffentliche Fassung (kern/paarsperre.h)
        return stichrundeUeberholt(*t.voll, s);
    if (s.zweck == Stichrundenzweck::Relegation) {
        const Relegationslage l = relegationslage(t, s.platzVon - 1 + s.freiePlaetze);
        return platzierungAusgewertet(t) && (l.feld != s.startnummern || l.frei != s.freiePlaetze || l.runde != s.nachRunde);
    }
    return aendertPlaetze(s) && s.platzVon > 0
        && werteEndrundeImTurnier(t, t.runden.empty() ? Runde() : t.runden.back()).auswertbar
        && !passtZumErgebnis(t, gesamtergebnisOhneStichrunden(t), s);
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
    std::vector<int> angesetzt; // erster Platz schon angesetzter Stichrunden
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins)
            continue;
        if (stichrundeUeberholt(t, s)) {
            a.grund = satz("Die angesetzte %1 passt nicht mehr zum Ergebnis der Endrunde. Sie muss erst entfernt werden.",
                           stichrundenName(s));
            return a;
        }
        angesetzt.push_back(s.platzVon);
    }
    const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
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
    if (a.startnummern.size() < 2) {
        a.startnummern.clear();
        a.platz = {};
        a.grund = !angesetzt.empty()    ? satz("Die Stichrunde um Platz %1 ist schon angesetzt.", angesetzt.front())
                  : plaetze.bis == 0 ? satz("Kein Gleichstand über den letzten berechtigten Platz.")
                  : plaetze.bis > 1 ? satz("Kein Platz von %1 bis %2 ist geteilt.", plaetze.von, plaetze.bis)
                                    : satz("Platz 1 ist nicht geteilt.");
        return a;
    }
    a.moeglich = true;
    return a;
}

Stichrundenanlass stichrundeZurMeisterschaft(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::Meisterschaft;
    if (regeln.fehlt) {
        a.grund = satz("Regelwerk nicht geladen.");
        return a;
    }
    if (const Stichrundenregel *r = relegationsregel(t, regeln)) {
        a.zweck = Stichrundenzweck::Relegation;
        if (t.relegation.empty()) {
            a.grund = satz("Es ist nicht angegeben, wer die Relegation tanzt.");
            return a;
        }
        if (const int i = stichrundeIndex(t, Stichrundenzweck::Relegation); i >= 0) {
            a.grund = stichrundeUeberholt(t, t.stichrunden[static_cast<std::size_t>(i)])
                          ? satz("Die angesetzte %1 passt nicht mehr zum Ergebnis. Sie muss erst entfernt werden.",
                                 stichrundenName(t.stichrunden[static_cast<std::size_t>(i)]))
                          : satz("Die Platzierungsrunde zur Relegation ist schon angesetzt.");
            return a;
        }
        if (!platzierungAusgewertet(t)) {
            a.grund = satz("Die Endrunde ist noch nicht ausgewertet.");
            return a;
        }
        const Relegationslage l = relegationslage(t, r->berechtigt.front());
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
    if (regel->zweck == "qualifikation") {
        a.zweck = Stichrundenzweck::Qualifikation;
        if (const int i = stichrundeIndex(t, Stichrundenzweck::Qualifikation); i >= 0) {
            a.grund = stichrundeUeberholt(t, t.stichrunden[static_cast<std::size_t>(i)])
                          ? satz("Die angesetzte %1 passt nicht mehr zum Ergebnis. Sie muss erst entfernt werden.",
                                 stichrundenName(t.stichrunden[static_cast<std::size_t>(i)]))
                          : satz("Die Platzierungsrunde zur Qualifikation ist schon angesetzt.");
            return a;
        }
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
    s.taenze = t.taenze;                       // 6.5.6.2 (bei Platz eins: Annahme)
    s.wertungsrichterIds = t.wertungsrichterIds;
    s.angesetzt = jetzt;
    s.angesetztDurch = durch;
    // Wertungsrichter nach Gruppen wie in der Runde davor, neu gelost (Formation, G I 18.1).
    if (a.nachRunde >= 0 && a.nachRunde < static_cast<int>(t.runden.size())) {
        const Runde &davor = t.runden[static_cast<std::size_t>(a.nachRunde)];
        s.wrGruppen = davor.wrGruppen;
        s.gleichstandGruppe = davor.gleichstandGruppe;
        verteileWrGruppen(s.wrGruppen, s.wertungsrichterIds, startwert);
        if (const std::string m = wrGruppenHindernis(t, alsRunde(t, s)); !m.empty())
            return nein(m);
    }
    s.wertungen.assign(s.taenze.size(),
                       std::vector<std::vector<int>>(s.startnummern.size(), std::vector<int>(s.wertungsrichterIds.size(), 0)));
    t.stichrunden.push_back(s);
    t.ablauf.platzGeteilt.clear(); // die Stichrunde ersetzt die frühere Entscheidung
    std::string text;
    const std::string eigene = ablauffundstelle(t, regeln, a.zweck);
    if (a.zweck == Stichrundenzweck::Qualifikation)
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
                                 static_cast<int>(t.taenze.size()), regeln);
    if (!s.gleichstandGruppe.empty())
        entscheideMitGruppe(a.ergebnis, t, s);
    return a;
}

std::string stichrundeUnvollstaendig(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
    const std::string was = stichrundenName(s);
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
        if (!aendertPlaetze(s) || s.platzVon <= 0)
            continue;
        // Nur die Prüfung der Eingaben; Hinweise mit Fundstellen braucht es hier nicht.
        Stichrundenauswertung a;
        {
            Regelwerk ohne;
            a = werteStichrundeImTurnier(t, s, ohne);
        }
        // Nach einer Korrektur der Endrunde können andere Paare gleich stehen; die
        // alte Stichrunde sagt über sie nichts, der Platz bleibt dann geteilt.
        if (!a.auswertbar || !passtZumErgebnis(t, g, s))
            continue;
        std::map<int, Platzbereich> rang;
        for (std::size_t i = 0; i < s.startnummern.size() && i < a.ergebnis.rang.size(); ++i)
            rang[s.startnummern[i]] = a.ergebnis.rang[i];
        const Platzbereich vorher{s.platzVon, s.platzBis};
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
            if (it == rang.end() || z.status != Ergebnisstatus::Platziert || (!quali && !(z.platz == vorher)))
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
        if (b.platzEinsGeteilt && b.fundstelleGeteilt.empty())
            x += satz(" Auch nach der Stichrunde gleich: Der Platz bleibt geteilt.");
        else if (b.platzEinsGeteilt)
            x += satz(" Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie %1).", b.fundstelleGeteilt);
        return x;
    }
    if (b.zweck == Stichrundenzweck::Qualifikation) {
        std::string x = satz("Platzierungsrunde zur Qualifikation: Platz %1. Qualifiziert: %2", reihe,
                             (b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt)));
        if (!b.weiterGeteilt.empty())
            x += satz("; weiterhin gleich um den letzten Platz: %1", nummernText(b.weiterGeteilt));
        return x + ".";
    }
    if (b.zweck == Stichrundenzweck::Relegation) {
        std::string x = satz("Platzierungsrunde zur Relegation: Rang %1. Startplatz in der 1. Bundesliga: %2", reihe,
                             (b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt)));
        if (!b.weiterGeteilt.empty())
            x += satz("; weiterhin gleich um den letzten Platz: %1", nummernText(b.weiterGeteilt));
        return x + ".";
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
    if (t.stichrunden.empty() || !platzierungAusgewertet(t))
        return false;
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
