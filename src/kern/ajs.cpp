#include "kern/ajs.h"
#include "kern/ajs24.h"
#include "kern/satz.h"
#include "kern/rundenablauf.h"

#include "kern/ablauf.h"
#include "kern/engine.h"
#include "kern/formation.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <tuple>

namespace tz {

namespace {

bool enthaelt(const std::vector<std::string> &l, const std::string &s)
{
    return std::find(l.begin(), l.end(), s) != l.end();
}
bool enthaeltZahl(const std::vector<int> &l, int x) { return std::find(l.begin(), l.end(), x) != l.end(); }

std::string zahlenText(const std::vector<int> &l)
{
    std::string s;
    for (std::size_t i = 0; i < l.size(); ++i)
        s = i == 0 ? std::to_string(l[i]) : i + 1 == l.size() ? satz("%1 oder %2", s, l[i]) : s + ", " + std::to_string(l[i]);
    return s;
}

// Festkomma-Text: wert / 10^stellen mit Komma, genau `stellen` Nachkommastellen.
std::string festkomma(long long wert, int stellen)
{
    const bool negativ = wert < 0;
    if (negativ)
        wert = -wert;
    long long teiler = 1;
    for (int i = 0; i < stellen; ++i)
        teiler *= 10;
    std::string nach = std::to_string(wert % teiler);
    while (static_cast<int>(nach.size()) < stellen)
        nach.insert(nach.begin(), '0');
    return (negativ ? "-" : "") + std::to_string(wert / teiler) + (stellen > 0 ? "," + nach : "");
}

// Rundung „halb von der Null weg“ von zaehler/nenner (nenner > 0).
long long rundeHalbWeg(long long zaehler, long long nenner)
{
    if (zaehler >= 0)
        return (2 * zaehler + nenner) / (2 * nenner);
    return -((-2 * zaehler + nenner) / (2 * nenner));
}

// Blockierende Mängel der Festlegung, unabhängig vom Turnier. `verlangt` wie bei werteAjs.
void pruefeToleranz(const AjsRunde &a, std::vector<std::string> &f)
{
    const AjsRegeln &g = a.regeln;
    if (ajsMitSkating(g) || ajsOhneToleranz(g))
        return; // Skating, Noten, Buchstaben, Klassen: keine Toleranz
    if (a.toleranz <= 0)
        f.push_back(satz("Toleranz für diese Runde nicht gewählt (Pflichtauswahl)."));
    else if (!g.toleranzen.empty() && !enthaeltZahl(g.toleranzen, a.toleranz))
        f.push_back(satz("Toleranz %1 ist in AJS %2 nicht vorgesehen.", ajsToleranzText(a.toleranz), g.fassung));
}

void pruefeGruppen(const AjsRunde &a, std::vector<std::string> &f)
{
    const AjsRegeln &g = a.regeln;
    std::set<int> gesehen;
    std::size_t zahl = 0;
    for (std::size_t i = 0; i < a.gruppen.size(); ++i) {
        for (int id : a.gruppen[i])
            if (!gesehen.insert(id).second)
                f.push_back(satz("Ein Wertungsrichter steht in mehr als einer Gruppe."));
        zahl += a.gruppen[i].size();
        if (std::any_of(a.gruppen[i].begin(), a.gruppen[i].end(), [&](int id) { return !enthaeltZahl(a.ausgefallen, id); }))
            continue;
        f.push_back(ajsMitSkating(g) ? satz("Die Runde hat keinen (nicht ausgefallenen) Wertungsrichter.")
                                     : satz("Gruppe %1 hat keinen (nicht ausgefallenen) Wertungsrichter.", g.gruppen[i]));
    }
    if (!g.wertungsrichter.empty() && !enthaeltZahl(g.wertungsrichter, static_cast<int>(zahl)))
        f.push_back(satz("%1 Wertungsrichter zugeordnet; AJS %2 sieht %3 vor.", zahl, g.fassung, zahlenText(g.wertungsrichter)));
    if (!g.gruppenGleichGross)
        return;
    for (std::size_t i = 1; i < a.gruppen.size(); ++i)
        if (a.gruppen[i].size() != a.gruppen[0].size()) {
            f.push_back(satz("Die Gruppen sind nicht gleich groß (%1 / %2).", a.gruppen[0].size(), a.gruppen[i].size()));
            break;
        }
}

std::vector<std::string> festlegungsfehler(const AjsRunde &a, int verlangt)
{
    std::vector<std::string> f;
    const AjsRegeln &g = a.regeln;
    if (!g.verfahren.empty() && !ajsVerfahrenUmgesetzt(g.verfahren)) {
        f.push_back(satz("AJS-Verfahren „%1“ (Fassung %2) ist in diesem Programm nicht umgesetzt – es wird nicht gerechnet.",
                         g.verfahren, g.fassung));
        return f;
    }
    if (!g.vorhanden) {
        f.push_back(satz("Die Runde hat keine lesbaren AJS-Regeldaten (Fassung %1).", g.fassung));
        return f;
    }
    const bool skating = ajsMitSkating(g);
    if (skating && !enthaeltZahl(ajsKriterienwahl(g), a.kriterien))
        f.push_back(satz("Zahl der Wertungskriterien für diese Runde nicht gewählt."));
    if (skating && verlangt == 0)
        f.push_back(satz("Zahl der verlangten Kreuze fehlt."));
    pruefeToleranz(a, f);
    if (a.gruppen.size() != g.gruppen.size())
        f.push_back(satz("Die Wertungsrichter sind nicht den %1 Gruppen zugeordnet.", g.gruppen.size()));
    else
        pruefeGruppen(a, f);
    return f;
}

AjsKomponentenergebnis komponenteAjs3(const AjsRegeln &g, const std::string &kuerzel, std::vector<int> ids,
                                      std::vector<int> werte, int toleranz)
{
    AjsKomponentenergebnis k;
    k.kuerzel = kuerzel;
    k.wertungsrichterIds = std::move(ids);
    k.werte = std::move(werte);
    const std::size_t n = k.werte.size();
    k.gestrichen.assign(n, false);
    if (n == 0)
        return k;
    std::vector<int> s = k.werte;
    std::sort(s.begin(), s.end());
    k.median2 = n % 2 ? 2 * s[n / 2] : s[n / 2 - 1] + s[n / 2];
    long long summe = 0, anzahl = 0, alle = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const int abstand = std::abs(2 * k.werte[i] - k.median2);
        const bool drin = g.grenzenEinschliessen ? abstand <= 2 * toleranz : abstand < 2 * toleranz;
        k.gestrichen[i] = !drin;
        alle += k.werte[i];
        if (drin) {
            summe += k.werte[i];
            ++anzahl;
        }
    }
    if (anzahl == 0) { // Rückfall "mittelAlle"
        k.rueckfall = true;
        summe = alle;
        anzahl = static_cast<long long>(n);
    }
    // Hundertstel → Tausendstel: 10·Σ/n, gerundet „halb von der Null weg“.
    k.ergebnis = static_cast<int>(rundeHalbWeg(10 * summe, anzahl));
    return k;
}

// Verfahren "notensumme@1" (WDSF Team Match, G.2): alle Noten eines Auftritts addiert.
AjsKomponentenergebnis notensumme(const std::string &kuerzel, std::vector<int> ids, std::vector<int> werte)
{
    AjsKomponentenergebnis k;
    k.kuerzel = kuerzel;
    for (int w : werte)
        k.ergebnis += 10 * w; // Hundertstel → Tausendstel
    k.gestrichen.assign(werte.size(), false);
    k.wertungsrichterIds = std::move(ids);
    k.werte = std::move(werte);
    return k;
}

// Verfahren "buchstaben@1" und "einstufung@1": Werte je WR wie erfasst. Das Ergebnis ist die Summe, bei der
// Einstufung die höchste Stufe, für die mehr als die Hälfte ist.
AjsKomponentenergebnis stufensumme(const AjsKomponentenregel &kr, bool mehrheit, std::vector<int> ids, std::vector<int> werte)
{
    AjsKomponentenergebnis k = notensumme(kr.kuerzel, std::move(ids), std::move(werte));
    if (mehrheit && !k.werte.empty()) {
        std::vector<int> s = k.werte;
        std::sort(s.begin(), s.end(), std::greater<int>());
        k.ergebnis = 10 * s[s.size() / 2];
    }
    return k;
}

const AjsKomponentenregel *stufenDerSpalte(const AjsRegeln &g, int spalte)
{
    for (const AjsKomponentenregel &k : g.komponenten)
        if (k.wert == spalte && !k.stufen.empty())
            return &k;
    return nullptr;
}

// Hinweise zu den Buchstaben eines WR: andere Zahl als vorgesehen, oder besserer Buchstabe bei weniger Punkten (E.1.6).
void pruefeBuchstaben(const AjsRunde &a, const std::vector<int> &nummern, int id, AjsAuswertung &e)
{
    const AjsRegeln &g = a.regeln;
    const auto lage = [&](int nr) {
        const AjsEintrag *x = ajsWertung(a, 0, nr, id);
        int buchstabe = 0, punkte = 0;
        for (const AjsKomponentenregel &k : g.komponenten)
            (k.stufen.empty() ? punkte : buchstabe) += std::max(0, ajsWert(x, k.wert));
        return std::pair<int, int>{buchstabe, punkte};
    };
    std::map<int, int> zahl;
    std::vector<std::pair<int, int>> zettel;
    for (int nr : nummern) {
        zettel.push_back(lage(nr));
        ++zahl[zettel.back().first];
    }
    const int soll = ajsBuchstabenJeWr(g, static_cast<int>(nummern.size()));
    for (const AjsKomponentenregel &k : g.komponenten)
        for (const auto &[name, wert] : k.stufen)
            if (soll > 0 && wert >= 100 && zahl[wert] != soll && (zahl[wert] > soll || static_cast<int>(nummern.size()) >= 4 * soll))
                e.hinweise.push_back(satz("Wertungsrichter (ID %1): Buchstabe %2 %3-mal vergeben, vorgesehen %4-mal.", id, name, zahl[wert], soll));
    for (std::size_t x = 0; x < zettel.size(); ++x)
        for (std::size_t y = 0; y < zettel.size(); ++y)
            if (zettel[x].first > zettel[y].first && zettel[x].second < zettel[y].second) {
                e.hinweise.push_back(satz("Wertungsrichter (ID %1): Nr. %2 hat den besseren Buchstaben als Nr. %3, aber weniger Punkte.", id, nummern[x], nummern[y]));
                return; // einer genügt
            }
}

} // namespace

bool ajsNotensumme(const AjsRegeln &g) { return g.verfahren == kNotensumme; }
bool ajsBuchstaben(const AjsRegeln &g) { return g.verfahren == kBuchstaben; }
int ajsBuchstabenJeWr(const AjsRegeln &g, int starter) { return std::min(g.buchstabenJeWr, starter >= 16 ? 4 : starter >= 10 ? 2 : 1); }
bool ajsEinstufung(const AjsRegeln &g) { return g.verfahren == kEinstufung; }
bool istSichtung(const Turnier &t) { return !t.runden.empty() && ajsEinstufung(t.runden.back().ajs.regeln); }
std::map<int, std::string> sichtungsklassen(const Turnier &t)
{
    std::map<int, std::string> k;
    if (!istSichtung(t))
        return k;
    if (const AjsAuswertung e = werteAjsRunde(t, t.runden.back()); e.auswertbar)
        for (const AjsPaarergebnis &p : e.paare)
            if (!p.letzter && !p.klasse.empty())
                k[p.startnummer] = p.klasse;
    return k;
}
Gesamtergebnis nachKlassen(const Turnier &t, Gesamtergebnis g)
{
    if (!istSichtung(t))
        return g;
    const std::map<int, std::string> klassen = sichtungsklassen(t);
    std::map<std::string, std::size_t> zuerst; // je Klasse die Stelle, an der sie zuerst vorkommt
    std::map<int, std::size_t> stelle;
    for (std::size_t i = 0; i < g.zeilen.size(); ++i) {
        const auto k = klassen.find(g.zeilen[i].startnummer);
        stelle[g.zeilen[i].startnummer] = k == klassen.end() ? g.zeilen.size() : zuerst.try_emplace(k->second, i).first->second;
    }
    std::stable_sort(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &a, const Ergebniszeile &b) {
        return std::pair(stelle[a.startnummer], a.startnummer) < std::pair(stelle[b.startnummer], b.startnummer);
    });
    return g;
}
bool ajsOhneToleranz(const AjsRegeln &g) { return ajsNotensumme(g) || ajsBuchstaben(g) || ajsEinstufung(g); }

