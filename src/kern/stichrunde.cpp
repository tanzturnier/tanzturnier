#include "kern/stichrunde.h"

#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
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

// Teilt genau das Feld der Stichrunde den Platzbereich, um den sie ging?
bool passtZumErgebnis(const Gesamtergebnis &g, const Stichrunde &s)
{
    const Platzbereich platz{s.platzVon, s.platzBis};
    std::vector<int> gleiche;
    for (const Ergebniszeile &z : g.zeilen)
        if (z.status == Ergebnisstatus::Platziert && z.platz == platz)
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
        if (r.zweck == "meisterschaft"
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
    return s.zweck == Stichrundenzweck::PlatzEins ? "Stichrunde um Platz " + std::to_string(std::max(1, s.platzVon))
                                                  : std::string("Stichrunde zur Meisterschaftsqualifikation");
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
    return s.zweck == Stichrundenzweck::PlatzEins && s.platzVon > 0
        && werteEndrundeImTurnier(t, t.runden.empty() ? Runde() : t.runden.back()).auswertbar
        && !passtZumErgebnis(gesamtergebnisOhneStichrunden(t), s);
}

Stichrundenanlass stichrundeUmPlatzEins(const Turnier &t, const Regelwerk &regeln)
{
    Stichrundenanlass a;
    a.zweck = Stichrundenzweck::PlatzEins;
    a.freiePlaetze = 1;
    if (regeln.fehlt) {
        a.grund = "Regelwerk nicht geladen.";
        return a;
    }
    const Platzbereich plaetze = stichrundenplaetze(t, regeln);
    if (plaetze.von == 0) {
        a.grund = "Das Regelwerk " + (regeln.anzeigename.empty() ? regeln.fassung : regeln.anzeigename)
                  + " sieht keine Stichrunde vor; der Platz bleibt geteilt.";
        return a;
    }
    a.nachRunde = letzteEndrunde(t);
    if (a.nachRunde < 0) {
        a.grund = "Keine Endrunde.";
        return a;
    }
    if (!werteEndrundeImTurnier(t, t.runden.back()).auswertbar) {
        a.grund = "Die Endrunde ist noch nicht ausgewertet.";
        return a;
    }
    std::vector<int> angesetzt; // erster Platz schon angesetzter Stichrunden
    for (const Stichrunde &s : t.stichrunden) {
        if (s.zweck != Stichrundenzweck::PlatzEins)
            continue;
        if (stichrundeUeberholt(t, s)) {
            a.grund = "Die angesetzte " + stichrundenName(s)
                      + " passt nicht mehr zum Ergebnis der Endrunde. Sie muss erst entfernt werden.";
            return a;
        }
        angesetzt.push_back(s.platzVon);
    }
    const Gesamtergebnis g = gesamtergebnisOhneStichrunden(t);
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
        a.grund = !angesetzt.empty()    ? "Die Stichrunde um Platz " + std::to_string(angesetzt.front()) + " ist schon angesetzt."
                  : plaetze.bis > 1 ? "Kein Platz von " + std::to_string(plaetze.von) + " bis " + std::to_string(plaetze.bis) + " ist geteilt."
                                    : std::string("Platz 1 ist nicht geteilt.");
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
        a.grund = "Regelwerk nicht geladen.";
        return a;
    }
    if (t.meisterschaftsplaetze <= 0) {
        a.grund = "Keine Meisterschaftsqualifikation (keine berechtigten Plätze eingetragen).";
        return a;
    }
    if (!stichrundenVorgesehen(regeln)) {
        a.grund = "Das Regelwerk sieht keine Stichrunde vor.";
        return a;
    }
    if (stichrundeIndex(t, Stichrundenzweck::Meisterschaft) >= 0) {
        a.grund = "Die Stichrunde zur Meisterschaftsqualifikation ist schon angesetzt.";
        return a;
    }
    const Stichrundenbedarf b = pruefeStichrunde(gesamtergebnisOhneStichrunden(t), t.meisterschaftsplaetze);
    if (b.gleichstandInEndrunde) {
        a.grund = "Der Gleichstand über den letzten berechtigten Platz liegt in der Endrunde: dort gilt der geteilte "
                  "Platz, eine Stichrunde ist nur für Vor- und Zwischenrunden vorgesehen ("
                  + tsoFundstelle(regeln, Fundstelle::StichrundePflicht) + ").";
        return a;
    }
    if (!b.noetig) {
        a.grund = "Kein Gleichstand über den letzten berechtigten Platz.";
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
        return nein(a.grund.empty() ? "Keine Stichrunde möglich." : a.grund);
    if (a.zweck == Stichrundenzweck::PlatzEins && durch.empty())
        return nein("Wer über die Stichrunde entschieden hat, muss angegeben sein (" + zustaendigFuerPlatzEins(regeln) + ").");
    if (t.taenze.empty())
        return nein("Für das Turnier sind keine Tänze festgelegt.");
    if (t.wertungsrichterIds.empty())
        return nein("Dem Turnier sind keine Wertungsrichter zugeteilt.");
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
    s.wertungen.assign(s.taenze.size(),
                       std::vector<std::vector<int>>(s.startnummern.size(), std::vector<int>(s.wertungsrichterIds.size(), 0)));
    t.stichrunden.push_back(s);
    std::string text;
    if (a.zweck == Stichrundenzweck::PlatzEins)
        text = stichrundenName(s) + " angesetzt (Gleichstand nach Skating, " + tsoFundstelle(regeln, Fundstelle::GleichstandPlatzEins)
               + "; Entscheidung: " + zustaendigFuerPlatzEins(regeln) + ", " + durch + "): " + nummernText(s.startnummern)
               + ", in allen Turniertänzen (Annahme). Nur der geteilte Platz wird entschieden.";
    else
        text = "Stichrunde zur Meisterschaftsqualifikation angesetzt (" + tsoFundstelle(regeln, Fundstelle::StichrundePflicht)
               + "): " + nummernText(s.startnummern) + " auf Platz " + platzText(a.platz) + ", " + std::to_string(a.freiePlaetze)
               + " Platz/Plätze noch berechtigt, alle Turniertänze ("
               + tsoFundstelle(regeln, Fundstelle::StichrundeAlleTaenze) + ")" + (durch.empty() ? "" : "; " + durch) + ".";
    vermerke(t, jetzt, "Stichrunde", text);
    return true;
}

bool entferneStichrunde(Turnier &t, int index, const std::string &jetzt, const std::string &grund)
{
    if (index < 0 || index >= static_cast<int>(t.stichrunden.size()))
        return false;
    const Stichrunde s = t.stichrunden[static_cast<std::size_t>(index)];
    t.stichrunden.erase(t.stichrunden.begin() + index);
    vermerke(t, jetzt, "Stichrunde",
             stichrundenName(s)
                 + " entfernt" + (grund.empty() ? "" : ": " + grund) + ".");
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
                    a.fehler.push_back("Tanz " + taenzeDerStichrunde(t, s)[d] + ", Wertungsrichter " + std::to_string(w + 1)
                                       + ": Plätze 1 bis " + std::to_string(n) + " je genau einmal vergeben.");
                    break;
                }
        }
    if (!a.fehler.empty())
        return a;
    a.auswertbar = true;
    a.ergebnis = werteStichrunde(s.wertungen, s.startnummern, std::max(1, s.freiePlaetze),
                                 static_cast<int>(t.taenze.size()), regeln);
    return a;
}