// Aus dem Bausteinkatalog (kern/verfahren.h): AJS-Verfahren = Bausteine mit AJS-Erfassung.
bool ajsVerfahrenUmgesetzt(const std::string &kennung)
{
    const Auswertungsbaustein *b = findeAuswertung(kennung);
    return b && b->erfassung.art == Erfassungsart::AjsWerte;
}

std::vector<std::string> ajsVerfahrenListe()
{
    std::vector<std::string> l;
    for (const Auswertungsbaustein &b : auswertungsbausteine())
        if (b.erfassung.art == Erfassungsart::AjsWerte)
            l.push_back(b.kennung);
    return l;
}

int ajsWertAusEingabe(const std::string &roh)
{
    std::string e;
    for (char c : roh)
        if (c != ' ' && c != '\t')
            e += c;
    if (e.empty())
        return -1;
    const std::size_t komma = e.find_first_of(",.");
    auto nurZiffern = [](const std::string &s) {
        return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    if (komma != std::string::npos) {
        const std::string vor = e.substr(0, komma), nach = e.substr(komma + 1);
        if (!nurZiffern(vor) || vor.size() > 2 || (!nach.empty() && !nurZiffern(nach)) || nach.size() > 2)
            return -1;
        int h = std::stoi(vor) * 100;
        if (nach.size() == 1)
            h += (nach[0] - '0') * 10;
        else if (nach.size() == 2)
            h += std::stoi(nach);
        return h;
    }
    if (!nurZiffern(e) || e.size() > 4)
        return -1;
    if (e.size() > 1 && e.front() == '0')
        return -1; // „05“: 0,5 oder 5? Lieber nachfragen als raten
    const int z = std::stoi(e);
    if (e.size() <= 2 && z <= 10)
        return z * 100;
    if (e.size() == 2)
        return z * 10;
    return z;
}

std::string ajsWertText(int h) { return festkomma(h, 2); }
std::string ajsWertText(int h, const AjsRegeln &g, int spalte)
{
    if (const AjsKomponentenregel *k = stufenDerSpalte(g, spalte))
        for (const auto &[name, wert] : k->stufen)
            if (wert == h)
                return name;
    if (g.schritt % 100 == 0 && h % 100 == 0) // nur ganze Punkte
        return std::to_string(h / 100);
    return g.schritt % 10 == 0 && h % 10 == 0 ? festkomma(h / 10, 1) : festkomma(h, 2);
}

int ajsWertAusEingabe(const std::string &roh, const AjsRegeln &g, int spalte)
{
    if (const AjsKomponentenregel *k = stufenDerSpalte(g, spalte)) {
        const auto klein = [](std::string s) {
            std::erase_if(s, [](char c) { return c == ' ' || c == '\t'; });
            for (char &c : s)
                if (c >= 'A' && c <= 'Z')
                    c = static_cast<char>(c - 'A' + 'a');
            return s == "-" ? std::string("–") : s;
        };
        for (const auto &[name, wert] : k->stufen)
            if (klein(name) == klein(roh))
                return wert;
        return -1;
    }
    const int h = ajsWertAusEingabe(roh);
    // Ohne Komma stehen in Zehntelschritten höchstens „100“ (10,0) und zwei Ziffern.
    if (g.schritt % 10 == 0 && h == 100 && std::count_if(roh.begin(), roh.end(), [](char c) { return c >= '0' && c <= '9'; }) == 3
        && roh.find_first_of(",.") == std::string::npos)
        return 1000;
    return h;
}

std::string ajsPunkteText(int t) { return festkomma(t, 3); }
std::string ajsToleranzText(int h) { return h % 10 == 0 ? festkomma(h / 10, 1) : festkomma(h, 2); }

bool ajsStufenspalte(const AjsRegeln &g, int spalte) { return stufenDerSpalte(g, spalte) != nullptr; }

bool ajsWertFehlt(int h, const AjsRegeln &g, int spalte)
{
    if (h >= 0)
        return false;
    const AjsKomponentenregel *k = stufenDerSpalte(g, spalte);
    return !k || std::none_of(k->stufen.begin(), k->stufen.end(), [](const auto &s) { return s.second == 0; });
}

std::string pruefeAjsWert(int h, const AjsRegeln &g, int spalte)
{
    if (const AjsKomponentenregel *k = stufenDerSpalte(g, spalte)) {
        std::string namen;
        for (const auto &[name, wert] : k->stufen) {
            if (wert == h)
                return {};
            namen += (namen.empty() ? "" : ", ") + name;
        }
        return satz("Hier gibt es nur %1.", namen);
    }
    int hoechstens = g.wertMax;
    for (const AjsKomponentenregel &k : g.komponenten)
        if (k.wert == spalte && k.hoechstens > 0)
            hoechstens = k.hoechstens;
    if (h < g.wertMin || h > hoechstens)
        return satz("Wert %1 liegt außerhalb von %2 bis %3.", ajsWertText(h, g), ajsWertText(g.wertMin, g), ajsWertText(hoechstens, g));
    if (g.schritt > 0 && (h - g.wertMin) % g.schritt != 0)
        return satz("Wert %1 liegt nicht im Raster von %2.", ajsWertText(h, g), ajsWertText(g.schritt, g));
    return {};
}

std::string ajsRundentyp(int paare, bool endrunde)
{
    if (endrunde || paare <= 6)
        return "finale";
    if (paare <= 12)
        return "halbfinale";
    if (paare <= 24)
        return "viertelfinale";
    return "vorrunde";
}

namespace {

bool geltungKennt(const AjsRegeln &g, const std::string &form, const std::string &typ)
{
    for (const AjsGeltung &x : g.geltung)
        if (enthaelt(x.formen, form) && enthaelt(x.runden, typ))
            return true;
    return false;
}

bool geltungKenntForm(const AjsRegeln &g, const std::string &form)
{
    for (const AjsGeltung &x : g.geltung)
        if (enthaelt(x.formen, form))
            return true;
    return false;
}

std::string startgruppenText(const AjsRegeln &g)
{
    std::string s;
    for (const auto &x : g.startgruppen)
        s += (s.empty() ? "" : ", ") + x;
    return s;
}

} // namespace

std::string ajsRundentypImTurnier(const AjsRegeln &g, const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return "vorrunde";
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const int paare = static_cast<int>(r.startnummern.size());
    const std::string typ = ajsRundentyp(paare, istPlatzierungsrunde(r));
    if (typ == "finale")
        return typ;
    if (ri == 0) {
        // WDSF Rules E.8.1.1: Erst ab 13 Paaren gehört immer eine erste Runde dazu, darunter kann das Halbfinale die erste sein.
        // Was danach kommt, sagt die nächste Runde oder die Kreuzvorgabe. Andere Wettbewerbsarten (ShowDance …) werten ab der ersten Runde absolut.
        if ((!t.wettbewerbsart.empty() && t.wettbewerbsart != "Einzel") || (t.runden.size() == 1 && r.zuQualifizieren <= 0))
            return typ;
        const bool finaleFolgt = t.runden.size() > 1 ? istPlatzierungsrunde(t.runden[1]) : folgtFinaleNachVorgabe(r);
        return paare <= 12 && finaleFolgt ? "halbfinale" : "vorrunde";
    }
    if (paare >= 25 && paare <= 28 && geltungKennt(g, t.turnierform, "viertelfinale"))
        return "viertelfinale";
    if (paare >= 13 && paare <= 14 && geltungKennt(g, t.turnierform, "halbfinale")) {
        const int vorher = static_cast<int>(t.runden[static_cast<std::size_t>(ri) - 1].startnummern.size());
        if (!geltungKennt(g, t.turnierform, "viertelfinale") || vorher <= 28)
            return "halbfinale";
    }
    // Noch mehr Gleichstehende: Folgt das Finale, ist es das Halbfinale, auch mit 15 und mehr Paaren.
    if (typ == "viertelfinale" && folgtFinaleNachVorgabe(r) && geltungKennt(g, t.turnierform, "halbfinale")
        && !geltungKennt(g, t.turnierform, "viertelfinale"))
        return "halbfinale";
    return typ;
}

AjsToleranzvorgabe ajsToleranzvorgabe(const AjsRegeln &g, const std::string &form, const std::string &typ)
{
    AjsToleranzvorgabe v;
    for (const AjsGeltung &x : g.geltung) {
        if (!enthaelt(x.formen, form) || !enthaelt(x.runden, typ))
            continue;
        v.geltung = true;
        v.chairperson = x.festlegung == "chairperson";
        v.ermessen = x.ermessen;
        for (const auto &[rt, h] : x.toleranz)
            if (rt == typ)
                v.hundertstel = h;
        if (v.hundertstel == 0 && !v.chairperson)
            v.hundertstel = g.toleranzVorgabe;
        return v;
    }
    v.hundertstel = g.toleranzVorgabe;
    return v;
}

// Wertungen dieser Art, die eine Phase des Ablaufs (mit `phase`: nur diese) zulässt.
static std::vector<const Wertungsschema *> ajsSchemata(const Ablaufbezug &b, const std::string &phase)
{
    std::vector<const Wertungsschema *> l;
    for (const Phase &p : b.ablauf->phasen)
        if (phase.empty() || p.id == phase || (b.implizit && !b.ablauf->phase(phase)))
            for (const Phase *v : phasenvarianten(p))
                if (const Wertungsschema *w = b.daten->wertung(v->wertung); w && w->erfassung == "ajsWerte")
                    l.push_back(w);
    return l;
}

const AjsRegeln &ajsRegelnFuer(const Regelwerk &regeln, const Turnier &t, int ri)
{
    static const AjsRegeln keine;
    if (regeln.ablaeufe.ablaeufe.empty() || regeln.ablaeufe.implizit)
        return regeln.regeln.ajs;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    // Lässt eine Phase des Ablaufs (mit `ri`: die der Runde) eine Wertung dieser Art zu?
    const std::string phase = b.ablauf && ri >= 0 && ri < static_cast<int>(t.runden.size()) ? phaseImAblauf(t, ri, b) : std::string();
    std::vector<const Wertungsschema *> schemata;
    if (b.ablauf)
        schemata = ajsSchemata(b, phase);
    if (b.implizit) {
        if (b.ablauf && schemata.empty())
            return keine;
        const auto &arten = regeln.regeln.ajs.wettbewerbsarten;
        return arten.empty() || enthaelt(arten, t.wettbewerbsart.empty() ? std::string(kArtOhneAngabe) : t.wettbewerbsart)
                   ? regeln.regeln.ajs
                   : keine;
    }
    for (const Wertungsschema *w : schemata)
        if (w->ajs.regeln.vorhanden)
            return w->ajs.regeln;
    return keine;
}

namespace {
// Eigener Ablauf mit AJS (WDSF-Formation): jede Runde, in der die Phase es
// verlangt, ohne Rundentypen nach der Paarzahl.
bool eigenerAjsAblauf(const Regelwerk &regeln, const Turnier &t, int ri)
{
    const AjsRegeln &g = ajsRegelnFuer(regeln, t, ri);
    return g.vorhanden && &g != &regeln.regeln.ajs;
}

// Ist die absolute Wertung die Vorgabe der Phase (sonst nur wählbar)?
bool ajsIstVorgabe(const Regelwerk &regeln, const Turnier &t, int ri)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (!b.ablauf)
        return false;
    const std::string phase = ri >= 0 && ri < static_cast<int>(t.runden.size()) ? phaseImAblauf(t, ri, b) : std::string();
    return std::any_of(b.ablauf->phasen.begin(), b.ablauf->phasen.end(), [&](const Phase &p) {
        const Wertungsschema *w = b.daten->wertung(p.wertung);
        return (phase.empty() || p.id == phase) && w && w->erfassung == "ajsWerte";
    });
}
} // namespace

std::string ajsWertungsrichterHinweis(const Regelwerk &regeln, const Turnier &t)
{
    const AjsRegeln &g = ajsRegelnFuer(regeln, t);
    if (!g.vorhanden || (g.wertungsrichter.empty() && !g.ungeradeWertungsrichter) || !geltungKenntForm(g, t.turnierform))
        return {};
    if (!g.startgruppen.empty() && !enthaelt(g.startgruppen, t.startgruppe))
        return {};
    const int n = static_cast<int>(t.wertungsrichterIds.size());
    if (g.ungeradeWertungsrichter)
        return n > 0 && n % 2 == 0 ? satz("%1 Wertungsrichter: Für AJS %2 ist eine ungerade Zahl vorgesehen. Gerechnet wird trotzdem.", n, g.fassung)
                                   : std::string();
    if (enthaeltZahl(g.wertungsrichter, n))
        return {};
    bool ermessen = true;
    for (const AjsGeltung &x : g.geltung)
        if (enthaelt(x.formen, t.turnierform) && !x.ermessen)
            ermessen = false;
    return satz(
        "%1 Wertungsrichter sind für die absolute Wertung (AJS %2) nicht geeignet; %3 sind %4 nötig (gleich große Gruppen).", n,
        g.fassung, (ermessen ? satz("falls AJS gewählt wird,") : satz("für %1 ist AJS vorgesehen,", t.turnierform)),
        zahlenText(g.wertungsrichter));
}

AjsGeltungspruefung ajsVorgesehen(const Regelwerk &regeln, const Turnier &t, int ri)
{
    if (eigenerAjsAblauf(regeln, t, ri)) {
        AjsGeltungspruefung p = ajsVorgesehen(regeln, t, 0, false);
        if (p.vorhanden && !ajsIstVorgabe(regeln, t, ri)) {
            p.vorgesehen = false;
            p.text = satz("AJS %1 ist für %2 in dieser Runde wählbar.", ajsRegelnFuer(regeln, t, ri).fassung, t.turnierform);
        }
        return p;
    }
    const int paare = ri >= 0 && ri < static_cast<int>(t.runden.size())
                          ? static_cast<int>(t.runden[static_cast<std::size_t>(ri)].startnummern.size())
                          : 0;
    const bool endrunde = ri >= 0 && ri < static_cast<int>(t.runden.size())
                          && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]);
    const std::string typ = ajsRundentypImTurnier(regeln.regeln.ajs, t, ri);
    AjsGeltungspruefung p = ajsVorgesehen(regeln, t, paare, endrunde);
    if (!p.vorhanden || typ == ajsRundentyp(paare, endrunde))
        return p;
    // Gleichstands-Ausnahme (AJS-A8): neu mit dem Rundentyp der Folgerunde prüfen.
    const AjsRegeln &g = regeln.regeln.ajs;
    const AjsToleranzvorgabe v = ajsToleranzvorgabe(g, t.turnierform, typ);
    const bool gruppe = g.startgruppen.empty() || enthaelt(g.startgruppen, t.startgruppe);
    p.vorgesehen = v.geltung && !v.ermessen && gruppe;
    p.text
        = p.vorgesehen
              ? satz("AJS %1 ist für %2 vorgesehen (%3, %4 Paare nach Gleichstand an der Grenze, HB 4.2: höchstens 7 je Heat).",
                     g.fassung, t.turnierform, typ, paare)
              : satz("AJS %1 ist nach Ermessen wählbar für %2 (%3, %4 Paare nach Gleichstand an der Grenze, HB 4.2: höchstens 7 "
                     "je Heat).",
                     g.fassung, t.turnierform, typ, paare);
    if (!v.geltung || !gruppe)
        p.text = satz("AJS %1 ist für %2 im Rundentyp „%3“ nicht vorgesehen; trotzdem wählbar.", g.fassung, t.turnierform, typ);
    return p;
}

AjsGeltungspruefung ajsVorgesehen(const Regelwerk &regeln, const Turnier &t, int paare, bool endrunde)
{
    AjsGeltungspruefung p;
    const AjsRegeln &g = ajsRegelnFuer(regeln, t);
    if (!g.vorhanden) {
        p.text = satz("Das Regelwerk %1 sieht keine absolute Wertung vor.", regeln.anzeigename);
        return p;
    }
    if (!ajsVerfahrenUmgesetzt(g.verfahren)) {
        p.text = satz("AJS-Verfahren „%1“ ist in diesem Programm nicht umgesetzt.", g.verfahren);
        return p;
    }
    p.vorhanden = true;
    if (&g != &regeln.regeln.ajs && !ajsIstVorgabe(regeln, t, -1)) {
        p.text = satz("AJS %1 ist für %2 in dieser Runde wählbar.", g.fassung, t.turnierform);
        return p;
    }
    if (&g != &regeln.regeln.ajs) {
        p.vorgesehen = true;
        p.text = satz("AJS %1 ist für %2 in dieser Runde vorgesehen.", g.fassung, t.turnierform);
        return p;
    }
    const std::string typ = ajsRundentyp(paare, endrunde);
    const AjsToleranzvorgabe v = ajsToleranzvorgabe(g, t.turnierform, typ);
    const bool gruppe = g.startgruppen.empty() || enthaelt(g.startgruppen, t.startgruppe);
    p.vorgesehen = v.geltung && !v.ermessen && gruppe;
    if (p.vorgesehen)
        p.text = satz("AJS %1 ist für %2 (%3) vorgesehen.", g.fassung, t.turnierform, typ);
    else if (!gruppe)
        p.text
            = satz("AJS %1 gilt laut Regelwerk nur für die Startgruppe(n) %2; trotzdem wählbar.", g.fassung, startgruppenText(g));
    else if (v.geltung && v.ermessen)
        p.text = satz("AJS %1 ist für %2 (%3) nach Ermessen des Sports Director wählbar, nicht vorgesehen.", g.fassung,
                      t.turnierform, typ);
    else
        p.text = satz("AJS %1 ist für %2 im Rundentyp „%3“ nicht vorgesehen; trotzdem wählbar.", g.fassung,
                      (t.turnierform.empty() ? satz("diese Turnierform") : t.turnierform), typ);
    return p;
}

std::vector<std::vector<int>> schlageAjsGruppenVor(const std::vector<int> &ids, int gruppen)
{
    std::vector<std::vector<int>> l(static_cast<std::size_t>(std::max(gruppen, 1)));
    for (std::size_t i = 0; i < ids.size(); ++i)
        l[i % l.size()].push_back(ids[i]);
    return l;
}

// Hülle über der Facette Erfassung (kern/verfahren.h, Entwurf 5.1).
bool istAjsRunde(const Runde &r) { return erfassungsart(r) == Erfassungsart::AjsWerte; }

AjsTanzart ajsTanzart(const Runde &r, int tanz)
{
    if (tanz < 0 || tanz >= static_cast<int>(r.ajs.tanzarten.size()))
        return AjsTanzart::Gruppe;
    return r.ajs.tanzarten[static_cast<std::size_t>(tanz)];
}

bool istAjsSolotanz(const Runde &r, int tanz)
{
    return !r.ajs.regeln.immerZweiWerte && ajsTanzart(r, tanz) == AjsTanzart::Solo;
}

int ajsGruppeVon(const AjsRunde &a, int id)
{
    for (std::size_t i = 0; i < a.gruppen.size(); ++i)
        if (enthaeltZahl(a.gruppen[i], id))
            return static_cast<int>(i);
    return -1;
}

std::string ajsKomponentenDerGruppe(const AjsRegeln &g, int gruppe, AjsTanzart art)
{
    std::string s;
    for (const auto &k : g.komponenten)
        if (k.gruppe == gruppe)
            s += (s.empty() ? "" : " + ") + k.kuerzel;
    if (art == AjsTanzart::Gruppe && gruppe >= 0 && gruppe < static_cast<int>(g.gruppen.size()))
        return satz("%1 (ein Wert)", s);
    return s;
}

// `finale`: die neue Runde ist eine Platzierungsphase (Finale mit Solotänzen laut finaleTanzfolge).
static std::vector<AjsTanzart> tanzartenFuer(const AjsRegeln &g, bool finale, std::size_t taenze)
{
    std::vector<AjsTanzart> l(taenze, g.immerZweiWerte ? AjsTanzart::Solo : AjsTanzart::Gruppe);
    if (g.immerZweiWerte)
        return l;
    if (finale)
        for (std::size_t i = 0; i < taenze && i < g.finaleTanzfolge.size(); ++i)
            l[i] = g.finaleTanzfolge[i] == "solo" ? AjsTanzart::Solo : AjsTanzart::Gruppe;
    return l;
}

std::vector<std::vector<int>> ajsGruppenImGericht(const std::vector<std::vector<int>> &gruppen, const std::vector<int> &alt,
                                                  const std::vector<int> &neu)
{
    if (gruppen.empty() || alt == neu)
        return gruppen;
    std::vector<std::vector<int>> l;
    std::size_t zahl = 0, kleinste = neu.size(), groesste = 0;
    for (const auto &g : gruppen) {
        l.push_back(gruppeImNeuenGericht(g, alt, neu));
        zahl += l.back().size();
        kleinste = std::min(kleinste, l.back().size());
        groesste = std::max(groesste, l.back().size());
    }
    // Jemand ohne Gruppe oder ungleiche Gruppen, die sich ausgleichen lassen: neuer Vorschlag.
    return zahl == neu.size() && groesste - std::min(kleinste, groesste) <= 1
               ? l
               : schlageAjsGruppenVor(neu, static_cast<int>(gruppen.size()));
}

void belegeAjsVor(Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ajsVorgesehen(regeln, t, ri).vorgesehen)
        stelleRundeAufAjsUm(t, ri, regeln);
}

// Zurückgestellt auf Kreuze (stelleRundeAufKreuzeUm): wieder das ganze Gericht.
static void nimmGanzesGericht(const Turnier &t, Runde &r)
{
    std::vector<int> ohne = t.wertungsrichterIds;
    std::erase_if(ohne, [&](int id) { return enthaeltZahl(t.ablauf.ajsAusgefallen, id); });
    if (r.wertungsrichterIds == ohne)
        r.wertungsrichterIds.clear();
}

// `alle`: jeden, der schon gewertet hatte, auch wenn die Zahl ohne ihn passt (WDSF: Die Zahl bleibt gleich).
static void holeAusgefalleneFuerAjs(Turnier &t, Runde &r, const AjsRegeln &g, int ri, bool alle)
{
    if (g.wertungsrichter.empty())
        return;
    if (!r.wertungsrichterIds.empty())
        nimmGanzesGericht(t, r);
    if (!r.wertungsrichterIds.empty())
        return;
    std::vector<int> voll = t.wertungsrichterIds, dazu;
    const std::vector<int> offen = ausgefalleneOhneErsatz(t);
    auto &l = t.ablauf.gerichtswechsel;
    const auto hole = [&](const Gerichtswechsel &w) {
        voll = wiederEingefuegt(voll, w.vorher, w.altId);
        dazu.push_back(w.altId);
    };
    if (alle) {
        for (auto w = l.rbegin(); w != l.rend(); ++w) {
            bool gewertet = w->gestrichen.runde >= 0;
            for (int i = 0; i < ri && !gewertet; ++i)
                gewertet = enthaeltZahl(effektiveWertungsrichter(t, t.runden[static_cast<std::size_t>(i)]), w->altId);
            if (gewertet && enthaeltZahl(offen, w->altId) && !enthaeltZahl(voll, w->altId))
                hole(*w);
        }
        if (!enthaeltZahl(g.wertungsrichter, static_cast<int>(voll.size()))) { // auch so keine Besetzung: nur so viele wie nötig
            voll = t.wertungsrichterIds;
            dazu.clear();
        }
    }
    for (auto w = l.rbegin(); w != l.rend() && !enthaeltZahl(g.wertungsrichter, static_cast<int>(voll.size())); ++w) {
        if (w->neuId != 0 || enthaeltZahl(voll, w->altId) || !enthaeltZahl(offen, w->altId)) // für ihn ist inzwischen jemand eingerückt
            continue;
        hole(*w);
    }
    if (dazu.empty() || !enthaeltZahl(g.wertungsrichter, static_cast<int>(voll.size())))
        return;
    const bool ruecknehmbar = l.back().nachher == t.wertungsrichterIds;
    setzeWertungsrichter(t, voll); // gewertete Runden behalten ihr Wertungsgericht
    t.ablauf.ajsAusgefallen.insert(t.ablauf.ajsAusgefallen.end(), dazu.begin(), dazu.end());
    if (ruecknehmbar)
        stimmeGerichtswechselAb(t);
}

const AjsRegeln &ajsRegelnDerFassung(const Regelwerk &regeln, const Turnier &t, int ri, const std::string &fassung)
{
    static const AjsRegeln keine;
    const AjsRegeln &g = ajsRegelnFuer(regeln, t, ri);
    if (!g.vorhanden || fassung.empty() || g.fassung == fassung)
        return g;
    if (&g == &regeln.regeln.ajs)
        for (const AjsRegeln &x : regeln.regeln.ajsWeitere)
            if (x.fassung == fassung)
                return x;
    return keine;
}

std::vector<std::string> ajsFassungen(const Regelwerk &regeln, const Turnier &t, int ri)
{
    const AjsRegeln &g = ajsRegelnFuer(regeln, t, ri);
    if (!g.vorhanden)
        return {};
    std::vector<std::string> l{g.fassung};
    if (&g == &regeln.regeln.ajs)
        for (const AjsRegeln &x : regeln.regeln.ajsWeitere)
            l.push_back(x.fassung);
    return l;
}