std::string stichrundeUnvollstaendig(const Turnier &t, const Stichrunde &s, const Regelwerk &regeln)
{
    const Stichrundenauswertung a = werteStichrundeImTurnier(t, s, regeln);
    const std::string was = stichrundenName(s);
    if (stichrundeUeberholt(t, s))
        return was + ": passt nicht mehr zum Ergebnis der Endrunde und zählt nicht. Bitte entfernen und, wenn nötig, neu ansetzen.";
    if (a.auswertbar)
        return {};
    if (!a.fehler.empty())
        return was + ": " + a.fehler.front();
    return was + ": Wertung noch nicht vollständig eingegeben.";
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
            if (it == rang.end() || z.status != Ergebnisstatus::Platziert || !(z.platz == vorher))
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
        std::string x = stichrundenName(s) + " (Skating): " + reihe + ".";
        if (b.platzEinsGeteilt)
            x += " Auch nach der Stichrunde gleich: Platz bleibt geteilt (Annahme wie " + b.fundstelleGeteilt + ").";
        return x;
    }
    std::string x = "Stichrunde zur Meisterschaftsqualifikation (Skating): Rang " + reihe + ". Berechtigt: "
                    + (b.berechtigt.empty() ? std::string("–") : nummernText(b.berechtigt));
    if (!b.weiterGeteilt.empty())
        x += "; weiterhin geteilt (" + b.fundstelleGeteilt + "): " + nummernText(b.weiterGeteilt);
    x += ". Im Ergebnis bleibt der geteilte Platz " + platzText(b.imErgebnis)
         + " stehen; die Stichrunde entscheidet nur die Berechtigung (" + b.fundstelleGeteilt + " und folgende Ziffer).";
    return x;
}

} // namespace tz