bool stelleRundeAufAjsUm(Turnier &t, int ri, const Regelwerk &regeln, std::string *fehler, const std::string &fassung)
{
    auto nicht = [fehler](const std::string &s) {
        if (fehler)
            *fehler = s;
        return false;
    };
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return nicht(satz("Keine Runde gewählt."));
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const AjsRegeln &g = ajsRegelnDerFassung(regeln, t, ri, fassung);
    if (!g.vorhanden)
        return nicht(r.einzelvortrag ? satz("Das Regelwerk %1 sieht für diese Turnierform keine absolute Wertung vor.", regeln.anzeigename)
                                     : satz("Das Regelwerk %1 sieht keine absolute Wertung vor.", regeln.anzeigename));
    if (!ajsVerfahrenUmgesetzt(g.verfahren))
        return nicht(satz("AJS-Verfahren „%1“ ist in diesem Programm nicht umgesetzt.", g.verfahren));
    if (istAjsRunde(r) && (fassung.empty() || r.ajs.regeln.fassung == g.fassung))
        return true;
    if (istAjsRunde(r) && (!r.ajs.wertungen.empty() || !r.ajs.abzuege.empty()))
        return nicht(satz("In der Runde sind schon AJS-Wertungen erfasst; das Verfahren kann nicht mehr gewechselt werden."));
    if (!ohneWertungen(r) || !r.zettelsummen.empty() || std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int summe) { return summe >= 0; }))
        return nicht(satz("In der Runde sind schon Wertungen erfasst; das Verfahren kann nicht mehr gewechselt werden."));
    // R4-TL-3: Wechselt im Finale nur die Fassung, bleiben Solotänze, Tanzfolge und Startfolge stehen.
    const bool nurFassung = istAjsRunde(r) && istPlatzierungsrunde(r) && !r.ajs.regeln.immerZweiWerte && !g.immerZweiWerte
                            && r.ajs.tanzarten.size() == effektiveTaenze(t, r).size();
    const auto tanzarten = r.ajs.tanzarten;
    r.verfahren = Wertungsverfahren::Ajs;
    r.schnappschuss = {}; // Auswertung gewechselt: Schnappschuss neu (Schritt 6)
    r.ajs = AjsRunde{};
    r.ajs.regeln = g;
    r.ajs.regelwerk = regeln.anzeigename;
    // Vorgabe nach Turnierform und Rundentyp (HB 4.2); 0 = Pflichtauswahl.
    r.ajs.toleranz = ajsToleranzvorgabe(g, t.turnierform, ajsRundentypImTurnier(g, t, ri)).hundertstel;
    r.ajs.kriterien = ajsKriterienvorgabe(g, t.turnierform, ajsRundentypImTurnier(g, t, ri));
    // Fiel vorher jemand ohne Ersatz aus und passt die Zahl deshalb nicht (11 statt 12): Er bleibt in seiner Gruppe und gilt als
    // ausgefallen (Entscheidung AJS-A5), wie bei einem Ausfall mitten in der absoluten Wertung.
    holeAusgefalleneFuerAjs(t, r, g, ri, regeln.verband == "WDSF");
    r.ajs.gruppen = schlageAjsGruppenVor(effektiveWertungsrichter(t, r), static_cast<int>(g.gruppen.size()));
    for (int id : t.ablauf.ajsAusgefallen)
        if (ajsGruppeVon(r.ajs, id) >= 0)
            setzeAjsAusgefallen(r.ajs, id, true);
    r.ajs.tanzarten = nurFassung ? tanzarten : tanzartenFuer(g, istPlatzierungsrunde(r), effektiveTaenze(t, r).size());
    if (ajsMitSkating(g) && !istPlatzierungsrunde(r) && r.zuQualifizieren <= 0) // z. B. nach einer Runde AJS 3.0, die keine Kreuze kennt
        r.zuQualifizieren = zielgroesseFolgerunde(t, ri - 1, static_cast<int>(r.startnummern.size()), regeln);
    if (istPlatzierungsrunde(r) && !g.immerZweiWerte && !nurFassung) {
        r.solotaenze.clear(); // gelten nur unter Skating
        r.auslosung = {};
        belegeAjsFinaltaenzeVor(t, r, regeln);
    }
    return true;
}

// Bei Kreuzen und Plätzen gibt es für einen Ausgefallenen keinen Zettel: Er verlässt das Wertungsgericht, wie bei einem
// Ausfall in einer Kreuzrunde, auch für die folgenden Runden. Gewertete Runden behalten ihres.
static void nimmAusgefalleneAusDemGericht(Turnier &t, Runde &r)
{
    const std::vector<int> aus = std::move(t.ablauf.ajsAusgefallen);
    t.ablauf.ajsAusgefallen.clear();
    if (aus.empty())
        return;
    const auto ohne = [&aus](std::vector<int> ids) {
        std::erase_if(ids, [&](int id) { return enthaeltZahl(aus, id); });
        return ids;
    };
    r.wertungsrichterIds = ohne(effektiveWertungsrichter(t, r));
    r.wertungen.clear();
    setzeWertungsrichter(t, ohne(t.wertungsrichterIds));
    // Jeder Ausfall bleibt zurücknehmbar: vorher noch mit ihm, nachher ohne ihn.
    std::vector<int> weg;
    for (Gerichtswechsel &w : t.ablauf.gerichtswechsel) {
        std::erase_if(w.vorher, [&](int id) { return enthaeltZahl(weg, id); });
        if (w.neuId == 0 && enthaeltZahl(aus, w.altId))
            weg.push_back(w.altId);
        std::erase_if(w.nachher, [&](int id) { return enthaeltZahl(weg, id); });
    }
}

bool stelleRundeAufKreuzeUm(Turnier &t, int ri, std::string *fehler, bool zugelassen)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size())) {
        if (fehler)
            *fehler = satz("Keine Runde gewählt.");
        return false;
    }
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!r.ajs.wertungen.empty() || !r.ajs.abzuege.empty()) {
        if (fehler)
            *fehler = satz("In der Runde sind schon AJS-Wertungen erfasst; das Verfahren kann nicht mehr gewechselt werden.");
        return false;
    }
    if (r.ajs.regeln.immerZweiWerte && !zugelassen) { // Der Ablauf kennt für diese Phase keine andere Wertung.
        if (fehler)
            *fehler = satz("Für diese Turnierform ist die absolute Wertung (AJS) vorgesehen. Mit Kreuzen und Plätzen wird "
                           "gewertet, wenn eine entsprechende Turnierform gewählt ist.");
        return false;
    }
    if (istAjsRunde(r) && istPlatzierungsrunde(r) && !r.einzelvortrag) { // Tanzfolge und Startfolge gehörten zum Finale mit absoluter Wertung
        if (std::is_permutation(r.taenze.begin(), r.taenze.end(), t.taenze.begin(), t.taenze.end()))
            r.taenze.clear();
        r.auslosung = {};
    }
    r.duell = false; // nur mit absoluter Wertung
    r.verfahren = Wertungsverfahren::Kreuze;
    r.schnappschuss = {}; // Auswertung gewechselt: Schnappschuss neu (Schritt 6)
    r.ajs = AjsRunde{};
    nimmAusgefalleneAusDemGericht(t, r);
    return true;
}

std::vector<std::string> pruefeAjsFestlegung(const Turnier &t, const Runde &r)
{
    std::vector<std::string> f = festlegungsfehler(r.ajs, verlangteKreuze(r));
    const std::vector<int> &wr = effektiveWertungsrichter(t, r);
    for (int id : wr)
        if (ajsGruppeVon(r.ajs, id) < 0)
            f.push_back(satz("Wertungsrichter (ID %1) ist keiner Gruppe zugeordnet.", id));
    for (const auto &gr : r.ajs.gruppen)
        for (int id : gr)
            if (!enthaeltZahl(wr, id))
                f.push_back(satz("Eine Gruppe enthält einen Wertungsrichter, der nicht zum Wertungsgericht der Runde gehört."));
    if (ajsMitSkating(r.ajs.regeln) && verlangteKreuze(r) >= static_cast<int>(r.startnummern.size()))
        f.push_back(satz("Verlangt sind %1 Kreuze bei %2 Paaren; es müssen weniger Kreuze als Paare sein.", verlangteKreuze(r), r.startnummern.size()));
    return f;
}

const AjsEintrag *ajsWertung(const AjsRunde &a, int tanz, int nr, int id)
{
    for (const auto &e : a.wertungen)
        if (e.tanz == tanz && e.startnummer == nr && e.wertungsrichterId == id)
            return &e;
    return nullptr;
}

void setzeAjsWertung(AjsRunde &a, int tanz, int nr, int id, int w1, int w2)
{
    setzeAjsWerte(a, tanz, nr, id, {w1, w2});
}

void setzeAjsWerte(AjsRunde &a, int tanz, int nr, int id, const std::vector<int> &werte)
{
    const auto w = [&](std::size_t i) { return i < werte.size() ? werte[i] : -1; };
    const AjsEintrag neu{tanz, nr, id, w(0), w(1), w(2), w(3), w(4)};
    for (auto &e : a.wertungen)
        if (e.tanz == tanz && e.startnummer == nr && e.wertungsrichterId == id) {
            e = neu;
            return;
        }
    a.wertungen.push_back(neu);
}

int ajsWert(const AjsEintrag *e, int spalte)
{
    if (!e)
        return -1;
    switch (spalte) {
    case 0: return e->wert1;
    case 1: return e->wert2;
    case 2: return e->wert3;
    case 3: return e->wert4;
    case 4: return e->wert5;
    default: return -1;
    }
}

int ajsAbzug(const AjsRunde &a, int tanz, int nr)
{
    for (const auto &x : a.abzuege)
        if (x.tanz == tanz && x.startnummer == nr)
            return x.tausendstel;
    return 0;
}

void setzeAjsAbzug(AjsRunde &a, int tanz, int nr, int tausendstel, const std::string &grund)
{
    if (a.regeln.abzug == "keiner" && tausendstel != 0)
        return; // Fassung sieht keinen Abzug vor
    for (auto it = a.abzuege.begin(); it != a.abzuege.end(); ++it)
        if (it->tanz == tanz && it->startnummer == nr) {
            if (tausendstel == 0)
                a.abzuege.erase(it);
            else {
                it->tausendstel = tausendstel;
                it->grund = grund;
            }
            return;
        }
    if (tausendstel != 0)
        a.abzuege.push_back({tanz, nr, tausendstel, grund});
}

void setzeAjsAusgefallen(AjsRunde &a, int id, bool aus)
{
    auto it = std::find(a.ausgefallen.begin(), a.ausgefallen.end(), id);
    if (aus && it == a.ausgefallen.end())
        a.ausgefallen.push_back(id);
    else if (!aus && it != a.ausgefallen.end())
        a.ausgefallen.erase(it);
}

bool ajsAusgefallen(const AjsRunde &a, int id) { return enthaeltZahl(a.ausgefallen, id); }

AjsZettelstand ajsZettelstand(const Turnier &t, const Runde &r, int id, int tanz)
{
    AjsZettelstand z;
    if (tanz < 0 || tanz >= static_cast<int>(effektiveTaenze(t, r).size()) || ajsGruppeVon(r.ajs, id) < 0
        || ajsAusgefallen(r.ajs, id))
        return z;
    const int spalten = static_cast<int>(ajsSpalten(r.ajs, tanz, ajsGruppeVon(r.ajs, id)).size());
    for (int nr : r.startnummern) {
        if (std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(),
                        [&](const Rundenausfall &x) { return x.startnummer == nr && tanz >= x.abTanz; }))
            continue;
        const AjsEintrag *e = ajsWertung(r.ajs, tanz, nr, id);
        z.soll += spalten;
        for (int s = 0; s < spalten; ++s)
            z.ist += !ajsWertFehlt(ajsWert(e, s), r.ajs.regeln, s);
    }
    return z;
}

AjsZettelstand ajsZettelstandDerRunde(const Turnier &t, const Runde &r)
{
    AjsZettelstand a;
    for (int d = 0; d < static_cast<int>(effektiveTaenze(t, r).size()); ++d)
        for (int id : effektiveWertungsrichter(t, r)) {
            const AjsZettelstand z = ajsZettelstand(t, r, id, d);
            a.soll += z.soll > 0;
            a.ist += z.soll > 0 && z.vollstaendig();
        }
    return a;
}

void uebernehmeAjsWertungen(AjsRunde &ziel, const AjsRunde &beginn, const AjsRunde &aktuell)
{
    using Schluessel = std::tuple<int, int, int>;
    using Werte = std::vector<int>;
    auto werte = [](const AjsRunde &a) {
        std::map<Schluessel, Werte> m;
        for (const AjsEintrag &e : a.wertungen)
            m[{e.tanz, e.startnummer, e.wertungsrichterId}] = {e.wert1, e.wert2, e.wert3, e.wert4, e.wert5};
        return m;
    };
    auto wert = [](const std::map<Schluessel, Werte> &m, const Schluessel &s) {
        const auto it = m.find(s);
        return it == m.end() ? Werte(kAjsWerteHoechstens, -1) : it->second;
    };
    const auto z = werte(ziel), b = werte(beginn), a = werte(aktuell);
    std::set<Schluessel> alle;
    for (const auto *m : {&a, &b})
        for (const auto &x : *m)
            alle.insert(x.first);
    for (const Schluessel &s : alle)
        if (const Werte neu = wert(a, s); neu != wert(b, s) && wert(z, s) == wert(b, s))
            setzeAjsWerte(ziel, std::get<0>(s), std::get<1>(s), std::get<2>(s), neu);
}

// Steht `q` in der Rangfolge vor `p`? Höhere Gesamtpunkte (Kreuze) oder besserer Skatingplatz; Gleichstand =
// geteilter Platz. Rückzug vor der Runde und Disqualifikation: hinter allen anderen, der letzte Platz wird
// geteilt (Annahme bei mehreren, offene Frage 4).
static bool stehtVor(const AjsAuswertung &e, const AjsPaarergebnis &q, const AjsPaarergebnis &p)
{
    if (q.letzter != p.letzter)
        return p.letzter;
    if (q.letzter)
        return false;
    if (q.gesamt == p.gesamt && e.art == AjsErgebnisart::Punkte) // E.1.6: Zahl der Buchstaben, dann Punktsumme, sonst Redance
        return std::tie(q.buchstaben, q.punktsumme, p.redance) > std::tie(p.buchstaben, p.punktsumme, q.redance);
    return e.art == AjsErgebnisart::Plaetze ? q.skating.platz < p.skating.platz : e.niedrigerBesser ? q.gesamt < p.gesamt : q.gesamt > p.gesamt;
}

static bool stehtGleich(const AjsAuswertung &e, const AjsPaarergebnis &q, const AjsPaarergebnis &p)
{
    return q.letzter == p.letzter && (q.letzter || (!stehtVor(e, q, p) && !stehtVor(e, p, q)));
}

static std::string gleichstandText(const AjsAuswertung &e, const AjsPaarergebnis &p)
{
    return e.art == AjsErgebnisart::Punkte   ? satz("Gleichstand mit %1 Punkten: Platz %2 geteilt.", ajsPunkteText(p.gesamt), platzText(p.platz))
           : e.art == AjsErgebnisart::Kreuze ? satz("Gleichstand mit %1 Kreuzen: Platz %2 geteilt.", p.gesamt, platzText(p.platz))
                                             : satz("Gleichstand auch nach Skatingregel 11: Platz %1 geteilt.", platzText(p.platz));
}

// Plätze und Rangfolge aus den Ergebnissen der Paare.
static void setzeRangfolge(AjsAuswertung &e, bool mitGleichstand = true)
{
    e.rangfolge.resize(e.paare.size());
    for (std::size_t i = 0; i < e.rangfolge.size(); ++i)
        e.rangfolge[i] = i;
    std::stable_sort(e.rangfolge.begin(), e.rangfolge.end(), [&](std::size_t x, std::size_t y) {
        if (stehtVor(e, e.paare[x], e.paare[y]))
            return true;
        if (stehtVor(e, e.paare[y], e.paare[x]))
            return false;
        return e.paare[x].startnummer < e.paare[y].startnummer;
    });
    for (auto &p : e.paare) {
        int besser = 0, gleich = 0;
        for (const auto &q : e.paare) {
            besser += stehtVor(e, q, p);
            gleich += stehtGleich(e, q, p);
        }
        p.platz = {besser + 1, besser + gleich};
    }
    for (std::size_t k = 0; mitGleichstand && k + 1 < e.rangfolge.size(); ++k) {
        const AjsPaarergebnis &p = e.paare[e.rangfolge[k]];
        if (p.letzter)
            break;
        if (stehtGleich(e, p, e.paare[e.rangfolge[k + 1]]) && (k == 0 || !stehtGleich(e, e.paare[e.rangfolge[k - 1]], p)))
            e.hinweise.push_back(gleichstandText(e, p));
    }
}

namespace {

using Zettelwerte = std::map<std::tuple<int, int, int>, const AjsEintrag *>; // (tanz, nr, wr) → Eintrag

const AjsEintrag *eintrag(const Zettelwerte &l, int tanz, int nr, int id)
{
    const auto it = l.find({tanz, nr, id});
    return it == l.end() ? nullptr : it->second;
}

// Ausfälle (HB 1.22): je Startnummer der erste nicht mehr gewertete Tanz.
struct Ausfallstand {
    std::map<int, int> abTanz;
    std::set<int> dq;
    bool gewertet(int nr, int tanz) const
    {
        const auto it = abTanz.find(nr);
        return it == abTanz.end() || tanz < it->second;
    }
};

Ausfallstand ausfallstand(const std::vector<int> &nummern, const std::vector<Rundenausfall> &ausfaelle)
{
    Ausfallstand s;
    for (const Rundenausfall &x : ausfaelle) {
        if (!enthaeltZahl(nummern, x.startnummer))
            continue;
        const int ab = std::max(0, x.abTanz);
        auto it = s.abTanz.find(x.startnummer);
        if (it == s.abTanz.end() || ab < it->second)
            s.abTanz[x.startnummer] = ab;
        if (x.art == Ausfallart::Disqualifikation)
            s.dq.insert(x.startnummer);
    }
    return s;
}

// Sucht auf den Zetteln fehlende, unzulässige und überzählige Wertungen.
class Zettelpruefung
{
public:
    Zettelpruefung(const AjsRunde &a, const Zettelwerte &zettel) : m_a(a), m_zettel(zettel) {}

    void pruefe(const std::vector<int> &nummern, int anzahlTaenze, const Ausfallstand &ausfall)
    {
        for (int ti = 0; ti < anzahlTaenze; ++ti) {
            const int spalten = static_cast<int>(ajsSpalten(m_a, ti).size());
            for (int nr : nummern)
                for (const auto &gr : m_a.gruppen)
                    for (int id : gr)
                        if (!ausfall.gewertet(nr, ti))
                            m_nachRueckzug += m_zettel.count({ti, nr, id}) > 0;
                        else if (!enthaeltZahl(m_a.ausgefallen, id))
                            pruefeZettel(ti, nr, id, spalten);
        }
    }

    void melde(AjsAuswertung &e) const
    {
        e.vollstaendig = m_fehlend == 0;
        if (m_fehlend > 0)
            e.fehler.push_back(satz("%1 Wertung(en) fehlen (zuerst %2). Eine fehlende Wertung zählt nicht als 0: nachtragen oder den "
                                    "Wertungsrichter für diese Runde als ausgefallen markieren.",
                                    m_fehlend, m_ersterFehlend));
        e.fehler.insert(e.fehler.end(), m_wertfehler.begin(), m_wertfehler.end());
    }

    int nachRueckzug() const { return m_nachRueckzug; }

private:
    void pruefeZettel(int ti, int nr, int id, int spalten)
    {
        const AjsRegeln &g = m_a.regeln;
        const AjsEintrag *x = eintrag(m_zettel, ti, nr, id);
        bool fehlt = false;
        for (int s = 0; s < spalten; ++s)
            fehlt = fehlt || ajsWertFehlt(ajsWert(x, s), g, s);
        if (fehlt) {
            if (m_fehlend++ == 0)
                m_ersterFehlend = satz("Tanz %1, Paar %2", ti + 1, nr);
            return;
        }
        for (int s = 0; s < spalten; ++s) {
            const int w = ajsWert(x, s);
            const std::string p = w < 0 ? std::string() : pruefeAjsWert(w, g, s);
            if (!p.empty() && m_wertfehler.size() < 10)
                m_wertfehler.push_back(satz("Tanz %1, Paar %2: %3", ti + 1, nr, p));
        }
    }

    const AjsRunde &m_a;
    const Zettelwerte &m_zettel;
    int m_fehlend = 0, m_nachRueckzug = 0;
    std::string m_ersterFehlend;
    std::vector<std::string> m_wertfehler;
};

void meldeAusgefalleneRichter(const AjsRunde &a, AjsAuswertung &e)
{
    const AjsRegeln &g = a.regeln;
    for (int id : a.ausgefallen)
        if (ajsGruppeVon(a, id) >= 0 && (ajsMitSkating(g) || ajsOhneToleranz(g)))
            e.hinweise.push_back(satz("Wertungsrichter (ID %1) für diese Runde ausgefallen: Gewertet wird mit den übrigen.", id));
        else if (ajsGruppeVon(a, id) >= 0)
            e.hinweise.push_back(
                satz("Wertungsrichter (ID %1) für diese Runde ausgefallen: Median und Mittel über die übrigen der Gruppe %2.", id,
                     g.gruppen[static_cast<std::size_t>(ajsGruppeVon(a, id))]));
}

void meldeAusfaelle(const Ausfallstand &ausfall, int anzahlTaenze, AjsAuswertung &e)
{
    for (const auto &[nr, ab] : ausfall.abTanz) {
        if (ausfall.dq.count(nr))
            e.hinweise.push_back(
                ab > 0 && ab < anzahlTaenze
                    ? satz("Paar %1 disqualifiziert: letzter Platz der Runde (Wertungen ab Tanz %2 nicht gezählt).", nr, ab + 1)
                    : satz("Paar %1 disqualifiziert: letzter Platz der Runde.", nr));
        else if (ab == 0)
            e.hinweise.push_back(satz(
                "Paar %1: Rückzug vor der Runde – letzter Platz der Runde, kein Paar rückt nach (Chairperson's Handbook 1.22).",
                nr));
        else if (ab < anzahlTaenze)
            e.hinweise.push_back(satz("Paar %1: Rückzug ab Tanz %2 – die bis dahin erhaltenen Wertungen zählen, Platz danach "
                                      "(Chairperson's Handbook 1.22).",
                                      nr, ab + 1));
    }
}

// Ergebnis eines Paars aus den Punkten, Noten oder Buchstaben seiner Zettel (nicht AJS mit Skating).
class Paarwertung
{
public:
    Paarwertung(const AjsRunde &a, const Zettelwerte &zettel, const Ausfallstand &ausfall, int nr)
        : m_a(a), m_g(a.regeln), m_zettel(zettel), m_ausfall(ausfall)
    {
        m_p.startnummer = nr;
        if (const auto it = ausfall.abTanz.find(nr); it != ausfall.abTanz.end()) {
            m_p.gewertetBis = it->second;
            m_p.disqualifiziert = ausfall.dq.count(nr) > 0;
            m_p.letzter = m_p.disqualifiziert || it->second == 0;
        }
    }

    AjsPaarergebnis werte(int anzahlTaenze)
    {
        for (int ti = 0; ti < anzahlTaenze; ++ti)
            m_p.taenze.push_back(werteTanz(ti));
        if (ajsEinstufung(m_g) && !m_g.klassenAbProzent.empty() && !m_p.letzter)
            setzeKlasseAusPunkten();
        return std::move(m_p);
    }

private:
    AjsTanzergebnis werteTanz(int ti)
    {
        AjsTanzergebnis te;
        te.art = ti < static_cast<int>(m_a.tanzarten.size()) ? m_a.tanzarten[static_cast<std::size_t>(ti)] : AjsTanzart::Gruppe;
        if (!m_ausfall.gewertet(m_p.startnummer, ti)) // nach Rückzug/Ausfall: kein Ergebnis
            return te;
        long long summe = 0;
        for (const AjsKomponentenregel &kr : m_g.komponenten) {
            AjsKomponentenergebnis k = werteKomponente(kr, ti, te.art);
            summe += zaehle(kr, k);
            te.komponenten.push_back(std::move(k));
        }
        te.abzug = m_g.abzug == "keiner" ? 0 : ajsAbzug(m_a, ti, m_p.startnummer);
        te.summe = static_cast<int>(summe) - te.abzug;
        m_p.gesamt += te.summe;
        return te;
    }

    AjsKomponentenergebnis werteKomponente(const AjsKomponentenregel &kr, int ti, AjsTanzart art) const
    {
        std::vector<int> ids, werte;
        for (int id : m_a.gruppen[static_cast<std::size_t>(kr.gruppe)]) {
            if (enthaeltZahl(m_a.ausgefallen, id))
                continue;
            ids.push_back(id);
            werte.push_back(std::max(0, ajsWert(eintrag(m_zettel, ti, m_p.startnummer, id), art == AjsTanzart::Solo ? kr.wert : 0))); // ein Buchstabe darf fehlen
        }
        if (ajsBuchstaben(m_g) || ajsEinstufung(m_g))
            return stufensumme(kr, ajsEinstufung(m_g) && !kr.stufen.empty(), std::move(ids), std::move(werte));
        return ajsNotensumme(m_g) ? notensumme(kr.kuerzel, std::move(ids), std::move(werte))
                                  : komponenteAjs3(m_g, kr.kuerzel, std::move(ids), std::move(werte), m_a.toleranz);
    }

    // Was die Komponente zur Summe des Tanzes beiträgt.
    long long zaehle(const AjsKomponentenregel &kr, const AjsKomponentenergebnis &k)
    {
        if (ajsBuchstaben(m_g) && kr.stufen.empty()) { // die Punkte zählen erst bei Gleichstand
            m_p.punktsumme += k.ergebnis / 10;
            return 0;
        }
        if (ajsBuchstaben(m_g))
            m_p.buchstaben += static_cast<int>(std::count_if(k.werte.begin(), k.werte.end(), [](int w) { return w >= 100; }));
        if (ajsEinstufung(m_g) && !kr.stufen.empty())
            m_p.klasse = ajsWertText(k.ergebnis / 10, m_g, kr.wert);
        return kr.gewicht == 1000 ? k.ergebnis : rundeHalbWeg(static_cast<long long>(k.ergebnis) * kr.gewicht, 1000);
    }

    void setzeKlasseAusPunkten() // Punktsumme gegen die mögliche
    {
        long long moeglich = 0;
        for (const AjsTanzergebnis &te : m_p.taenze)
            for (std::size_t k = 0; k < te.komponenten.size(); ++k)
                moeglich += 10LL * static_cast<long long>(te.komponenten[k].werte.size())
                            * (m_g.komponenten[k].hoechstens > 0 ? m_g.komponenten[k].hoechstens : m_g.wertMax);
        for (const auto &[name, prozent] : m_g.klassenAbProzent)
            if (m_p.klasse.empty() && 100LL * m_p.gesamt >= prozent * moeglich)
                m_p.klasse = name;
    }

    const AjsRunde &m_a;
    const AjsRegeln &m_g;
    const Zettelwerte &m_zettel;
    const Ausfallstand &m_ausfall;
    AjsPaarergebnis m_p;
};

} // namespace

AjsAuswertung werteAjs(const AjsRunde &a, const std::vector<int> &nummern, int anzahlTaenze,
                       const std::vector<Rundenausfall> &ausfaelle, int verlangt)
{
    AjsAuswertung e;
    e.fehler = festlegungsfehler(a, verlangt);
    const AjsRegeln &g = a.regeln;
    const bool skating = ajsMitSkating(g);
    e.niedrigerBesser = ajsNotensumme(g);
    if (skating)
        e.art = verlangt < 0 ? AjsErgebnisart::Plaetze : AjsErgebnisart::Kreuze;
    if (!e.fehler.empty())
        return e;
    Zettelwerte zettel;
    for (const auto &x : a.wertungen)
        zettel[{x.tanz, x.startnummer, x.wertungsrichterId}] = &x;
    const Ausfallstand ausfall = ausfallstand(nummern, ausfaelle);
    Zettelpruefung pruefung(a, zettel);
    pruefung.pruefe(nummern, anzahlTaenze, ausfall);
    pruefung.melde(e);
    meldeAusgefalleneRichter(a, e);
    meldeAusfaelle(ausfall, anzahlTaenze, e);
    if (const int n = pruefung.nachRueckzug(); n > 0)
        e.hinweise.push_back(satz("%1 Wertung(en) nach Rückzug bzw. Disqualifikation erfasst – nicht gezählt (Chairperson prüft, HB 1.22).", n));
    if (g.abzug == "keiner" && !a.abzuege.empty())
        e.hinweise.push_back(
            satz("Abzüge erfasst, aber in AJS %1 nicht vorgesehen (abzug „keiner“) – nicht berücksichtigt.", g.fassung));
    if (skating)
        werteAjsMitSkating(a, nummern, anzahlTaenze, ausfall.abTanz, ausfall.dq, verlangt, e);
    else if (e.fehler.empty())
        for (int nr : nummern)
            e.paare.push_back(Paarwertung(a, zettel, ausfall, nr).werte(anzahlTaenze));
    for (AjsPaarergebnis &p : e.paare)
        p.nichtAngetreten = std::any_of(ausfaelle.begin(), ausfaelle.end(), [&p](const Rundenausfall &x) {
            return x.startnummer == p.startnummer && x.abTanz <= 0 && x.art == Ausfallart::NichtAngetreten;
        });
    if (!e.fehler.empty())
        return e;
    for (const auto &gruppe : a.gruppen)
        for (int id : gruppe)
            if (ajsBuchstaben(g) && !enthaeltZahl(a.ausgefallen, id))
                pruefeBuchstaben(a, nummern, id, e);
    setzeRangfolge(e, !ajsEinstufung(g)); // die Sichtung vergibt Klassen, keine Plätze
    e.auswertbar = true;
    return e;
}

// Öffentliche Fassung (kern/paarsperre.h): `e` ist mit dem vollen Feld gerechnet.
static AjsAuswertung ohneGesperrte(AjsAuswertung e, const Runde &r)
{
    std::vector<std::size_t> neu(e.paare.size(), e.paare.size());
    std::vector<AjsPaarergebnis> paare;
    for (std::size_t i = 0; i < e.paare.size(); ++i)
        if (std::find(r.startnummern.begin(), r.startnummern.end(), e.paare[i].startnummer) != r.startnummern.end()) {
            neu[i] = paare.size();
            paare.push_back(std::move(e.paare[i]));
        }
    std::vector<std::size_t> folge;
    for (std::size_t i : e.rangfolge)
        if (neu[i] < neu.size())
            folge.push_back(neu[i]);
    e.paare = std::move(paare);
    e.rangfolge = std::move(folge);
    e.fehler.clear();
    e.hinweise.clear();
    return e;
}

// Wer nie auf der Fläche stand (nieGestartet), hat keinen Platz. Im Finale steht er auch nicht in der Rangfolge;
// seine Zeile in `paare` bleibt, sie laufen wie die Startnummern.
static void ohneNieGestartete(AjsAuswertung &e, const Turnier &t, const Runde &r)
{
    int ohne = 0;
    for (AjsPaarergebnis &p : e.paare) {
        if (!p.letzter || p.gewertetBis != 0 || p.disqualifiziert || !nieGestartet(t, p.startnummer))
            continue;
        p.platz = {};
        ++ohne;
        const std::string bisher = satz("Paar %1: Rückzug vor der Runde – letzter Platz der Runde, kein Paar rückt nach (Chairperson's Handbook 1.22).", p.startnummer);
        std::replace(e.hinweise.begin(), e.hinweise.end(), bisher, satz("Paar %1: hat nicht getanzt, kein Platz.", p.startnummer));
        if (istPlatzierungsrunde(r))
            std::erase_if(e.rangfolge, [&](std::size_t i) { return &e.paare[i] == &p; });
    }
    for (AjsPaarergebnis &p : e.paare) // der geteilte letzte Platz der Disqualifizierten endet beim letzten, der dabei war
        if (ohne > 0 && !p.platz.ohnePlatz())
            p.platz.bis = std::max(p.platz.von, std::min(p.platz.bis, static_cast<int>(e.paare.size()) - ohne));
}

AjsAuswertung werteAjsRunde(const Turnier &t, const Runde &r)
{
    if (r.voll)
        return ohneGesperrte(werteAjsRunde(t.voll ? *t.voll : t, *r.voll), r);
    AjsAuswertung e = werteAjs(r.ajs, r.startnummern, static_cast<int>(effektiveTaenze(t, r).size()), r.ausfaelle, verlangteKreuze(r));
    if (e.auswertbar && ajsBuchstaben(r.ajs.regeln))
        if (const std::map<int, int> rang = reihungNachRedance(t, r); !rang.empty()) {
            std::erase_if(e.hinweise, [](const std::string &h) { return h.find("Gleichstand mit") != std::string::npos; });
            for (AjsPaarergebnis &p : e.paare)
                if (const auto it = rang.find(p.startnummer); it != rang.end())
                    p.redance = it->second;
            setzeRangfolge(e);
        }
    ohneNieGestartete(e, t, r);
    return e;
}

AjsAuswertung ajsZwischenstand(const Turnier &t, const Runde &r, int taenze)
{
    if (r.voll)
        return ohneGesperrte(ajsZwischenstand(t.voll ? *t.voll : t, *r.voll, taenze), r);
    const int n = std::clamp(taenze, 0, static_cast<int>(effektiveTaenze(t, r).size()));
    std::vector<int> fertig;
    for (int nr : r.startnummern)
        if (n > 0 && werteAjs(r.ajs, {nr}, n, r.ausfaelle, verlangteKreuze(r)).auswertbar)
            fertig.push_back(nr);
    // Kreuze gibt es erst, wenn alle Paare gewertet sind.
    if (fertig.empty() || (ajsMitSkating(r.ajs.regeln) && !istPlatzierungsrunde(r) && fertig.size() < r.startnummern.size()))
        return {};
    AjsAuswertung e = werteAjs(r.ajs, fertig, n, r.ausfaelle, verlangteKreuze(r));
    e.vollstaendig = fertig.size() == r.startnummern.size();
    ohneNieGestartete(e, t, r);
    return e;
}

std::map<int, Platzbereich> ajsPlaetzeImTanz(const Turnier &t, const Runde &r, int tanz)
{
    if (r.voll) // gesperrte Paare behalten ihren Platz, er wird nur nicht genannt
        return ajsPlaetzeImTanz(t.voll ? *t.voll : t, *r.voll, tanz);
    const auto anzahl = static_cast<int>(effektiveTaenze(t, r).size());
    if (tanz < 0 || tanz >= anzahl)
        return {};
    const AjsAuswertung e = ajsZwischenstand(t, r, tanz + 1);
    if (!e.auswertbar || e.art != AjsErgebnisart::Punkte)
        return {};
    std::vector<const AjsPaarergebnis *> da;
    for (const AjsPaarergebnis &p : e.paare)
        if (!p.letzter && !p.disqualifiziert && !p.taenze[static_cast<std::size_t>(tanz)].komponenten.empty())
            da.push_back(&p);
    std::map<int, Platzbereich> plaetze;
    for (const AjsPaarergebnis *p : da) {
        if (anzahl == 1) {
            plaetze[p->startnummer] = p->platz;
            continue;
        }
        const int summe = p->taenze[static_cast<std::size_t>(tanz)].summe;
        int besser = 0, gleich = 0;
        for (const AjsPaarergebnis *x : da) {
            const int andere = x->taenze[static_cast<std::size_t>(tanz)].summe;
            gleich += andere == summe;
            besser += e.niedrigerBesser ? andere < summe : andere > summe;
        }
        plaetze[p->startnummer] = Platzbereich{besser + 1, besser + gleich};
    }
    return plaetze;
}

std::map<int, int> feinrangDerRunde(const Turnier &t, const Runde &r)
{
    if (!istAjsRunde(r) || !ajsBuchstaben(r.ajs.regeln))
        return reihungNachRedance(t, r);
    std::map<int, int> rang;
    for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
        rang[p.startnummer] = p.platz.von;
    return rang;
}

// Gleichstand an der Grenze; `letztes`: das letzte Paar davor.
static std::string grenztext(const AjsAuswertung &e, const AjsAuswahl &a, const AjsPaarergebnis &letztes)
{
    const std::string punkte = letztes.letzter                     ? satz("ohne Wertung")
                               : e.art == AjsErgebnisart::Kreuze ? satz("mit %1 Kreuzen", letztes.gesamt)
                                                                 : satz("mit %1 Punkten", ajsPunkteText(letztes.gesamt));
    if (a.wahl)
        return satz("%1 Paare stehen an der Grenze zum Finale %2 gleich: Vorgabe ist, dass alle weiterkommen (%3 Paare); "
                    "die Chairperson kann stattdessen keines nehmen (%4 Paare).",
                    a.grenzGleich.size(), punkte, a.mitAllen, a.ohne);
    return satz("%1 Paare stehen an der Grenze %2 gleich: nach WDSF kommen alle weiter (%3 Paare; Chairperson's "
                "Handbook 3.11, Rules E.8.1.2).",
                a.grenzGleich.size(), punkte, a.mitAllen);
}

AjsAuswahl ajsWeiterkommende(const AjsAuswertung &e, int anzahl, bool zumFinale)
{
    AjsAuswahl a;
    const int n = static_cast<int>(e.rangfolge.size());
    if (!e.auswertbar || anzahl <= 0)
        return a;
    if (anzahl >= n) {
        for (std::size_t i : e.rangfolge)
            a.sicher.push_back(e.paare[i].startnummer);
        a.mitAllen = a.ohne = a.vorschlag = n;
        return a;
    }
    // Mehr verlangt, als Paare gewertet wurden: Alle Gewerteten kommen weiter, sonst niemand.
    const int gewertet = n - static_cast<int>(std::count_if(e.rangfolge.begin(), e.rangfolge.end(), [&](std::size_t i) { return e.paare[i].letzter; }));
    if (gewertet > 0 && anzahl > gewertet) {
        for (std::size_t i : e.rangfolge)
            if (!e.paare[i].letzter)
                a.sicher.push_back(e.paare[i].startnummer);
        a.mitAllen = a.ohne = a.vorschlag = gewertet;
        a.hinweis = satz("Nach Rückzügen oder Disqualifikationen kommen alle %1 übrigen Paare weiter.", gewertet);
        return a;
    }
    // Verglichen wird der errechnete Platz, nicht die Summe: Bei Buchstaben trennen auch ihre Zahl, die Punkte und der Redance (TAF E.1.6).
    // Rückzug vor der Runde/Disqualifikation steht hinter allen (eigener Schlüssel).
    auto schluessel = [](const AjsPaarergebnis &p) {
        return p.letzter ? std::numeric_limits<long long>::min() : -static_cast<long long>(p.platz.von);
    };
    const long long grenze = schluessel(e.paare[e.rangfolge[static_cast<std::size_t>(anzahl - 1)]]);
    const long long danach = schluessel(e.paare[e.rangfolge[static_cast<std::size_t>(anzahl)]]);
    for (std::size_t i : e.rangfolge) {
        const long long k = schluessel(e.paare[i]);
        if (grenze == danach && k == grenze)
            a.grenzGleich.push_back(e.paare[i].startnummer);
        else if (k > grenze || (grenze != danach && k >= grenze))
            a.sicher.push_back(e.paare[i].startnummer);
    }
    a.gleichstandAnGrenze = grenze == danach;
    a.ohne = static_cast<int>(a.sicher.size());
    a.mitAllen = a.ohne + static_cast<int>(a.grenzGleich.size());
    a.vorschlag = a.mitAllen;
    a.wahl = a.gleichstandAnGrenze && zumFinale;
    if (a.gleichstandAnGrenze)
        a.hinweis = grenztext(e, a, e.paare[e.rangfolge[static_cast<std::size_t>(anzahl - 1)]]);
    return a;
}

bool ajsAlleGleichstehend(const Runde &r, const AjsAuswertung &e, bool zumFinale)
{
    const AjsAuswahl w = ajsWeiterkommende(e, r.zuQualifizieren, zumFinale);
    return w.gleichstandAnGrenze && w.mitAllen == static_cast<int>(r.startnummern.size());
}

namespace {

// Legt die Runde(n) nach einer absolut gewerteten an. Erst prüft sie alles, dann ändert sie das Turnier.
class AjsFolgerunde
{
public:
    AjsFolgerunde(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln, std::string *fehler)
        : m_t(t), m_ri(ri), m_anzahl(anzahl), m_art(art), m_regeln(regeln), m_fehler(fehler)
    {
    }

    bool lege(const std::string &option)
    {
        if (m_ri < 0 || m_ri >= static_cast<int>(m_t.runden.size()) || !istAjsRunde(alt()))
            return nicht(satz("Keine AJS-Runde gewählt."));
        m_e = werteAjsRunde(m_t, alt());
        if (!m_e.auswertbar)
            return nicht(satz("Die AJS-Runde ist noch nicht auswertbar."));
        if (m_anzahl < 2)
            return nicht(satz("Die nächste Runde braucht mindestens zwei Paare."));
        if (!bestimmeZiele(option) || !pruefePunkteschnitt() || !pruefeAnzahl() || !pruefeSetzliste())
            return false;
        for (std::size_t i = 0; i < static_cast<std::size_t>(m_anzahl); ++i)
            if (m_e.paare[m_e.rangfolge[i]].disqualifiziert)
                return nicht(satz("Paar %1 ist disqualifiziert und kann nicht weiterkommen.", m_e.paare[m_e.rangfolge[i]].startnummer));
        haengeAn(neueRunde());
        if (m_parallel || (m_rang && zielphase().typ == Phasentyp::Auswahl)) {
            if (!stelleAnderswertigeUm())
                return false;
            if (m_parallel || !istAjsRunde(m_t.runden.back()))
                return true;
        }
        return schliesseAjsRundeAb();
    }

private:
    bool nicht(const std::string &s)
    {
        if (m_fehler)
            *m_fehler = s;
        return false;
    }

    Runde &alt() { return m_t.runden[static_cast<std::size_t>(m_ri)]; }
    const Schrittziel &zielphase() const { return m_ziele.back(); }
    bool finale() const { return zielphase().typ == Phasentyp::Platzierung; }

    // Zielphase aus dem Ablauf (Regel-Engine Schritt 5): die Rundenart des
    // Aufrufers ist die Wahl der Chairperson, die Engine bildet sie auf die Phase ab.
    bool bestimmeZiele(const std::string &option)
    {
        m_rang = punkteschnittphase(m_t, m_ri, m_regeln);
        if (option.empty() && offeneEntscheidung(m_t, m_ri, m_anzahl, m_regeln).noetig)
            return nicht(satz("Nach dieser Runde verlangt der Ablauf eine Entscheidung der Turnierleitung."));
        Schrittanfrage anfrage;
        anfrage.runde = m_ri;
        anfrage.paare = m_anzahl;
        if (!m_rang) // dort folgt die Phase allein aus dem Ablauf
            anfrage.wunsch = phasentypDerArt(m_art);
        anfrage.option = option;
        const Engineschritt schritt = naechsterSchritt(m_t, m_regeln, anfrage);
        if (schritt.art != Schrittart::Phase)
            return nicht(schritt.fehler.empty() ? satz("Der Ablauf sieht nach dieser Runde keine weitere Runde vor.")
                                                : schritt.fehler);
        // Nur bei punkteschnitt@1: Battle um Platz 3 und um Platz 1 (TAF E.1.7.4), jedes mit seinem Feld aus dem Ablauf.
        m_parallel = m_rang && schritt.ziele.size() > 1;
        if (schritt.ziele.empty() || (schritt.ziele.size() != 1 && !m_parallel))
            return nicht(satz("Der Ablauf sieht parallele Phasen vor; das kann der geführte Ablauf noch nicht."));
        m_ziele = schritt.ziele; // hintere Plätze zuerst, die letzte Runde vergibt Platz 1
        std::stable_sort(m_ziele.begin(), m_ziele.end(), [](const Schrittziel &a, const Schrittziel &b) { return a.platzVon > b.platzVon; });
        return true;
    }

    bool pruefePunkteschnitt()
    {
        if (!m_rang)
            return true;
        const std::string h = punkteschnittHindernis(*m_rang, m_e, m_anzahl);
        if (h.empty())
            return true;
        const Punkteschnittabwaegung x = punkteschnittAbwaegung(*m_rang, m_e);
        if (!x.noetig())
            return nicht(h);
        if ((m_anzahl != x.zuWenige && m_anzahl != x.zuViele) || alt().schnittBegruendung.empty())
            return nicht(x.grund);
        m_begruendungBleibt = true; // die Chairperson wählt zwischen „weniger als die Hälfte“ und „mehr als die Höchstzahl“
        return true;
    }

    bool pruefeAnzahl()
    {
        const AjsAuswahl w = ajsWeiterkommende(m_e, m_anzahl, finale());
        if (m_anzahl != w.mitAllen && !(w.wahl && m_anzahl == w.ohne)) {
            if (m_anzahl > w.mitAllen)
                return nicht(satz("Höchstens %1 Paare können weiterkommen: Die übrigen sind zurückgezogen oder disqualifiziert.", w.mitAllen));
            if (w.gleichstandAnGrenze && m_anzahl == w.ohne)
                return nicht(satz("Bei Gleichstand an der Grenze kommen nach WDSF alle Gleichstehenden weiter (%1 Paare; "
                                  "Chairperson's Handbook 3.11, Rules E.8.1.2).",
                                  w.mitAllen));
            return nicht(w.wahl ? satz("%1 Paare sind wegen Punktgleichheit an der Grenze nicht möglich: %2 oder %3.", m_anzahl, w.ohne,
                                       w.mitAllen)
                                : satz("%1 Paare sind wegen Punktgleichheit an der Grenze nicht möglich: %2.", m_anzahl, w.mitAllen));
        }
        if (!m_rang && m_anzahl >= static_cast<int>(alt().startnummern.size()) && !ajsAlleGleichstehend(alt(), m_e, finale()))
            return nicht(alt().zuQualifizieren > 0 ? satz("Es müssen Paare ausscheiden. Alle kommen nur bei Gleichstand an der Grenze von %1 Paaren weiter.", alt().zuQualifizieren)
                                                   : satz("Es müssen Paare ausscheiden."));
        return true;
    }

    bool pruefeSetzliste() // der Battles: der Setzplatz bestimmt den Gegner
    {
        if (!m_rang)
            return true;
        int grenze = m_anzahl;
        for (const auto &[name, wert] : m_rang->auswahl->parameter)
            if (name == "uebrige") // Crew-Battle: Platz 3 und 4 tanzen auch noch
                grenze += std::atoi(wert.c_str());
        const std::string h = redanceOffen(m_t, m_ri, grenze, m_regeln);
        if (h.empty())
            return true;
        if (alt().schnittBegruendung.empty())
            return nicht(h);
        m_begruendungBleibt = true; // Verzicht auf den Redance, steht im Turnierbericht
        return true;
    }

    Runde neueRunde()
    {
        Runde neu;
        neu.art = m_rang ? rundenartDesTyps(zielphase().typ, false) : m_art;
        if (alt().taenze.size() == m_t.taenze.size()) // vier Tänze der großen Vorrunden gelten nur dort
            neu.taenze = alt().taenze;
        // Wertungsgericht des Turniers (leere Liste), nicht das der alten Runde: Ersatz
        // und Ausfall gelten damit auch hier (setzeWertungsrichter).
        for (std::size_t i = 0; i < static_cast<std::size_t>(m_anzahl); ++i)
            neu.startnummern.push_back(m_e.paare[m_e.rangfolge[i]].startnummer);
        if (ajsMitSkating(alt().ajs.regeln)) // Freilose; AJS 3.0 rechnet weiter wie bisher
            for (int nr : wdsfGesetzteInFolgerunde(m_t, m_ri, m_regeln))
                if (!enthaeltZahl(neu.startnummern, nr))
                    neu.startnummern.push_back(nr);
        std::sort(neu.startnummern.begin(), neu.startnummern.end());
        uebernimmAjs(neu);
        setzePhase(neu, zielphase(), m_ri);
        setzeRundenangaben(neu, m_t, m_regeln);
        if (finale())
            belegeAjsFinaltaenzeVor(m_t, neu, m_regeln);
        uebernimmRueckzuege(neu);
        return neu;
    }

    void uebernimmAjs(Runde &neu)
    {
        neu.verfahren = Wertungsverfahren::Ajs;
        const AjsRegeln &geladen = ajsRegelnDerFassung(m_regeln, m_t, -1, alt().ajs.regeln.fassung);
        neu.ajs.regeln = geladen.vorhanden ? geladen : alt().ajs.regeln;
        neu.ajs.regelwerk = alt().ajs.regelwerk;
        neu.ajs.gruppen = ajsGruppenImGericht(alt().ajs.gruppen, effektiveWertungsrichter(m_t, alt()), m_t.wertungsrichterIds);
        for (int id : m_t.ablauf.ajsAusgefallen)
            if (ajsGruppeVon(neu.ajs, id) >= 0)
                setzeAjsAusgefallen(neu.ajs, id, true);
        neu.ajs.tanzarten = tanzartenFuer(neu.ajs.regeln, finale(), effektiveTaenze(m_t, neu).size());
    }

    // Rückzug (HB 1.22): wer sich trotz Rückzug qualifiziert, steht mit Rückzug
    // vor der Runde in der neuen Runde – Letzter, niemand rückt nach.
    void uebernimmRueckzuege(Runde &neu)
    {
        for (const Rundenausfall &x : alt().ausfaelle) {
            if (x.art == Ausfallart::Disqualifikation || !enthaeltZahl(neu.startnummern, x.startnummer))
                continue;
            if (std::none_of(neu.ausfaelle.begin(), neu.ausfaelle.end(), [&x](const Rundenausfall &y) { return y.startnummer == x.startnummer; }))
                neu.ausfaelle.push_back({x.startnummer, 0, x.art, x.entschuldigt, x.begruendung});
        }
    }

    void haengeAn(const Runde &neu)
    {
        alt().schnitt = m_anzahl;
        if (m_rang && !m_begruendungBleibt) // Begründung einer früheren Wahl
            alt().schnittBegruendung.clear();
        // Spätere Runden fallen weg: Runde `ri` ist wieder offen (Rücknahme, Schritt 6).
        // Schema 2: eine vom Ablauf gesetzte Phase bleibt (Schritt 8, Kleinfund 5c).
        if (m_ri + 1 < static_cast<int>(m_t.runden.size()) && !phaseVomAblaufGesetzt(m_t, m_ri, m_regeln))
            gibPhaseFrei(alt());
        m_t.runden.erase(m_t.runden.begin() + m_ri + 1, m_t.runden.end());
        for (const Schrittziel &z : m_ziele) {
            m_t.runden.push_back(neu);
            if (m_parallel) {
                m_t.runden.back().startnummern = z.starter;
                setzePhase(m_t.runden.back(), z, m_ri);
                setzeRundenangaben(m_t.runden.back(), m_t, m_regeln);
            }
        }
        normalisiere(m_t);
    }

    // Neue Runden, die der Ablauf anders als absolut werten lässt.
    bool stelleAnderswertigeUm()
    {
        for (int i = m_ri + 1; i < static_cast<int>(m_t.runden.size()); ++i) {
            const std::vector<Wertungsangebot> w = zulaessigeWertungen(m_t, i, m_regeln);
            if (!w.empty() && w.front().erfassung != "ajsWerte") {
                halteSchnappschussFest(m_t, i, m_regeln);
                if (!stelleRundeAufWertungUm(m_t, i, w.front().name, m_regeln, m_fehler))
                    return false;
            }
            if (folgeStehtFest(m_t.runden[static_cast<std::size_t>(i)])) // Paarungen nach der Setzliste
                loseStartfolge(m_t, i, 0, {});
        }
        return true;
    }

    bool schliesseAjsRundeAb()
    {
        // Toleranz nach der Vorgabe des neuen Rundentyps (HB 4.2); 0 = Pflichtauswahl.
        const int ni = static_cast<int>(m_t.runden.size()) - 1;
        Runde &neu = m_t.runden.back();
        const AjsRegeln &g = neu.ajs.regeln;
        neu.ajs.toleranz = ajsToleranzvorgabe(g, m_t.turnierform, ajsRundentypImTurnier(g, m_t, ni)).hundertstel;
        neu.ajs.kriterien = ajsKriterienvorgabe(g, m_t.turnierform, ajsRundentypImTurnier(g, m_t, ni));
        if (ajsMitSkating(g) && !finale()) // verlangte Kreuze wie nach einer Kreuzrunde
            neu.zuQualifizieren = zielgroesseFolgerunde(m_t, m_ri, static_cast<int>(neu.startnummern.size()), m_regeln);
        halteSchnappschussFest(m_t, ni, m_regeln);
        // Die absolute Wertung geht nur weiter, wo die neue Phase sie zulässt; im
        // eigenen Ablauf gilt immer die Vorgabe der Phase.
        const std::vector<Wertungsangebot> angebot = zulaessigeWertungen(m_t, ni, m_regeln);
        const bool erlaubt = std::any_of(angebot.begin(), angebot.end(), [](const Wertungsangebot &x) { return x.erfassung == "ajsWerte"; });
        if (!angebot.empty() && (!erlaubt || m_rang) && angebot.front().erfassung != "ajsWerte")
            return stelleRundeAufWertungUm(m_t, ni, angebot.front().name, m_regeln, m_fehler);
        return true;
    }

    Turnier &m_t;
    const int m_ri;
    const int m_anzahl;
    const Rundenart m_art;
    const Regelwerk &m_regeln;
    std::string *m_fehler;
    AjsAuswertung m_e;
    const Phase *m_rang = nullptr; // eigener Ablauf mit punkteschnitt@1
    std::vector<Schrittziel> m_ziele;
    bool m_parallel = false;
    bool m_begruendungBleibt = false;
};

} // namespace

bool legeFolgerundeNachAjsAn(Turnier &t, int ri, int anzahl, Rundenart art, const Regelwerk &regeln, std::string *fehler,
                             const std::string &option)
{
    return AjsFolgerunde(t, ri, anzahl, art, regeln, fehler).lege(option);
}

namespace {

// Die Festlegungen einer AJS-Runde, wie sie auf den Unterlagen stehen.
class Ajsvermerke
{
public:
    Ajsvermerke(const Turnier &t, const Runde &r, const std::vector<Wertungsrichter> &richter, bool begruendungen)
        : m_t(t), m_r(r), m_a(r.ajs), m_g(r.ajs.regeln), m_richter(richter), m_begruendungen(begruendungen), m_taenze(effektiveTaenze(t, r))
    {
    }

    std::vector<std::string> schreibe()
    {
        m_l.push_back(verfahren());
        if (ajsMitSkating(m_g))
            schreibeUmrechnung();
        else if (!ajsOhneToleranz(m_g))
            m_l.push_back(toleranz());
        if (!ajsMitSkating(m_g) && !ajsBuchstaben(m_g) && !ajsEinstufung(m_g))
            schreibeGruppen();
        schreibeSolotaenze();
        for (const Rundenausfall &x : m_r.ausfaelle)
            m_l.push_back(ausfall(x));
        if (kAjsAbzugSichtbar && m_g.abzug != "keiner") // sonst ausgeblendet oder in der Fassung nicht vorgesehen, nicht gerechnet (werteAjs)
            for (const auto &x : m_a.abzuege)
                m_l.push_back(satz("Abzug der Chairperson: Paar %1, %2: −%3", x.startnummer, tanz(x.tanz), ajsPunkteText(x.tausendstel) + grund(x.grund)));
        return std::move(m_l);
    }

private:
    std::string kennung(int id) const
    {
        for (const auto &w : m_richter)
            if (w.id == id)
                return w.kennung.empty() ? std::to_string(id) : w.kennung;
        return std::to_string(id);
    }
    std::string tanz(int i) const { return i < static_cast<int>(m_taenze.size()) ? m_taenze[static_cast<std::size_t>(i)] : satz("Tanz %1", i + 1); }
    std::string grund(const std::string &s) const { return s.empty() || !m_begruendungen ? std::string() : " (" + s + ")"; }

    std::string rundentyp() const
    {
        for (std::size_t i = 0; i < m_t.runden.size(); ++i)
            if (&m_t.runden[i] == &m_r)
                return ajsRundentypImTurnier(m_g, m_t, static_cast<int>(i));
        return ajsRundentyp(static_cast<int>(m_r.startnummern.size()), istPlatzierungsrunde(m_r));
    }

    std::string verfahren() const
    {
        const std::string regelwerk = m_a.regelwerk.empty() ? std::string() : satz(", Regelwerk %1", m_a.regelwerk);
        if (ajsBuchstaben(m_g))
            return satz("Punkte und Buchstaben (A = 4, B = 3, C = 2, D = 1, X = 0,5)%1", regelwerk);
        if (ajsEinstufung(m_g))
            return !m_g.klassenAbProzent.empty()
                       ? satz("Einstufung nach der Summe aller Punkte: %1 ab %2 % der möglichen%3", m_g.klassenAbProzent.front().first, m_g.klassenAbProzent.front().second, regelwerk)
                       : satz("Einstufung: höchste Klasse, für die mehr als die Hälfte der Wertungsrichter ist%1", regelwerk);
        if (ajsNotensumme(m_g))
            return satz("Noten je Auftritt addiert, die kleinste Summe gewinnt%1", regelwerk);
        return satz("Absolute Wertung AJS %1 (Verfahren %2)%3", m_g.fassung, m_g.verfahren, regelwerk);
    }

    void schreibeUmrechnung()
    {
        std::string werte;
        for (const AjsSpalte &s : ajsSpalten(m_a, -1))
            werte += (werte.empty() ? "" : ", ") + s.kuerzel;
        werte = satz("Werte je Gruppentanz: %1", werte);
        if (const int v = ajsKriterienvorgabe(m_g, m_t.turnierform, rundentyp()); v != m_a.kriterien)
            werte += satz(" – abweichend von der Vorgabe (%1)", v);
        m_l.push_back(werte);
        m_l.push_back(istPlatzierungsrunde(m_r) ? satz("Werte in Plätze umgerechnet, gewertet nach dem Skatingsystem")
                                                : satz("Werte in Kreuze umgerechnet: %1 Kreuze je Wertungsrichter, Tanz und Wert", m_r.zuQualifizieren));
        for (int id : m_a.ausgefallen)
            m_l.push_back(satz("Wertungsrichter %1 für diese Runde ausgefallen", kennung(id)));
    }

    // Vorgabe nach Turnierform und Rundentyp (Chairperson's Handbook 4.2);
    // Abweichung bzw. Festlegung durch die Chairperson wird vermerkt.
    std::string toleranz() const
    {
        const std::string typ = rundentyp();
        const AjsToleranzvorgabe v = ajsToleranzvorgabe(m_g, m_t.turnierform, typ);
        std::string s = satz("Toleranz: %1", (m_a.toleranz > 0 ? ajsToleranzText(m_a.toleranz) : satz("nicht gewählt")));
        if (m_a.toleranz > 0 && v.chairperson)
            s += satz(" – von der Chairperson festgelegt (keine WDSF-Vorgabe für %1)", m_t.turnierform);
        else if (m_a.toleranz > 0 && v.geltung && v.hundertstel > 0 && v.hundertstel != m_a.toleranz)
            s += satz(" – abweichend von der Vorgabe %1 für %2 (%3, Chairperson's Handbook 4.2)", ajsToleranzText(v.hundertstel),
                      m_t.turnierform, typ);
        return s;
    }

    void schreibeGruppen()
    {
        for (std::size_t i = 0; i < m_a.gruppen.size() && i < m_g.gruppen.size(); ++i) {
            std::string wer;
            for (int id : m_a.gruppen[i])
                wer += (wer.empty() ? "" : " ") + kennung(id) + (ajsAusgefallen(m_a, id) ? satz(" (ausgefallen)") : "");
            m_l.push_back(wer.empty() ? satz("Gruppe %1:", m_g.gruppen[i]) : satz("Gruppe %1: %2", m_g.gruppen[i], wer));
        }
    }

    void schreibeSolotaenze()
    {
        std::string solo;
        for (std::size_t i = 0; i < m_taenze.size(); ++i)
            if (istAjsSolotanz(m_r, static_cast<int>(i)))
                solo += (solo.empty() ? "" : ", ") + m_taenze[i];
        if (!solo.empty())
            m_l.push_back(satz("Solotänze: %1", solo));
    }

    std::string ausfall(const Rundenausfall &x) const
    {
        const std::string nr = satz("Paar %1", x.startnummer);
        if (x.art == Ausfallart::Disqualifikation)
            return satz("%1: disqualifiziert – letzter Platz der Runde%2", nr, grund(x.begruendung));
        if (x.abTanz <= 0)
            return satz("%1: Rückzug vor der Runde – letzter Platz der Runde, kein Paar rückt nach (HB 1.22)", nr);
        return satz("%1: Rückzug ab %2 – Wertungen bis dahin zählen (HB 1.22)", nr, tanz(x.abTanz));
    }

    const Turnier &m_t;
    const Runde &m_r;
    const AjsRunde &m_a;
    const AjsRegeln &m_g;
    const std::vector<Wertungsrichter> &m_richter;
    const bool m_begruendungen;
    const std::vector<std::string> &m_taenze;
    std::vector<std::string> m_l;
};

} // namespace

std::vector<std::string> ajsVermerke(const Turnier &t, const Runde &r, const std::vector<Wertungsrichter> &richter, bool begruendungen)
{
    if (!istAjsRunde(r))
        return {};
    return Ajsvermerke(t, r, richter, begruendungen).schreibe();
}

} // namespace tz
