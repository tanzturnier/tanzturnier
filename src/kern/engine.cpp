#include "kern/engine.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/phasenstand.h"
#include "kern/regelwerk.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <regex>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <set>

namespace tz {

namespace {

std::string q(const std::string &s) { return "„" + s + "“"; }

bool zahlTrifftZu(const Zahlbedingung &z, int wert)
{
    if (!z.gesetzt())
        return true;
    if (wert < 0)
        return false;
    if (z.ab >= 0 && wert < z.ab)
        return false;
    if (z.bis >= 0 && wert > z.bis)
        return false;
    if (z.gleich >= 0 && wert != z.gleich)
        return false;
    return true;
}

int getanztIn(const Graphlage &lage, const std::string &phase)
{
    for (const auto &[p, n] : lage.getanzt)
        if (p == phase)
            return n;
    return 0;
}

Engineschritt fehler(std::string text)
{
    Engineschritt s;
    s.art = Schrittart::Fehler;
    s.fehler = std::move(text);
    return s;
}

int feldgroesse(const std::string &feld, const Graphlage &lage)
{
    if (feld == "gewaehlte")
        return lage.gewaehlt;
    if (feld == "uebrige")
        return lage.uebrige;
    return lage.starter;
}

// Platzbereiche der Ziele eines Schritts aus den Feldgrößen (`groesse` je Ziel, -1 = unbekannt).
void setzePlatzbereiche(Engineschritt &s, const std::vector<int> &groesse)
{
    for (std::size_t i = 0; i < s.ziele.size(); ++i) {
        Schrittziel &z = s.ziele[i];
        z.platzVon = z.platzBis = 0;
        if (z.typ == Phasentyp::Platzierung && z.plaetze.ab > 0 && groesse[i] > 0) {
            z.platzVon = z.plaetze.ab;
            z.platzBis = z.plaetze.ab + groesse[i] - 1;
        }
    }
    // anschliessendAn: an eine Phase desselben Schritts (Kette, ohne Kreis: die
    // Prüfung lehnt Kreise ab; höchstens so viele Runden wie Ziele).
    for (std::size_t runde = 0; runde < s.ziele.size(); ++runde)
        for (std::size_t i = 0; i < s.ziele.size(); ++i) {
            Schrittziel &z = s.ziele[i];
            if (z.typ != Phasentyp::Platzierung || z.plaetze.anschliessendAn.empty() || z.platzVon > 0 || groesse[i] <= 0)
                continue;
            for (const Schrittziel &v : s.ziele)
                if (v.phase == z.plaetze.anschliessendAn && v.platzBis > 0) {
                    z.platzVon = v.platzBis + 1;
                    z.platzBis = z.platzVon + groesse[i] - 1;
                }
        }
}

Schrittziel zielAus(const Phase &p, const std::string &feld)
{
    Schrittziel z;
    z.phase = p.id;
    z.name = p.name;
    z.typ = p.typ;
    z.feld = feld;
    if (p.typ == Phasentyp::Platzierung) {
        z.plaetze.ab = p.plaetzeAb;
        z.plaetze.anschliessendAn = p.anschliessendAn;
    }
    return z;
}

// Höchstzahl einer wiederholbaren Phase (Review-Fund 2): gemeinsam für Ziele
// aus `weiter` und für die gewählte Option einer Entscheidung. Leer = erlaubt.
// `hoechstens: "ausRegeln"` prüft hier nichts: die Prüfung der Ablaufdaten
// (pruefeAblaufdaten) lässt es nur zu, wenn jede Phase, die in diese Phase
// führt, mit einzel-tso-schnitt@1 auswählt; dessen Schnittanalyse begrenzt die
// Zwischenrunden nach regeln.runden.zwischenrundenHoechstens (TSO F I 6.5.1.1).
std::string hoechstzahlUeberschritten(const Ablaufdefinition &a, const Phase &p, const Graphlage &lage)
{
    if (p.wiederholbar && p.hoechstens > 0 && getanztIn(lage, p.id) >= p.hoechstens)
        return satz("Phase %1 ist höchstens %2-mal vorgesehen (Ablauf %3)", q(p.id), p.hoechstens, q(a.name));
    return {};
}

// Schritt aus einem getroffenen Übergang. `istStart`: Feld einer gewählten Option ist „alle“.
Engineschritt ausUebergang(const Ablaufdefinition &a, const Uebergang &u, const Graphlage &lage, bool istStart,
                           const std::string &von)
{
    Engineschritt s;
    s.phase = von;
    s.ausgang = lage.ausgang;
    s.uebrige = u.uebrige;
    for (const Ziel &z : u.ziele) {
        if (z.ziel != kZielEntscheidung)
            continue;
        // Entscheidung: mit gewählter Option weiter, sonst anhalten und fragen.
        if (!lage.option.empty()) {
            if (std::find(z.optionen.begin(), z.optionen.end(), lage.option) == z.optionen.end())
                return fehler(satz("Option %1 steht bei dieser Entscheidung nicht zur Wahl", q(lage.option)));
            const Phase *p = a.phase(lage.option);
            if (!p)
                return fehler(satz("Phase %1 gibt es im Ablauf nicht", q(lage.option)));
            if (const std::string h = hoechstzahlUeberschritten(a, *p, lage); !h.empty())
                return fehler(h);
            s.art = Schrittart::Phase;
            s.ziele.push_back(zielAus(*p, istStart ? "alle" : "gewaehlte"));
            s.durch = z.durch;
            s.begruendungPflicht = z.begruendungPflicht;
            return s;
        }
        s.art = Schrittart::Entscheidung;
        s.durch = z.durch;
        s.optionen = z.optionen;
        s.begruendungPflicht = z.begruendungPflicht;
        return s;
    }
    s.art = Schrittart::Phase;
    for (const Ziel &z : u.ziele) {
        const Phase *p = a.phase(z.ziel);
        if (!p)
            return fehler(satz("Phase %1 gibt es im Ablauf nicht", q(z.ziel)));
        if (const std::string h = hoechstzahlUeberschritten(a, *p, lage); !h.empty())
            return fehler(h);
        s.ziele.push_back(zielAus(*p, z.feld.empty() ? "alle" : z.feld));
    }
    if (s.ziele.empty())
        return fehler(satz("Übergang ohne Ziel"));
    return s;
}

// Wahl der Turnierleitung (Graphlage::wunsch): erster Übergang mit einem Ziel
// dieses Typs, sonst eine Option einer Entscheidung dieses Typs.
Engineschritt nachWunsch(const Ablaufdefinition &a, const std::vector<Uebergang> &l, const Graphlage &lage,
                         bool istStart, const std::string &von)
{
    const Phasentyp w = *lage.wunsch;
    for (const Uebergang &u : l)
        for (const Ziel &z : u.ziele) {
            if (z.ziel == kZielEntscheidung)
                continue;
            if (const Phase *p = a.phase(z.ziel); p && p->typ == w) {
                Uebergang nur = u;
                nur.ziele = {z};
                Engineschritt s = ausUebergang(a, nur, lage, istStart, von);
                s.abweichung = true;
                return s;
            }
        }
    for (const Uebergang &u : l)
        for (const Ziel &z : u.ziele)
            if (z.ziel == kZielEntscheidung)
                for (const auto &o : z.optionen)
                    if (const Phase *p = a.phase(o); p && p->typ == w) {
                        Graphlage mit = lage;
                        mit.option = o;
                        Engineschritt s = ausUebergang(a, u, mit, istStart, von);
                        s.abweichung = true;
                        return s;
                    }
    return fehler(satz("Nach %1 sieht der Ablauf %2 keine Phase vom Typ %3 vor",
                       (von.empty() ? satz("dem Einstieg") : satz("Phase %1", q(von))), q(a.name), phasentypName(w)));
}

Engineschritt werteUebergaenge(const Ablaufdefinition &a, const std::vector<Uebergang> &l, const Graphlage &lage,
                               bool istStart, const std::string &von)
{
    Engineschritt s;
    bool getroffen = false;
    for (const Uebergang &u : l)
        if (u.wenn.sonst || bedingungTrifftZu(u.wenn, lage)) {
            s = ausUebergang(a, u, lage, istStart, von);
            getroffen = true;
            break;
        }
    if (!getroffen)
        s = fehler(satz("kein Übergang trifft zu (%1, Ablauf %2)",
                        (von.empty() ? std::string("Einstieg") : satz("Phase %1", q(von))), q(a.name)));
    if (lage.wunsch && !(s.art == Schrittart::Phase && !s.ziele.empty() && s.ziele.front().typ == *lage.wunsch))
        s = nachWunsch(a, l, lage, istStart, von);
    if (s.art == Schrittart::Phase) {
        std::vector<int> g;
        for (const auto &z : s.ziele)
            g.push_back(feldgroesse(z.feld, lage));
        setzePlatzbereiche(s, g);
    }
    return s;
}

} // namespace

bool bedingungTrifftZu(const Bedingung &b, const Graphlage &lage)
{
    if (b.sonst)
        return true;
    if (!b.ausgang.empty() && b.ausgang != lage.ausgang)
        return false;
    if (!zahlTrifftZu(b.starter, lage.starter) || !zahlTrifftZu(b.gewaehlt, lage.gewaehlt)
        || !zahlTrifftZu(b.uebrige, lage.uebrige))
        return false;
    if (!b.getanztPhase.empty() && !zahlTrifftZu(b.getanzt, getanztIn(lage, b.getanztPhase)))
        return false;
    if (!b.turnierformen.empty()
        && std::find(b.turnierformen.begin(), b.turnierformen.end(), lage.turnierform) == b.turnierformen.end())
        return false;
    if (!b.wertungen.empty() && std::find(b.wertungen.begin(), b.wertungen.end(), lage.wertung) == b.wertungen.end())
        return false;
    return true;
}

Engineschritt ersterSchritt(const Ablaufdefinition &a, const Graphlage &lage)
{
    if (!a.start.empty())
        return werteUebergaenge(a, a.start, lage, true, {});
    if (!a.planungsfolgen.empty())
        return fehler(satz("Einstieg über Planungsfolgen (rundentabelle@1) kann die Engine noch nicht ausführen"));
    if (a.phasen.empty())
        return fehler(satz("Ablauf %1 hat keine Phase", q(a.name)));
    Uebergang u;
    u.wenn.sonst = true;
    Ziel z;
    z.ziel = a.phasen.front().id;
    z.feld = "alle";
    u.ziele.push_back(z);
    return werteUebergaenge(a, {u}, lage, true, {});
}

Engineschritt naechsterSchritt(const Ablaufdefinition &a, const std::string &phase, const Graphlage &lage)
{
    const Phase *p = a.phase(phase);
    if (!p)
        return fehler(satz("Phase %1 gibt es im Ablauf %2 nicht", q(phase), q(a.name)));
    if (p->typ == Phasentyp::Platzierung) {
        Engineschritt s;
        s.art = Schrittart::Ende;
        s.phase = phase;
        return s;
    }
    return werteUebergaenge(a, p->weiter, lage, false, phase);
}

// --- 2. Bausteine ------------------------------------------------------------

namespace {

// Einstieg nach Einzel (Entwurf 2.6, gekapselt): wie bisher legeErsteRundeAn.
// WDSF Open (Rundentabelle wdsfOpen, Form-Erkennung istWdsfOpenPaarturnier)
// nach dem WDSF-Rundenplan, sonst Vorrunde über endrundePaare. Beide
// Kennungen rechnen gleich: welche Form ein Open ist, entscheidet heute das
// Turnier, nicht die Kennung.
std::string einzelEinstieg(const Einstiegslage &e)
{
    const Regelwerk &r = *e.regeln;
    const auto &rr = r.regeln.runden;
    if (!e.manuell && nachWdsfPlan(*e.turnier, r) && !(istWdsfOpenPaarturnier(*e.turnier) && rr.wdsfOpen.empty())) {
        const auto plan = wdsfRundenfolge(*e.turnier, e.paare, e.gesetzte, r);
        if (plan.empty())
            return {};
        return phasentypDerArt(plan.front().art) == Phasentyp::Platzierung ? "endrunde" : "vorrunde";
    }
    return e.paare > rr.endrundePaare ? "vorrunde" : "endrunde";
}

std::vector<int> ohne(const std::vector<int> &alle, const std::vector<int> &weg)
{
    std::vector<int> u;
    for (int n : alle)
        if (std::find(weg.begin(), weg.end(), n) == weg.end())
            u.push_back(n);
    return u;
}

// Auswahl nach Einzel (Entwurf 2.6, gekapselt): schnittanalyse wie bisher
// zielFuerSchnitt; das Feld wie bisher die Folgerunde (feldDerFolgerunde, mit
// WDSF-Freilosen und Sternchenpaaren). Nur für Kreuzrunden: eine AJS-Runde hat
// ihre Auswahl im AJS-Weg (der Aufrufer wählt die Zielart).
Auswahl einzelSchnitt(const Auswahllage &l)
{
    Auswahl w;
    const Turnier &t = *l.turnier;
    const Runde &r = t.runden[static_cast<std::size_t>(l.runde)];
    if (erfassungsart(r) != Erfassungsart::Kreuze)
        return w;
    const Schnittanalyse a = schnittanalyse(t, l.runde, *l.regeln);
    int paare = l.paare;
    if (paare > 0) {
        const Schnittoption *beste = nullptr;
        for (const auto &o : a.optionen)
            if (o.paare == paare && (!beste || o.zulaessigkeit < beste->zulaessigkeit))
                beste = &o;
        if (beste)
            w.ausgang = beste->ziel == Rundenziel::Endrunde ? "endrunde" : "zwischenrunde";
        else
            // Zahl ohne Einstufung (kein möglicher Schnitt): keine feste Grenze
            // (Review-Fund 3), sondern die Entscheidung der Turnierleitung. Die
            // Wahl der Rundenart (Graphlage::wunsch) führt wie bisher weiter;
            // zielFuerSchnitt grenzt dann nach regeln.runden.endrundePaare ab.
            w.ausgang = "entscheidung";
    } else if (a.vorschlag >= 0) {
        const Schnittoption &o = a.optionen[static_cast<std::size_t>(a.vorschlag)];
        w.ausgang = o.ziel == Rundenziel::Endrunde ? "endrunde" : "zwischenrunde";
        paare = o.paare;
    } else {
        w.ausgang = "entscheidung";
    }
    if (paare > 0) {
        w.gewaehlte = feldDerFolgerunde(t, l.runde, paare, *l.regeln);
        w.uebrige = ohne(r.startnummern, w.gewaehlte);
    }
    return w;
}

// Mehrheit der Kreuze (kreuzmehrheit@1, kern/formation.h): Ausgang und Zahl wie
// einzelSchnitt aus der Schnittanalyse; das Feld ohne Ausfälle der Runde, denn
// wer abbricht, tanzt auch kein Kleines Finale (G I 20.4).
Auswahl mehrheitAuswahl(const Auswahllage &l)
{
    Auswahl w = einzelSchnitt(l);
    const Turnier &t = *l.turnier;
    const Runde &r = t.runden[static_cast<std::size_t>(l.runde)];
    if (w.gewaehlte.empty())
        return w;
    w.gewaehlte = mehrheitsfeld(t, r, static_cast<int>(w.gewaehlte.size()));
    w.uebrige = ohne(aktiveStarter(t, r), w.gewaehlte);
    return w;
}

// Hoffnungsrunde (aufsteiger@1, kern/formation.h): `paare` zählt die Aufsteiger; das Feld der
// nächsten Runde sind sie und die direkt Qualifizierten der Runde davor.
Auswahl aufsteigerAuswahl(const Auswahllage &l)
{
    Auswahl w = mehrheitAuswahl(l);
    const Turnier &t = *l.turnier;
    if (w.gewaehlte.empty() && mindestschnitt(t, t.runden[static_cast<std::size_t>(l.runde)]) > 0)
        return w;
    const std::vector<int> direkt = direktQualifizierte(*l.turnier, l.runde);
    w.gewaehlte.insert(w.gewaehlte.end(), direkt.begin(), direkt.end());
    std::sort(w.gewaehlte.begin(), w.gewaehlte.end());
    return w;
}

// Teiler mit Gleichstand (kreuzschnitt@1, kern/formation.h). Mit 7 nach der
// Vorrunde ist die Endrunde erlaubt, nicht vorgeschrieben (I 60.5.3): Ausgang
// „endrundeMoeglich“, der Ablauf fragt die Turnierleitung.
Auswahl kreuzschnittAuswahl(const Auswahllage &l)
{
    Auswahl w = mehrheitAuswahl(l);
    if (w.ausgang == "endrunde") {
        const Schnittanalyse a = schnittanalyse(*l.turnier, l.runde, *l.regeln);
        for (const Schnittoption &o : a.optionen)
            if (o.paare == static_cast<int>(w.gewaehlte.size()) && o.zulaessigkeit == Zulaessigkeit::Zulaessig)
                w.ausgang = "endrundeMoeglich";
    }
    return w;
}

// Schnitt nach der Rangfolge der absoluten Wertung (punkteschnitt@1,
// kern/formation.h): Zahl von der Chairperson, sonst der Vorschlag der Phase.
Auswahl punkteschnittAuswahl(const Auswahllage &l)
{
    Auswahl w;
    const Turnier &t = *l.turnier;
    const Runde &r = t.runden[static_cast<std::size_t>(l.runde)];
    if (erfassungsart(r) != Erfassungsart::AjsWerte)
        return w;
    const AjsAuswertung e = werteAjsRunde(t, r);
    const int n = l.paare > 0 ? l.paare : l.phase ? punkteschnittVorschlag(*l.phase, gestarteteDerRunde(r)) : 0;
    if (!e.auswertbar || n <= 0)
        return w;
    for (std::size_t i = 0; i < e.rangfolge.size() && static_cast<int>(i) < n; ++i)
        w.gewaehlte.push_back(e.paare[e.rangfolge[i]].startnummer);
    std::sort(w.gewaehlte.begin(), w.gewaehlte.end());
    w.uebrige = ohne(r.startnummern, w.gewaehlte);
    // „uebrige“: Nur die nächsten so vielen tanzen noch (Crew-Battle um Platz 3, TAF E.1.7.4), die anderen scheiden aus.
    int hoechstens = 0;
    if (l.phase && l.phase->auswahl)
        for (const auto &[name, wert] : l.phase->auswahl->parameter)
            if (name == "uebrige")
                hoechstens = std::atoi(wert.c_str());
    if (hoechstens > 0) {
        w.uebrige.clear();
        for (std::size_t i = w.gewaehlte.size(); i < e.rangfolge.size() && static_cast<int>(w.uebrige.size()) < hoechstens; ++i)
            if (!e.paare[e.rangfolge[i]].letzter)
                w.uebrige.push_back(e.paare[e.rangfolge[i]].startnummer);
        std::sort(w.uebrige.begin(), w.uebrige.end());
    }
    return w;
}

// Entscheidung der Turnierleitung (entscheidung@1): immer Ausgang
// „entscheidung“; mit gewählter Zahl das Feld der Kreuzrunde wie Einzel.
Auswahl entscheidungAuswahl(const Auswahllage &l)
{
    Auswahl w;
    w.ausgang = "entscheidung";
    const Turnier &t = *l.turnier;
    const Runde &r = t.runden[static_cast<std::size_t>(l.runde)];
    if (l.paare > 0 && erfassungsart(r) == Erfassungsart::Kreuze) {
        w.gewaehlte = feldDerFolgerunde(t, l.runde, l.paare, *l.regeln);
        w.uebrige = ohne(r.startnummern, w.gewaehlte);
    }
    return w;
}

// std::deque: Zeiger aus findePlanungsbaustein/findeAuswahlbaustein bleiben
// gültig, wenn ein Test einen Baustein anmeldet (Review-Fund 10).
std::deque<Planungsbaustein> &planungen()
{
    static std::deque<Planungsbaustein> l{{"einzel-tso-runden@1", einzelEinstieg}, {"wdsf-open-runden@1", einzelEinstieg}};
    return l;
}

std::deque<Auswahlbaustein> &auswahlen()
{
    static std::deque<Auswahlbaustein> l{{"einzel-tso-schnitt@1", einzelSchnitt}, {kKreuzmehrheit, mehrheitAuswahl},
                                         {kKreuzschnitt, kreuzschnittAuswahl}, {kZielzahl, einzelSchnitt}, {kAufsteiger, aufsteigerAuswahl},
                                         {kRundenstaerke, mehrheitAuswahl}, {kBegegnung, mehrheitAuswahl},
                                         {kPunkteschnitt, punkteschnittAuswahl}, {"entscheidung@1", entscheidungAuswahl}};
    return l;
}

template <class T> void ersetzeOderErgaenze(std::deque<T> &l, const T &b)
{
    for (auto &x : l)
        if (x.kennung == b.kennung) {
            x = b;
            return;
        }
    l.push_back(b);
}

} // namespace

const Planungsbaustein *findePlanungsbaustein(const std::string &kennung)
{
    for (const auto &b : planungen())
        if (b.kennung == kennung)
            return &b;
    return nullptr;
}

const Auswahlbaustein *findeAuswahlbaustein(const std::string &kennung)
{
    for (const auto &b : auswahlen())
        if (b.kennung == kennung)
            return &b;
    return nullptr;
}

void meldeBausteinAn(const Bausteinbeschreibung &b, const Planungsbaustein &p)
{
    ergaenzeBausteinkatalog(b);
    ersetzeOderErgaenze(planungen(), p);
}

void meldeBausteinAn(const Bausteinbeschreibung &b, const Auswahlbaustein &a)
{
    ergaenzeBausteinkatalog(b);
    ersetzeOderErgaenze(auswahlen(), a);
}

// --- 3. Turnier-Anbindung ----------------------------------------------------

namespace {

// Was der Kern je Phasentyp tatsächlich tut (Review-Fund 1). Gelesene, aber
// nicht ausgeführte Schema-2-Angaben sperren, sobald sie davon abweichen;
// fehlt eine Angabe, gilt das Kernverhalten (keine Behauptung, keine Sperre).
// Ausnahme `sonderfaelle`: dort heißt „fehlt“ „keine“, denn die Liste nennt,
// welche Sonderfälle erfasst werden dürfen (Entwurf 3.1/A10).
struct Kernverhalten {
    const char *rang;
    const char *bekanntgabe;
    std::vector<std::string> sonderfaelle;
    std::vector<std::string> gleichstand; // zulässige Gleichstandsbausteine (leer = keiner)
};

Kernverhalten kernverhalten(Phasentyp t)
{
    if (t == Phasentyp::Platzierung) // skating@1: Plätze, niedriger besser, Lift/Ausfall, geteilte Plätze
        return {"niedrigerBesser", "wahl", {"ausfall", "lift"}, {"geteilt-mittelwert@1"}};
    return {"hoeherBesser", "geschlossen", {}, {}}; // kreuzsumme@1: Kreuze, mehr besser; Gleichstand am Schnitt entscheidet die Turnierleitung
}

std::string namen(std::vector<std::string> l)
{
    std::sort(l.begin(), l.end());
    std::string s;
    for (const auto &x : l)
        s += (s.empty() ? "" : ", ") + x;
    return s.empty() ? std::string("keine") : s;
}

void pruefeParameterlos(const Bausteinbezug &b, const std::string &pfad, const std::string &kann, std::vector<std::string> &g)
{
    if (!b.parameter.empty())
        g.push_back(pfad + ".parameter: Parameter von " + b.kennung + kann + " (der Baustein hat keine)");
    if (!b.einheit.empty())
        g.push_back(pfad + ".einheit: " + q(b.einheit) + kann);
}

// „fuehrung“: „einzel“: Der Kern führt die Runden nach seinen Einzelregeln und
// liest dabei nicht jede Angabe des Ablaufs. Was er nicht liest, muss so
// dastehen, wie er es tut, sonst wäre die Datei eine falsche Behauptung.
class Einzelfuehrungspruefung
{
public:
    Einzelfuehrungspruefung(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln, const std::string &A, const std::string &kann,
                            std::vector<std::string> &g)
        : m_d(d), m_a(a), m_regeln(regeln), m_A(A), m_nach(kann + " (mit „fuehrung“: „einzel“)"), m_g(g)
    {
    }

    void pruefe()
    {
        if (!m_a.planung || (m_a.planung->kennung != "einzel-tso-runden@1" && m_a.planung->kennung != "wdsf-open-runden@1"))
            m_g.push_back(m_A + ".planung: andere als einzel-tso-runden@1 und wdsf-open-runden@1" + m_nach);
        if (m_a.platzziffern.vorhanden)
            m_g.push_back(m_A + ".platzziffern:" + m_nach);
        for (const Stichrundenregel &s : m_a.stichrunde)
            if ((s.zweck != "platzEins" && s.zweck != "meisterschaft") || !s.turnierformen.empty())
                m_g.push_back(m_A + ".stichrunde: andere als „platzEins“ und „meisterschaft“ für alle Turnierformen" + m_nach);
        for (std::size_t i = 0; i < m_a.phasen.size(); ++i) {
            const std::string P = m_A + ".phasen[" + std::to_string(i) + "]";
            pruefePhase(m_a.phasen[i], P);
            pruefeWertungen(m_a.phasen[i], P);
        }
    }

private:
    void pruefePhase(const Phase &p, const std::string &P)
    {
        const bool platz = p.typ == Phasentyp::Platzierung;
        if (platz ? p.id != "endrunde" : p.id != "vorrunde" && p.id != "zwischenrunde")
            m_g.push_back(P + ".id: " + q(p.id) + m_nach + "; erwartet „vorrunde“, „zwischenrunde“, „endrunde“");
        if (platz ? p.plaetzeAb != 1 : p.typ != Phasentyp::Auswahl)
            m_g.push_back(P + ": Phase dieser Art" + m_nach);
        if (p.startfolge && p.startfolge->kennung != "gruppen-gelost@1")
            m_g.push_back(P + ".startfolge: " + p.startfolge->kennung + m_nach);
        if (p.mindestStarter > 0)
            m_g.push_back(P + ".mindestStarter:" + m_nach);
        if (!p.taenzeImWechsel.empty() || p.tanzdauerBis > 0 || !p.durchgaenge.empty())
            m_g.push_back(P + ".taenze, tanzdauer, durchgaenge:" + m_nach);
        if (!p.hoffnungsrunde.empty())
            m_g.push_back(P + ".hoffnungsrunde:" + m_nach);
        if (p.finalaufteilung.vorgesehen())
            m_g.push_back(P + ".finalaufteilung:" + m_nach);
    }

    void pruefeWertungen(const Phase &p, const std::string &P)
    {
        const bool platz = p.typ == Phasentyp::Platzierung;
        for (const Phase *v : phasenvarianten(p)) {
            if (!platz && (!v->auswahl || v->auswahl->kennung != "einzel-tso-schnitt@1"))
                m_g.push_back(P + ".auswahl: andere als einzel-tso-schnitt@1" + m_nach);
            if (!platz && v->kreuzvorgabe.art != "tabelle")
                m_g.push_back(P + ".kreuzvorgabe: andere als „tabelle“" + m_nach);
            if (const Wertungsschema *w = m_d.wertung(v->wertung); w && w->einheit != "tanz")
                m_g.push_back("wertungen." + w->name + ".einheit: " + q(w->einheit) + m_nach);
        }
        // Vorgabe darf die absolute Wertung nur sein, wo die Geltung dasselbe sagt.
        if (const Wertungsschema *w = m_d.wertung(p.wertung); w && w->erfassung == "ajsWerte" && !(platz && ajsGeltungDesAblaufs(m_d, m_a, m_regeln, "finale")))
            m_g.push_back(P + ".wertung: absolute Wertung als Vorgabe" + m_nach + "; Vorgabe ist sie, wo regeln.ajs.geltung sie vorsieht");
    }

    const Ablaufdaten &m_d;
    const Ablaufdefinition &m_a;
    const Regelwerk &m_regeln;
    const std::string &m_A;
    const std::string m_nach;
    std::vector<std::string> &m_g;
};

} // namespace

const AjsGeltung *ajsGeltungDesAblaufs(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln, const std::string &runde)
{
    std::vector<std::string> formen;
    for (const Artablauf &art : d.arten) {
        if (art.ablauf == a.name)
            return nullptr; // gilt auch für nicht genannte Turnierformen
        for (const auto &[form, ablauf] : art.ablaufJeForm)
            if (ablauf == a.name)
                formen.push_back(form);
        for (const Gruppenablauf &g : art.ablaufJeStartgruppe)
            if (g.ablauf == a.name)
                formen.insert(formen.end(), g.turnierformen.begin(), g.turnierformen.end());
    }
    const auto in = [](const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); };
    if (!formen.empty() && a.wertungswahl)
        for (const AjsGeltung &x : regeln.regeln.ajs.geltung)
            if (!x.ermessen && !x.runden.empty() && (runde.empty() || in(x.runden, runde))
                && std::all_of(formen.begin(), formen.end(), [&](const std::string &f) { return in(x.formen, f); }))
                return &x;
    return nullptr;
}

namespace {

// Nennt, was der Kern von einem Ablauf nicht ausführen kann.
class Ausfuehrbarkeit
{
public:
    Ausfuehrbarkeit(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln) : m_d(d), m_a(a), m_regeln(regeln), m_A("ablaeufe." + a.name) {}

    std::vector<std::string> gruende()
    {
        // Stichrunden: stichrunde-skating@1 (kern/stichrunde) für „platzEins“,
        // „meisterschaft“ oder einen Platzbereich, auch nur für einzelne
        // Turnierformen (kern/stichrunde, stichrundenplaetze). Voraussetzung ist der
        // Platzbaustein aus regeln.verfahren.stichrunde.
        for (std::size_t i = 0; i < m_a.stichrunde.size(); ++i)
            pruefeStichrunde(m_a.stichrunde[i], m_A + ".stichrunde[" + std::to_string(i) + "]");
        pruefeAblaufangaben();
        if (m_a.einzelfuehrung)
            Einzelfuehrungspruefung(m_d, m_a, m_regeln, m_A, m_kann, m_g).pruefe();
        // Jede Phase mit jeder zulässigen Wertung, wie sie damit läuft.
        for (const auto &[i, variante] : varianten())
            pruefeVariante(*variante, m_A + ".phasen[" + std::to_string(i) + "]");
        // Mehrere Wertungen einer Phase nennen gemeinsame Gründe mehrfach.
        std::set<std::string> gesehen;
        std::erase_if(m_g, [&](const std::string &x) { return !gesehen.insert(x).second; });
        return std::move(m_g);
    }

private:
    void pruefeStichrunde(const Stichrundenregel &st, const std::string &S)
    {
        if (!auswertungAusRegeldatei(m_regeln.regeln.verfahrenFuer("stichrunde"))) {
            m_g.push_back(S + ": eine Stichrunde" + m_kann + " (regeln.verfahren.stichrunde nennt kein Platzverfahren)");
            return;
        }
        if (!st.zweck.empty() && st.zweck != "platzEins" && st.zweck != "meisterschaft" && st.zweck != "qualifikation" && st.zweck != "relegation"
            && st.zweck != "siegerDisqualifiziert" && st.zweck != "schnitt")
            m_g.push_back(S + ".zweck: " + q(st.zweck) + m_kann + " (nur „platzEins“, „meisterschaft“, „qualifikation“, „relegation“, „siegerDisqualifiziert“, „schnitt“ oder ein Platzbereich)");
        else if (st.zweck.empty() && (st.platzVon < 1 || st.platzBis < st.platzVon))
            m_g.push_back(S + ".plaetze: Stichrunde ohne Zweck und ohne Platzbereich" + m_kann);
        if (st.zweck == "schnitt")
            pruefeSchnittStichrunde(S);
        if (st.baustein.kennung != "stichrunde-skating@1")
            m_g.push_back(S + ".baustein: " + (st.baustein.kennung.empty() ? std::string("keiner") : st.baustein.kennung) + m_kann
                          + " (nur stichrunde-skating@1)");
        else
            pruefeParameterlos(st.baustein, S, m_kann, m_g);
        const std::string durchSoll = st.zweck == "platzEins" ? "gleichstandPlatzEins" : "";
        if (!st.baustein.durch.empty() && st.baustein.durch != durchSoll)
            m_g.push_back(S + ".durch: " + q(st.baustein.durch) + m_kann + " (zuständig ist "
                          + (durchSoll.empty() ? std::string("niemand gesondert") : q(durchSoll)) + ")");
    }

    // Die Stichrunde am Schnitt rechnet kern/formation nur nach diesen Bausteinen ein.
    void pruefeSchnittStichrunde(const std::string &S)
    {
        const auto amSchnitt = [&](const Phase &p) {
            if (p.auswahl->kennung == kRundenstaerke || p.auswahl->kennung == kAufsteiger)
                return true;
            if (p.auswahl->kennung == kBegegnung) // K.-o.: am Schnitt nie gleich, sonst nächster Eingang
                return true;
            const Wertungsschema *w = m_d.wertung(p.wertung);
            return w && w->auswertung && w->auswertung->kennung == kBuchstaben; // Setzliste
        };
        for (const Phase &p : m_a.phasen)
            if (p.typ == Phasentyp::Auswahl && (!p.auswahl || !amSchnitt(p)))
                m_g.push_back(S + ".zweck: „schnitt“ nach der Auswahl der Phase " + q(p.id) + m_kann + " (nur " + kRundenstaerke + ", " + kAufsteiger + ", " + kBegegnung + " und "
                                + kBuchstaben + ")");
    }

    void pruefeAblaufangaben()
    {
        if (m_a.planung && !m_a.planung->kennung.empty() && !findePlanungsbaustein(m_a.planung->kennung))
            m_g.push_back(m_A + ".planung: Baustein " + m_a.planung->kennung + m_kann);
        if (!m_a.planungsfolgen.empty())
            m_g.push_back(m_A + ".planung: Planungsfolgen (rundentabelle@1)" + m_kann);
        if (!m_a.pflichtschritte.empty())
            m_g.push_back(m_A + ".pflichtschritte: Pflichtschritte (z. B. " + m_a.pflichtschritte.front().id + ")" + m_kann);
        if (m_a.pauseMinuten >= 0 || m_a.pauseNachPflichtschritt >= 0)
            m_g.push_back(m_A + ".pausen: eigene Pausen je Ablauf" + m_kann + " (es gelten regeln.pausen)");
        if (m_a.platzziffern.vorhanden) { // kern/formation, platzziffern
            if (!m_a.platzziffern.abbruch.empty() && m_a.platzziffern.abbruch != "letzterDerRunde")
                m_g.push_back(m_A + ".platzziffern.abbruch: " + q(m_a.platzziffern.abbruch) + m_kann + " (nur „letzterDerRunde“)");
            if (!m_a.platzziffern.dq.empty() && m_a.platzziffern.dq != "letzterDesTurniers")
                m_g.push_back(m_A + ".platzziffern.dq: " + q(m_a.platzziffern.dq) + m_kann + " (nur „letzterDesTurniers“)");
        }
    }

    std::vector<std::pair<std::size_t, const Phase *>> varianten()
    {
        std::vector<std::pair<std::size_t, const Phase *>> l;
        for (std::size_t i = 0; i < m_a.phasen.size(); ++i) {
            std::map<std::string, std::string> erfassungen;
            for (const Phase *v : phasenvarianten(m_a.phasen[i])) {
                l.emplace_back(i, v);
                const Wertungsschema *w = m_d.wertung(v->wertung);
                if (!w)
                    continue;
                if (const auto [it, neu] = erfassungen.emplace(w->erfassung, w->name); !neu)
                    m_g.push_back(m_A + ".phasen[" + std::to_string(i) + "].weitereWertungen: " + q(it->second) + " und " + q(w->name)
                                  + " mit gleicher Erfassung " + q(w->erfassung) + m_kann);
            }
        }
        return l;
    }

    void pruefeVariante(const Phase &p, const std::string &P)
    {
        pruefeAuswahl(p, P);
        pruefeHoffnungUndBegegnung(p, P);
        if (p.finalaufteilung.vorgesehen() && (!p.auswahl || p.auswahl->kennung != kRundenstaerke))
            m_g.push_back(P + ".finalaufteilung: nach dieser Auswahl" + m_kann + " (nur " + kRundenstaerke + ")");
        if (p.hoechstensStarter > 0)
            m_g.push_back(P + ": hoechstensStarter" + m_kann);
        if (p.mindestStarter > 0 && p.typ != Phasentyp::Platzierung)
            m_g.push_back(P + ".mindestStarter: in einer Phase vom Typ " + phasentypName(p.typ) + m_kann + " (nur Platzierung)");
        // Startfolge: gruppen-gelost@1 kennt keine Parameter (Review-Fund 1).
        if (p.startfolge && !p.startfolge->kennung.empty())
            pruefeParameterlos(*p.startfolge, P + ".startfolge", m_kann, m_g);
        if (p.ausgeschiedene)
            pruefeAusgeschiedene(p, P);
        if (p.typ == Phasentyp::Sichtung && !p.bekanntgabe.empty())
            m_g.push_back(P + ".bekanntgabe: " + q(p.bekanntgabe) + " in einer Sichtung" + m_kann);
        else if (!p.bekanntgabe.empty() && p.bekanntgabe != kernverhalten(p.typ).bekanntgabe)
            m_g.push_back(P + ".bekanntgabe: " + q(p.bekanntgabe) + m_kann + " (Phasen vom Typ " + phasentypName(p.typ)
                          + " gibt der Kern " + q(kernverhalten(p.typ).bekanntgabe) + " bekannt)");
        pruefeParallele(p, P);
        if (p.typ == Phasentyp::Sichtung || p.wertung.empty())
            return;
        const Wertungsschema *w = m_d.wertung(p.wertung);
        if (!w)
            return; // Fehler der Prüfung
        if (w->erfassung == "ajsWerte" && w->ajs.regeln.vorhanden)
            pruefeAjsBlock(p, *w, P);
        else if (w->erfassung == "ajsWerte" && m_a.einzelfuehrung)
            pruefeAjsDesEinzels(*w);
        else
            pruefeWertung(p, *w, P);
    }

    void pruefeAuswahl(const Phase &p, const std::string &P)
    {
        if (p.auswahl && !p.auswahl->kennung.empty() && !findeAuswahlbaustein(p.auswahl->kennung))
            m_g.push_back(P + ".auswahl: Baustein " + p.auswahl->kennung + m_kann);
        if (p.kreuzvorgabe.art == "anteil" && p.kreuzvorgabe.rundung.empty())
            m_g.push_back(P + ".kreuzvorgabe.rundung: Anteil ohne Rundung" + m_kann);
        if (p.typ == Phasentyp::Auswahl && p.auswahl && (nachKreuzschnitt(p) || p.auswahl->kennung == kZielzahl)
            && (p.kreuzvorgabe.art.empty() || p.kreuzvorgabe.art == "tabelle"))
            m_g.push_back(P + ".kreuzvorgabe: " + p.auswahl->kennung + " ohne Vorgabe der Art „anteil“, „fest“ oder „stufen“" + m_kann);
    }

    static bool nachKreuzschnitt(const Phase &p)
    {
        return p.auswahl && (p.auswahl->kennung == kKreuzmehrheit || p.auswahl->kennung == kKreuzschnitt || p.auswahl->kennung == kRundenstaerke);
    }

    void pruefeHoffnungUndBegegnung(const Phase &p, const std::string &P)
    {
        // Hoffnungsrunde: Feld und Schnitte rechnet kern/formation nur aus Kreuzen.
        const bool aufsteiger = p.auswahl && p.auswahl->kennung == kAufsteiger;
        if (!p.hoffnungsrunde.empty() && !nachKreuzschnitt(p))
            m_g.push_back(P + ".hoffnungsrunde: nach dieser Auswahl" + m_kann + " (nur " + kKreuzmehrheit + ", " + kKreuzschnitt + " und " + kRundenstaerke + ")");
        if (const Wertungsschema *hw = m_d.wertung(p.wertung); hw && (aufsteiger || !p.hoffnungsrunde.empty()) && hw->erfassung != "kreuze")
            m_g.push_back(P + ".wertung: eine Hoffnungsrunde ohne Kreuze" + m_kann);
        // K.-o.: Paarungen und Auswahl gehören zusammen.
        const bool begegnung = p.auswahl && p.auswahl->kennung == kBegegnung;
        if (begegnung != (p.startfolge && p.startfolge->kennung == kSetzliste))
            m_g.push_back(P + ".startfolge: " + kSetzliste + " und " + kBegegnung + m_kann + " (nur zusammen)");
        if (begegnung && (p.kreuzvorgabe.art != "anteil" || 2 * p.kreuzvorgabe.zaehler != p.kreuzvorgabe.nenner))
            m_g.push_back(P + ".kreuzvorgabe: Begegnungen" + m_kann + " (nur mit dem Anteil 1/2)");
    }

    // Der Kern platziert Ausgeschiedene in Auswahlphasen immer nach dem
    // Rangschlüssel (platz-nach-rangschluessel@1); in Sichtung und
    // Platzierung scheidet niemand aus.
    void pruefeAusgeschiedene(const Phase &p, const std::string &P)
    {
        if (p.typ != Phasentyp::Auswahl)
            m_g.push_back(P + ".ausgeschiedene: in einer Phase vom Typ " + std::string(phasentypName(p.typ)) + m_kann);
        else if (p.ausgeschiedene->kennung != "platz-nach-rangschluessel@1")
            m_g.push_back(P + ".ausgeschiedene: " + (p.ausgeschiedene->kennung.empty() ? std::string("kein Baustein")
                                                                                        : p.ausgeschiedene->kennung)
                          + m_kann + " (nur platz-nach-rangschluessel@1)");
        else
            pruefeParameterlos(*p.ausgeschiedene, P + ".ausgeschiedene", m_kann, m_g);
    }

    // Parallele Phasen: nur Platzierungen (Großes und Kleines Finale).
    void pruefeParallele(const Phase &p, const std::string &P)
    {
        for (std::size_t k = 0; k < p.weiter.size(); ++k) {
            int phasen = 0, plaetze = 0;
            for (const Ziel &z : p.weiter[k].ziele)
                if (const Phase *zp = m_a.phase(z.ziel)) {
                    ++phasen;
                    plaetze += zp->typ == Phasentyp::Platzierung;
                }
            if (phasen > 1 && plaetze != phasen)
                m_g.push_back(P + ".weiter[" + std::to_string(k) + "].ziele: parallele Zielphasen, die nicht alle Platzierungen sind,"
                              + m_kann);
        }
    }

    // Absolute Wertung eines Vortrags (WDSF-Formation): eigener Weg, kern/ajs.
    void pruefeAjsBlock(const Phase &p, const Wertungsschema &w, const std::string &P)
    {
        const std::string W = "wertungen." + w.name;
        if (!p.taenzeImWechsel.empty())
            m_g.push_back(P + ".taenze: mit absoluter Wertung" + m_kann);
        if (!w.auswertung || w.auswertung->kennung != w.ajs.regeln.verfahren)
            m_g.push_back(W + ".auswertung: muss das Verfahren des AJS-Blocks sein (" + w.ajs.regeln.verfahren + ")");
        if (w.einheit != "vortrag" || !w.ajs.regeln.immerZweiWerte)
            m_g.push_back(W + ".einheit: ein eigener AJS-Block" + m_kann + " (nur „vortrag“ mit immerZweiWerte)");
        // Die Notensumme (Team Match) zählt die kleinste Summe, alle anderen die größte Punktzahl.
        if ((w.rang == "niedrigerBesser") != ajsNotensumme(w.ajs.regeln))
            m_g.push_back(W + ".rang: " + q(w.rang) + " mit " + w.ajs.regeln.verfahren + m_kann);
        if (w.jeBegegnung || !w.aggregationUeber.empty() || w.wrGruppen)
            m_g.push_back(W + ": rang, wrGruppen, jeBegegnung oder aggregation neben dem AJS-Block" + m_kann);
        for (const Bausteinbezug &gb : w.gleichstand)
            if (gb.kennung != "geteilt-mittelwert@1")
                m_g.push_back(W + ".gleichstand: " + gb.kennung + m_kann + " (AJS teilt den Platz)");
        if (p.typ != Phasentyp::Platzierung && (!p.auswahl || p.auswahl->kennung != kPunkteschnitt))
            m_g.push_back(P + ".auswahl: AJS-Runden" + m_kann + " (nur mit " + std::string(kPunkteschnitt) + ")");
    }

    // Absolute Wertung des Einzels: Regeln und Geltung stehen in regeln.ajs.
    void pruefeAjsDesEinzels(const Wertungsschema &w)
    {
        const std::string W = "wertungen." + w.name;
        if (!m_regeln.regeln.ajs.vorhanden)
            m_g.push_back(W + ": absolute Wertung ohne regeln.ajs" + m_kann);
        else if (!w.auswertung || w.auswertung->kennung != m_regeln.regeln.ajs.verfahren)
            m_g.push_back(W + ".auswertung: muss das Verfahren aus regeln.ajs sein (" + m_regeln.regeln.ajs.verfahren + ")");
        if (!m_a.wertungswahl || m_a.wertungswahl->kennung != "ajs-geltung@1")
            m_g.push_back(m_A + ".wertungswahl: absolute Wertung ohne ajs-geltung@1" + m_kann);
        if (w.rang == "niedrigerBesser" || w.jeBegegnung || !w.aggregationUeber.empty() || w.wrGruppen
            || !w.gleichstand.empty() || w.ajs.vorhanden)
            m_g.push_back(W + ": rang, wrGruppen, jeBegegnung, aggregation, gleichstand oder ajs neben regeln.ajs" + m_kann);
    }

    void pruefeWertung(const Phase &p, const Wertungsschema &w, const std::string &P)
    {
        const bool platz = p.typ == Phasentyp::Platzierung;
        if (p.auswahl && p.auswahl->kennung == kPunkteschnitt)
            m_g.push_back(P + ".auswahl: " + std::string(kPunkteschnitt) + " ohne absolute Wertung" + m_kann);
        const std::string erfassung = platz ? "plaetze" : "kreuze";
        // Ein Vortrag: majoritaet@1 (Regeln 5–8), sonst skating@1.
        const std::string auswertung = !platz ? kKreuzsumme : w.einheit == "vortrag" ? kMajoritaet : kSkating;
        const std::string W = "wertungen." + w.name;
        if (w.erfassung != erfassung)
            m_g.push_back(W + ".erfassung: " + q(w.erfassung) + " in Phase " + q(p.id) + m_kann + " (Typ "
                          + phasentypName(p.typ) + " legt Runden mit " + q(erfassung) + " an)");
        else if (!w.auswertung || w.auswertung->kennung != auswertung)
            m_g.push_back(W + ".auswertung: " + (w.auswertung ? w.auswertung->kennung : std::string("keine")) + " in Phase "
                          + q(p.id) + m_kann + " (Runden mit " + q(erfassung) + " rechnen mit " + auswertung + ")");
        if (!w.einheit.empty() && w.einheit != "tanz" && w.einheit != "vortrag")
            m_g.push_back(W + ".einheit: " + q(w.einheit) + m_kann + " (nur „tanz“ und „vortrag“)");
        if (w.wrGruppen && (w.wrGruppen->losung != "jeRunde" || !w.wrGruppen->gleichGross || w.wrGruppen->namen.size() < 2))
            m_g.push_back(W + ".wrGruppen: WR-Gruppen" + m_kann + " (nur mindestens zwei gleich große, gelost „jeRunde“)");
        if (!w.aggregationUeber.empty())
            m_g.push_back(W + ".aggregation" + m_kann);
        pruefeKernverhalten(p, w, auswertung);
        if (w.jeBegegnung)
            m_g.push_back(W + ".jeBegegnung: Wertung je Begegnung" + m_kann);
        for (std::size_t i = 0; i < w.gleichstand.size(); ++i)
            pruefeGleichstand(p, w, i);
    }

    // Gelesen, aber nicht ausgeführt (Review-Fund 1): muss zum Kern passen.
    void pruefeKernverhalten(const Phase &p, const Wertungsschema &w, const std::string &auswertung)
    {
        const bool platz = p.typ == Phasentyp::Platzierung;
        const std::string W = "wertungen." + w.name;
        const Kernverhalten k = kernverhalten(p.typ);
        if (!w.rang.empty() && w.rang != k.rang)
            m_g.push_back(W + ".rang: " + q(w.rang) + " in Phase " + q(p.id) + m_kann + " (" + auswertung + " wertet "
                          + q(k.rang) + ")");
        // Offene Platzwertung eines Vortrags (Formation, G I 17.2): die Wertungsrichter
        // zeigen Karten, das Programm muss dafür nichts anders machen als bei „wahl“.
        const bool offenGezeigt = platz && w.einheit == "vortrag" && w.bekanntgabe == "offen";
        if (!w.bekanntgabe.empty() && p.bekanntgabe.empty() && w.bekanntgabe != k.bekanntgabe && !offenGezeigt)
            m_g.push_back(W + ".bekanntgabe: " + q(w.bekanntgabe) + " in Phase " + q(p.id) + m_kann + " (Phasen vom Typ "
                          + phasentypName(p.typ) + " gibt der Kern " + q(k.bekanntgabe) + " bekannt)");
        std::vector<std::string> ist = w.sonderfaelle, soll = k.sonderfaelle;
        std::sort(ist.begin(), ist.end());
        ist.erase(std::unique(ist.begin(), ist.end()), ist.end());
        std::sort(soll.begin(), soll.end());
        // Vorträge ohne Lift-Regel (Solo-Formation, G II 58.4): nur Ausfälle.
        const bool ohneLift = platz && w.einheit == "vortrag" && ist == std::vector<std::string>{"ausfall"};
        if (ist != soll && !ohneLift)
            m_g.push_back(W + ".sonderfaelle: " + namen(ist) + " in Phase " + q(p.id) + m_kann + " (der Kern erfasst dort "
                          + namen(soll) + ")");
    }

    void pruefeGleichstand(const Phase &p, const Wertungsschema &w, std::size_t i)
    {
        const Kernverhalten k = kernverhalten(p.typ);
        const Bausteinbezug &gb = w.gleichstand[i];
        const std::string G = "wertungen." + w.name + ".gleichstand[" + std::to_string(i) + "]";
        if (gb.kennung == kUntereWr && p.typ == Phasentyp::Platzierung && w.einheit == "vortrag" && w.wrGruppen && i == 0)
            pruefeParameterlos(gb, G, m_kann, m_g);
        else if (std::find(k.gleichstand.begin(), k.gleichstand.end(), gb.kennung) == k.gleichstand.end())
            m_g.push_back(G + ": " + (gb.kennung.empty() ? std::string("offener Wert") : gb.kennung) + " in Phase "
                          + q(p.id) + m_kann + " (der Kern löst den Gleichstand dort mit " + namen(k.gleichstand) + ")");
        else
            pruefeParameterlos(gb, G, m_kann, m_g);
    }

    const Ablaufdaten &m_d;
    const Ablaufdefinition &m_a;
    const Regelwerk &m_regeln;
    const std::string m_A;
    const std::string m_kann = " kann die Engine in diesem Programmstand nicht ausführen";
    std::vector<std::string> m_g;
};

} // namespace

std::vector<std::string> nichtAusfuehrbar(const Ablaufdaten &d, const Ablaufdefinition &a, const Regelwerk &regeln)
{
    return Ausfuehrbarkeit(d, a, regeln).gruende();
}

// Ablauf der Art für das Turnier. Hat es schon Runden, bleibt es bei dem Ablauf, nach dem die erste angelegt ist: Ein
// Diamond-Turnier von vor Revision 18 geht nach dem Ablauf des Einzels weiter, und ein begonnenes wechselt auch dann
// nicht, wenn jemand nachträglich Turnierform oder Startgruppe ändert.
static std::string ablaufWieBegonnen(const Turnier &t, const Artablauf &art, const Ablaufdaten &d)
{
    if (t.runden.empty() || art.ablaufJeStartgruppe.empty())
        return art.ablaufFuer(t.turnierform, t.startgruppe);
    const std::string sonst = art.ablaufFuer(t.turnierform), &phase = t.runden.front().phase;
    const Ablaufdefinition *a = d.ablaufdefinition(sonst);
    if (phase.empty() || (a && a->phase(phase)))
        return sonst;
    for (const Gruppenablauf &g : art.ablaufJeStartgruppe)
        if (const Ablaufdefinition *x = d.ablaufdefinition(g.ablauf); x && x->phase(phase))
            return g.ablauf;
    return sonst;
}

namespace {

const Artablauf *artDesTurniers(const Turnier &t, const Ablaufdaten &d)
{
    if (!t.wettbewerbsart.empty())
        return d.art(t.wettbewerbsart);
    if (d.arten.size() == 1)
        return &d.arten.front(); // die einzige Art der Datei
    // Leerer Artname (Altdatei, Import ohne Art): Vorgabeart „Einzel“, falls
    // die Datei sie führt (Bedeutung eines Turniers ohne Art seit jeher);
    // sonst kein Raten (Schritt 8, Kleinfund 5d).
    return d.art(kArtOhneAngabe);
}

// Datei mit impliziter Art „Einzel“: Arten, die sie nicht führt,
// laufen wie unter Schema 1 (Bedeutung bestehender Veranstaltungen).
bool laeuftWieEinzel(Ablaufbezug &b, const Ablaufdaten &d)
{
    const Artablauf *e = d.art(kArtOhneAngabe);
    if (!e)
        return false;
    const Ablaufdefinition *a = d.ablaufdefinition(e->ablauf);
    if (!e->implizit && !(a && a->einzelfuehrung))
        return false;
    b.implizit = true;
    b.ablauf = a;
    return true;
}

// Setzt Art und Ablauf nach der Regeldatei; der Name des Ablaufs, leer = steht schon fest (Ablauf oder Sperrgrund).
std::string waehleAblauf(Ablaufbezug &b, const Turnier &t, const Regelwerk &regeln)
{
    const Ablaufdaten &d = *b.daten;
    b.art = artDesTurniers(t, d);
    if (!b.art && t.wettbewerbsart.empty()) {
        b.sperrgruende.push_back(
            satz("Das Turnier nennt keine Wettbewerbsart, und das Regelwerk hat %1 Arten, aber keine Art %2",
                 d.arten.size(), q(kArtOhneAngabe)));
        return {};
    }
    // Laufende Turniere gehen weiter wie begonnen.
    const bool nurGefuehrte = regeln.regeln.schalter.nurGefuehrteArten && t.runden.empty();
    if (nurGefuehrte && b.art && !t.turnierart.empty()) {
        const Wettbewerbsart *w = regeln.wettbewerbsart(b.art->art);
        if (w && !w->turnierarten.empty() && !w->turnierart(t.turnierart))
            b.sperrgruende.push_back(satz("Wettbewerbsart %1 führt im Regelwerk die Turnierart %2 nicht", q(b.art->art), q(t.turnierart)));
    }
    if (!b.art && !nurGefuehrte && laeuftWieEinzel(b, d))
        return {};
    if (!b.art) {
        b.sperrgruende.push_back(satz("Wettbewerbsart %1 hat im Regelwerk keinen Ablauf", q(t.wettbewerbsart)));
        return {};
    }
    const std::string name = ablaufWieBegonnen(t, *b.art, d);
    if (name.empty())
        b.sperrgruende.push_back(
            satz("Wettbewerbsart %1: kein Ablauf für die Turnierform %2", q(b.art->art), q(t.turnierform)));
    return name;
}

} // namespace

Ablaufbezug ablaufDesTurniers(const Turnier &t, const Regelwerk &regeln, bool pruefen)
{
    Ablaufbezug b;
    bool geprueft = true;
    if (regeln.ablaeufe.ablaeufe.empty()) {
        // Ohne Ablaufdaten (im Code gebautes Regelwerk, Platzhalter): wie Schema 1.
        b.daten = std::make_shared<const Ablaufdaten>(impliziteAblaufdaten(regeln));
        geprueft = false;
    } else {
        b.daten = std::shared_ptr<const Ablaufdaten>(&regeln.ablaeufe, [](const Ablaufdaten *) {});
    }
    const Ablaufdaten &d = *b.daten;
    b.implizit = d.implizit;
    std::string name = "einzel";
    if (d.implizit)
        b.art = d.art(t.wettbewerbsart);
    else if (name = waehleAblauf(b, t, regeln); name.empty())
        return b;
    b.ablauf = d.ablaufdefinition(name);
    if (!b.ablauf) {
        b.sperrgruende.push_back(satz("Ablauf %1 gibt es im Regelwerk nicht", q(name)));
        return b;
    }
    b.implizit = b.implizit || b.ablauf->implizit || b.ablauf->einzelfuehrung;
    if (b.art && b.art->offen)
        b.sperrgruende.push_back(satz("Wettbewerbsart %1: status offen", q(b.art->art)));
    if (geprueft && !b.ablauf->startbar) {
        if (b.ablauf->sperrgruende.empty())
            b.sperrgruende.push_back(satz("Ablauf %1 ist nicht geprüft oder nicht startbar", q(name)));
        for (const auto &s : b.ablauf->sperrgruende)
            b.sperrgruende.push_back(s);
    }
    // Schema 1 (implizit): immer ausführbar, nur gekapselte Bausteine.
    if (!d.implizit && !b.ablauf->implizit && pruefen)
        for (const auto &s : nichtAusfuehrbar(d, *b.ablauf, regeln))
            b.sperrgruende.push_back(s);
    return b;
}

std::string ablaufsperre(const Turnier &t, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (b.ausfuehrbar())
        return {};
    std::string s = b.ablauf ? satz("Ablauf %1 nach %2 kann nicht beginnen (für dieses Regelwerk noch nicht umgesetzt): ",
                                    q(b.ablauf->name), (regeln.anzeigename.empty() ? regeln.fassung : regeln.anzeigename))
                             : satz("Das Turnier hat keinen ausführbaren Ablauf: ");
    for (std::size_t i = 0; i < b.sperrgruende.size(); ++i)
        s += (i ? "; " : "") + b.sperrgruende[i];
    return s + ".";
}

namespace {
Starterbezeichnung bezeichnungDerArt(const Turnier &t, const Regelwerk &regeln)
{
    Starterbezeichnung s;
    // Die Fassungen 2026 kennen die Wettbewerbsart nicht; Paare sind es trotzdem nicht.
    if (t.wettbewerbsart == "Formation" || t.wettbewerbsart == "Solo-Formation" || t.wettbewerbsart == "FormationJMC") {
        s.einzahl = s.einzahlEnglisch = "Formation";
        s.mehrzahl = "Formationen";
        s.mehrzahlEnglisch = "Formations";
    }
    if (regeln.ablaeufe.ablaeufe.empty() || regeln.ablaeufe.implizit)
        return s;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (!b.art || b.art->bezeichnungStarter.empty())
        return s;
    if (const Wettbewerbsart *w = regeln.wettbewerbsart(b.art->art))
        s.fundstellenErsatz = w->fundstellenErsatz;
    s.einzahl = b.art->bezeichnungStarter;
    s.mehrzahl = b.art->bezeichnungStarterMehrzahl.empty() ? b.art->bezeichnungStarter : b.art->bezeichnungStarterMehrzahl;
    s.einzahlEnglisch = b.art->bezeichnungStarterEnglisch;
    s.mehrzahlEnglisch = b.art->bezeichnungStarterMehrzahlEnglisch.empty() ? b.art->bezeichnungStarterEnglisch
                                                                        : b.art->bezeichnungStarterMehrzahlEnglisch;
    return s;
}
} // namespace

Starterbezeichnung starterbezeichnung(const Turnier &t, const Regelwerk &regeln)
{
    Starterbezeichnung s = bezeichnungDerArt(t, regeln);
    s.taf = verbandDesTurniers(t) == Verband::TAF;
    if (s.taf && s.einzahl == "Paar" && s.einzahlEnglisch.empty()) { // sonst stünde englisch „Paar“ da
        s.einzahlEnglisch = "couple";
        s.mehrzahlEnglisch = "couples";
    }
    return s;
}

std::string ohneTso(const std::string &text)
{
    static const std::regex ganz(R"( ?\((?:nach |under |per )?(?:TSO\b|[A-L] (?:I+V? )?\d+(?:\.\d+)*)[^()%]*\))");
    static const std::regex ende(R"(,? (?:nach )?TSO [^()%]*\))");
    std::string s = text;
    if (s.find('(') != std::string::npos) {
        s = std::regex_replace(s, ganz, "");
        s = std::regex_replace(s, ende, ")");
    }
    static const std::vector<std::pair<std::string, std::string>> saetze{
        {" ()", ""}, // Fundstelle, die die Regeldatei nicht nennt
        {"Nach TSO: weiter", "Weiter"},
        {"von TSO F I 6.5.4.4 nicht geregelt", "nicht geregelt"},
        {"in dieser Lage von TSO F I 6.5.4.4 nicht geregelt", "in dieser Lage nicht geregelt"},
        {"als nach TSO F I 6.5.4.3 nötig", "als nötig"},
        {"die TSO regelt", "das Regelwerk regelt"},
        {"Die TSO regelt", "Das Regelwerk regelt"},
        {"nicht nach TSO", "nicht nach Regelwerk"},
        {"the TSO does", "the rules do"},
        {"The TSO does", "The rules do"},
        {"von Turnierleiter und Beisitzer", "vom Supervisor"},
        {"Turnierleiter und Beisitzer", "Supervisor"},
        {"Turnierleiter", "Supervisor"},
        {"Tournament Director", "Supervisor"},
        {"tournament director", "supervisor"}};
    for (const auto &[von, nach] : saetze)
        for (std::size_t i = 0; (i = s.find(von, i)) != std::string::npos; i += nach.size()) {
            // „Turnierleiterlizenz“ bleibt ein Wort des DTV.
            const std::size_t danach = i + von.size();
            const std::string rest = s.substr(danach, 2);
            if (von == "Turnierleiter" && !rest.empty() && std::isalpha(static_cast<unsigned char>(rest[0]))
                && !(rest[0] == 's' && (rest.size() < 2 || !std::isalpha(static_cast<unsigned char>(rest[1])))))
                continue;
            s.replace(i, von.size(), nach);
        }
    return s;
}

namespace {

// Wortzeichen für die Ersetzung: ASCII-Buchstaben, Ziffern und alle Bytes von
// UTF-8-Folgen (Umlaute gehören zum Wort).
bool wortzeichen(unsigned char c) { return std::isalnum(c) || c >= 0x80; }

std::string grossAnfang(std::string s)
{
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z')
        s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

} // namespace

std::string mitFundstellen(const std::string &text, const std::vector<std::pair<std::string, std::string>> &ersatz)
{
    if (ersatz.empty())
        return text;
    std::string aus;
    aus.reserve(text.size() + 8);
    for (std::size_t i = 0; i < text.size();) {
        const auto it = std::find_if(ersatz.begin(), ersatz.end(),
                                     [&](const auto &e) { return text.compare(i, e.first.size(), e.first) == 0; });
        if (it == ersatz.end()) {
            aus += text[i++];
        } else {
            aus += it->second;
            i += it->first.size();
        }
    }
    return aus;
}

std::string mitStarterbezeichnung(const std::string &roh, const Starterbezeichnung &b, bool englisch)
{
    if (b.standard())
        return roh;
    const std::string text = b.taf ? ohneTso(mitFundstellen(roh, b.fundstellenErsatz)) : mitFundstellen(roh, b.fundstellenErsatz);
    if (!b.eigeneWoerter()) // nur der Verband ist anders, es bleiben „Paare“
        return text;
    // Ersetzungen je ganzem Wort; längere Formen zuerst nicht nötig, da das Wort
    // vollständig verglichen wird.
    std::vector<std::pair<std::string, std::string>> tabelle = {
        {"Paare", b.mehrzahl}, {"Paaren", b.mehrzahl}};
    if (!b.nurMehrzahl)
        tabelle.insert(tabelle.end(), {{"Paar", b.einzahl}, {"Paares", b.einzahl}});
    if (englisch) {
        const std::string e = b.einzahlEnglisch.empty() ? b.einzahl : b.einzahlEnglisch;
        const std::string m = b.mehrzahlEnglisch.empty() ? b.mehrzahl : b.mehrzahlEnglisch;
        tabelle.insert(tabelle.end(), {{"couples", m}, {"Couples", grossAnfang(m)}});
        if (!b.nurMehrzahl)
            tabelle.insert(tabelle.end(), {{"couple", e}, {"Couple", grossAnfang(e)}});
    }
    std::string aus;
    aus.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (!wortzeichen(static_cast<unsigned char>(text[i]))) {
            aus += text[i++];
            continue;
        }
        std::size_t j = i;
        while (j < text.size() && wortzeichen(static_cast<unsigned char>(text[j])))
            ++j;
        const std::string wort = text.substr(i, j - i);
        bool ersetzt = false;
        for (const auto &[von, nach] : tabelle)
            if (wort == von) {
                aus += nach;
                ersetzt = true;
                break;
            }
        if (!ersetzt)
            aus += wort;
        i = j;
    }
    return aus;
}

std::string phaseImAblauf(const Turnier &t, int ri, const Ablaufbezug &b)
{
    std::string p = phaseDerRunde(t, ri);
    if (b.implizit && b.ablauf && !b.ablauf->phase(p) && p == "hoffnungsrunde")
        return "zwischenrunde";
    return p;
}

const Phase &phaseMitWertung(const Phase &p, const Ablaufdaten &d, const Runde &r)
{
    const std::string erfassung = erfassungsart(r) == Erfassungsart::AjsWerte ? "ajsWerte"
                                  : p.typ == Phasentyp::Platzierung           ? "plaetze"
                                                                              : "kreuze";
    if (!p.alternativen.empty())
        for (const Phase *v : phasenvarianten(p))
            if (const Wertungsschema *w = d.wertung(v->wertung); w && w->erfassung == erfassung)
                return *v;
    return p;
}

namespace {

// Phase der Runde. Der implizite Ablauf kennt den General Look nicht: er zählt als Auswahl.
const Phase *phaseDerRundeIn(const Turnier &t, int ri, const Ablaufbezug &b)
{
    if (!b.ablauf || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return nullptr;
    if (const Phase *p = b.ablauf->phase(phaseImAblauf(t, ri, b)))
        return p;
    if (b.implizit)
        for (const Phase &p : b.ablauf->phasen)
            if ((p.typ == Phasentyp::Platzierung) == istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]))
                return &p;
    return nullptr;
}

} // namespace

std::vector<Wertungsangebot> zulaessigeWertungen(const Turnier &t, int ri, const Regelwerk &regeln)
{
    std::vector<Wertungsangebot> l;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = phaseDerRundeIn(t, ri, b);
    if (!p)
        return l;
    for (const Phase *v : phasenvarianten(*p))
        if (const Wertungsschema *w = b.daten->wertung(v->wertung);
            w && (w->erfassung != "ajsWerte" || ajsRegelnFuer(regeln, t, ri).vorhanden))
            l.push_back({w->name, w->erfassung, w->auswertung ? w->auswertung->kennung : std::string()});
    return l;
}

std::string wertungDerRunde(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = phaseDerRundeIn(t, ri, b);
    return p ? phaseMitWertung(*p, *b.daten, t.runden[static_cast<std::size_t>(ri)]).wertung : std::string();
}

bool stelleRundeAufWertungUm(Turnier &t, int ri, const std::string &wertung, const Regelwerk &regeln, std::string *fehler)
{
    const auto l = zulaessigeWertungen(t, ri, regeln);
    const auto w = std::find_if(l.begin(), l.end(), [&](const Wertungsangebot &x) { return x.name == wertung; });
    if (w == l.end()) {
        if (fehler)
            *fehler = satz("Die Wertung %1 ist für diese Runde nicht zugelassen.", q(wertung));
        return false;
    }
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const bool ajs = w->erfassung == "ajsWerte";
    if (istAjsRunde(r) == ajs)
        return true; // je Phase hat jede Wertung eine andere Erfassung
    if (!(ajs ? stelleRundeAufAjsUm(t, ri, regeln, fehler) : stelleRundeAufKreuzeUm(t, ri, fehler, true)))
        return false;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (b.implizit)
        return true;
    setzeRundenangaben(r, t, regeln, wertung);
    if (const Phase *p = b.ablauf->phase(r.phase); p && p->typ == Phasentyp::Auswahl && !ajs) {
        const int teiler = verlangteStarter(t, ri - 1);
        const int n = static_cast<int>(r.startnummern.size());
        const int k = kreuzvorgabeDerPhase(phaseMitWertung(*p, *b.daten, r), n, t.turnierform, teiler);
        r.zuQualifizieren = k > 0 ? k : std::max(1, n / 2);
    }
    normalisiere(t);
    halteSchnappschussFest(t, ri, regeln);
    return true;
}

Engineschritt ersterSchritt(const Turnier &t, const Regelwerk &regeln, const Einstiegsangaben &e)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar())
        return fehler(ablaufsperre(t, regeln));
    Graphlage lage;
    lage.starter = e.paare - e.gesetzte;
    lage.turnierform = t.turnierform;
    lage.option = e.option;
    if (b.ablauf->planung && !b.ablauf->planung->kennung.empty()) {
        const Planungsbaustein *p = findePlanungsbaustein(b.ablauf->planung->kennung);
        if (!p || !p->einstieg)
            return fehler(satz("Baustein %1 kann die Engine nicht ausführen", b.ablauf->planung->kennung));
        Einstiegslage el;
        el.turnier = &t;
        el.regeln = &regeln;
        el.paare = e.paare;
        el.gesetzte = e.gesetzte;
        el.manuell = e.manuell;
        el.bezug = &*b.ablauf->planung;
        lage.ausgang = p->einstieg(el);
        // Kein Ausgang der Planung (z. B. kein WDSF-Rundenplan für diese Zahl):
        // Fehler statt still dem „sonst“-Zweig zu folgen (Review-Fund 4).
        if (lage.ausgang.empty())
            return fehler(satz("Die Planung %1 sieht für %2 Paare keinen Einstieg vor (Ablauf %3)", b.ablauf->planung->kennung,
                               e.paare, q(b.ablauf->name)));
    }
    return ersterSchritt(*b.ablauf, lage);
}

static bool fuehrtInAuswahl(const Ablaufdefinition &a, const Phase &p)
{
    for (const Uebergang &u : p.weiter)
        for (const Ziel &z : u.ziele)
            if (const Phase *x = a.phase(z.ziel); x && x->typ == Phasentyp::Auswahl)
                return true;
    return false;
}

namespace {

// Wie oft jede Phase bis zur Runde `bis` getanzt wurde.
void zaehleGetanzte(Graphlage &lage, const Turnier &t, int bis, const Ablaufbezug &b)
{
    for (int i = 0; i <= bis; ++i) {
        const std::string p = phaseImAblauf(t, i, b);
        const auto da = std::find_if(lage.getanzt.begin(), lage.getanzt.end(), [&](const auto &x) { return x.first == p; });
        if (da == lage.getanzt.end())
            lage.getanzt.push_back({p, 1});
        else
            ++da->second;
    }
}

// Altdaten im impliziten Ablauf: ein General Look (der implizite Ablauf
// hat seit Review-Fund 4 keine Sichtungsphase, weil der Kern keinen
// General Look als erste Runde anlegt) führt in die Endrunde mit allen Paaren.
Engineschritt schrittNachGeneralLook(const Ablaufdefinition &abl, const std::string &phase, const Phase &endrunde, const Graphlage &lage)
{
    Phase sichtung;
    sichtung.id = phase;
    sichtung.typ = Phasentyp::Sichtung;
    Uebergang u;
    u.wenn.sonst = true;
    Ziel z;
    z.ziel = endrunde.id;
    z.feld = "alle";
    u.ziele.push_back(z);
    sichtung.weiter.push_back(u);
    Ablaufdefinition kopie = abl;
    kopie.phasen.push_back(sichtung);
    return naechsterSchritt(kopie, phase, lage);
}

// Der Ablauf sieht keine Zwischenrunde mehr vor, die Turnierleitung verlangt aber eine (Sackgasse nach Gleichstand,
// kreuzschnitte): Die Phase wird wiederholt.
Engineschritt wiederholePhase(const Ablaufdefinition &abl, const std::string &phase, const Graphlage &lage)
{
    Ablaufdefinition kopie = abl;
    for (Phase &x : kopie.phasen)
        if (x.id == phase) {
            Uebergang u;
            u.wenn.sonst = true;
            u.ziele.push_back({phase, "gewaehlte", {}, {}, false});
            u.uebrige = x.weiter.empty() ? std::nullopt : x.weiter.back().uebrige;
            x.weiter = {u};
            x.hoechstens = 0;
        }
    return naechsterSchritt(kopie, phase, lage);
}

// Auswahl der Phase `ph`; ihr Ergebnis steht danach auch in der Lage.
Auswahl waehleAus(Graphlage &lage, const Turnier &t, const Regelwerk &regeln, const Schrittanfrage &a, const Phase &ph)
{
    if (ph.typ == Phasentyp::Platzierung || !ph.auswahl || ph.auswahl->kennung.empty())
        return {};
    Auswahl w;
    const Auswahlbaustein *ab = findeAuswahlbaustein(ph.auswahl->kennung);
    if (!ab || !ab->waehle) {
        w.fehler = satz("Baustein %1 kann die Engine nicht ausführen", ph.auswahl->kennung);
        return w;
    }
    Auswahllage al;
    al.turnier = &t;
    al.regeln = &regeln;
    al.runde = a.runde;
    al.paare = a.paare;
    al.phase = &ph;
    al.bezug = &*ph.auswahl;
    w = ab->waehle(al);
    if (!w.fehler.empty())
        return w;
    lage.ausgang = w.ausgang;
    if (!w.gewaehlte.empty() || !w.uebrige.empty()) {
        lage.gewaehlt = static_cast<int>(w.gewaehlte.size());
        lage.uebrige = static_cast<int>(w.uebrige.size());
    }
    return w;
}

// Starter der Zielphasen und damit deren Plätze.
void verteileFelder(Engineschritt &s, const Auswahl &w, const Runde &r)
{
    std::vector<int> g;
    for (Schrittziel &z : s.ziele) {
        if (z.feld == "gewaehlte")
            z.starter = w.gewaehlte;
        else if (z.feld == "uebrige")
            z.starter = w.uebrige;
        else
            z.starter = r.startnummern;
        g.push_back(z.starter.empty() ? -1 : static_cast<int>(z.starter.size()));
    }
    setzePlatzbereiche(s, g);
}

} // namespace

Engineschritt naechsterSchritt(const Turnier &t, const Regelwerk &regeln, const Schrittanfrage &a)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln);
    if (!b.ausfuehrbar())
        return fehler(ablaufsperre(t, regeln));
    if (a.runde < 0 || a.runde >= static_cast<int>(t.runden.size()))
        return fehler(satz("Keine Runde gewählt."));
    const Runde &r = t.runden[static_cast<std::size_t>(a.runde)];
    const std::string phase = phaseImAblauf(t, a.runde, b);
    Graphlage lage;
    lage.starter = gestarteteDerRunde(r);
    lage.turnierform = t.turnierform;
    lage.option = a.option;
    lage.wunsch = a.wunsch;
    zaehleGetanzte(lage, t, a.runde, b);
    const Ablaufdefinition &abl = *b.ablauf;
    Auswahl w;
    Engineschritt s;
    if (const Phase *ph = abl.phase(phase)) {
        const Phase &gewertet = phaseMitWertung(*ph, *b.daten, r); // Auswahl der gewählten Wertung
        lage.wertung = gewertet.wertung;
        w = waehleAus(lage, t, regeln, a, gewertet);
        if (!w.fehler.empty())
            return fehler(w.fehler);
        const bool wiederholbar = gewertet.auswahl && (gewertet.auswahl->kennung == kKreuzschnitt || gewertet.auswahl->kennung == kZielzahl);
        s = wiederholbar && w.ausgang == "zwischenrunde" && !fuehrtInAuswahl(abl, gewertet) ? wiederholePhase(abl, phase, lage)
                                                                                         : naechsterSchritt(abl, phase, lage);
    } else {
        const auto ende = std::find_if(abl.phasen.begin(), abl.phasen.end(), [](const Phase &x) { return x.typ == Phasentyp::Platzierung && x.plaetzeAb == 1; });
        if (!b.implizit || phase != "sichtung" || ende == abl.phasen.end())
            return fehler(satz("Runde %1 hat die Phase %2, die der Ablauf %3 nicht kennt", a.runde + 1, q(phase), q(abl.name)));
        s = schrittNachGeneralLook(abl, phase, *ende, lage);
    }
    if (s.art == Schrittart::Phase)
        verteileFelder(s, w, r);
    return s;
}

Engineschritt naechsterSchritt(const Turnier &t, const Regelwerk &regeln)
{
    Schrittanfrage a;
    a.runde = static_cast<int>(t.runden.size()) - 1;
    if (a.runde >= 0)
        a.paare = t.runden.back().schnitt;
    return naechsterSchritt(t, regeln, a);
}

void setzePhase(Runde &r, const Schrittziel &z, int ausRunde)
{
    r.phase = z.phase;
    r.phasentyp = z.typ;
    r.plaetze = z.plaetze;
    r.feldAus = {};
    if (ausRunde >= 0) {
        r.feldAus.runde = ausRunde;
        r.feldAus.liste = z.feld == "uebrige" ? Feldliste::Uebrige : Feldliste::Gewaehlte;
    }
}

std::vector<std::string> taenzeDerPhase(const Turnier &t, const Phase &p, int wiederholung)
{
    if (p.taenzeImWechsel.empty())
        return {};
    std::vector<std::string> l = p.taenzeImWechsel[static_cast<std::size_t>(std::max(0, wiederholung)) % p.taenzeImWechsel.size()];
    std::erase_if(l, [&](const std::string &x) { return std::find(t.taenze.begin(), t.taenze.end(), x) == t.taenze.end(); });
    return l == t.taenze ? std::vector<std::string>{} : l;
}

std::vector<std::string> taenzeImAblauf(const Turnier &t, int ri, const std::string &phase, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = b.ablauf && !b.implizit ? b.ablauf->phase(phase) : nullptr;
    if (!p || p->taenzeImWechsel.empty())
        return {};
    int schon = 0;
    for (int i = 0; i < ri && i < static_cast<int>(t.runden.size()); ++i)
        schon += phaseDerRunde(t, i) == phase;
    return taenzeDerPhase(t, *p, schon);
}

namespace {
const Phase *phaseVon(const Turnier &t, const Runde &r, const Ablaufbezug &b)
{
    const auto i = std::find_if(t.runden.begin(), t.runden.end(), [&](const Runde &x) { return &x == &r; });
    return b.ablauf && !b.implizit && i != t.runden.end() ? b.ablauf->phase(phaseDerRunde(t, static_cast<int>(i - t.runden.begin()))) : nullptr;
}
}

std::vector<Wertungskriterium> wertungskriterien(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = phaseVon(t, r, b);
    const Wertungsschema *w = p ? b.daten->wertung(p->wertung) : nullptr;
    return w ? w->kriterien : std::vector<Wertungskriterium>{};
}

namespace {

std::string minuten(int x) { return std::to_string(x / 60) + ":" + (x % 60 < 10 ? "0" : "") + std::to_string(x % 60); }

std::string tanzdauer(const Phase *p)
{
    if (!p || p->tanzdauerBis == 0)
        return {};
    if (p->tanzdauerVon == 0)
        return satz("bis %1", minuten(p->tanzdauerBis));
    return minuten(p->tanzdauerVon) + (p->tanzdauerBis > p->tanzdauerVon ? "–" + minuten(p->tanzdauerBis) : "");
}

std::string durchgangsangabe(const Phase::Durchgang &x)
{
    std::string eins = x.starter == 0   ? satz("%1 %2 min alle zusammen", x.name, minuten(x.dauer))
                       : x.starter == 1 ? satz("%1 %2 min einzeln", x.name, minuten(x.dauer))
                                        : satz("%1 %2 min in Gruppen bis %3", x.name, minuten(x.dauer), x.starter);
    std::string mit;
    for (const std::string &tanz : x.taenze)
        mit += (mit.empty() ? " (" : ", ") + tanz;
    eins += mit.empty() ? "" : mit + ")";
    return x.kann ? satz("auf Wunsch %1", eins) : eins;
}

// Tänze der Runde, wo das Regelwerk sie nennt, mit Tempo.
std::string taenzeMitTempo(const Turnier &t, const Runde &r, const Turnierart *a, bool &tempo)
{
    std::string s;
    for (const std::string &tanz : effektiveTaenze(t, r)) {
        s += (s.empty() ? "" : ", ") + tanz;
        for (const Musiktempo &x : a ? a->tempo : std::vector<Musiktempo>{})
            if (x.tanz == tanz) {
                s += " " + std::to_string(x.von) + "–" + std::to_string(x.bis);
                tempo = true;
            }
    }
    return tempo ? satz("%1 Schläge/min", s) : s;
}

} // namespace

std::string musikangabe(const Turnier &t, const Runde &r, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = phaseVon(t, r, b);
    const Wettbewerbsart *w = regeln.wettbewerbsart(t.wettbewerbsart);
    bool tempo = false;
    const std::string s = taenzeMitTempo(t, r, w ? w->turnierart(t.turnierart) : nullptr, tempo);
    const std::string dauer = tanzdauer(p);
    if (p && !p->durchgaenge.empty()) {
        std::string d;
        for (const Phase::Durchgang &x : p->durchgaenge)
            d += (d.empty() ? "" : "; ") + durchgangsangabe(x);
        const bool fest = std::any_of(p->durchgaenge.begin(), p->durchgaenge.end(), [](const Phase::Durchgang &x) { return !x.kann; });
        if (!fest && p->tanzdauerBis > 0)
            return satz("%1, je %2 min; %3", s, dauer, d);
        return s + ": " + d;
    }
    if (p && p->tanzdauerBis > 0)
        return satz("%1, je %2 min", s, dauer);
    return tempo ? s : std::string();
}

int mindestStarter(const Phase &p) { return p.mindestStarter > 0 ? p.mindestStarter : 2; }

void setzeRundenangaben(Runde &r, const Turnier &t, const Regelwerk &regeln, const std::string &wertung)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    const Phase *p = b.ablauf && !b.implizit ? b.ablauf->phase(r.phase) : nullptr;
    r.solotaenze.clear();
    if (!p) {
        // Ein Vortrag wird immer allein getanzt, auch wenn das Regelwerk die Art nicht führt
        // und die Runde nach dem Ablauf für Paare läuft: Startfolge statt Gruppen.
        r.einzelvortrag = istVortragswettbewerb(t);
        belegeSolofinaleVor(t, r, regeln);
        return;
    }
    r.bezeichnung = p->name;
    r.folgeNachNummer = p->startfolge && p->startfolge->kennung == kFolgeAufAb;
    r.einzelvortrag = r.folgeNachNummer || (p->startfolge && p->startfolge->kennung == kFolgeJeRunde);
    r.begegnungen = p->startfolge && p->startfolge->kennung == kSetzliste;
    r.gebiete.clear();
    r.auswertung.clear();
    r.wrGruppen.clear();
    r.gleichstandGruppe.clear();
    const Wertungsschema *w = b.daten->wertung(wertung.empty() ? p->wertung : wertung);
    if (!w)
        return;
    if (p->typ == Phasentyp::Platzierung && w->erfassung != "ajsWerte" && w->auswertung && w->auswertung->kennung != kSkating)
        r.auswertung = w->auswertung->kennung;
    if (!w->wrGruppen)
        r.gebiete = w->gebiete;
    if (w->wrGruppen)
        for (std::size_t i = 0; i < w->wrGruppen->namen.size(); ++i)
            r.wrGruppen.push_back({w->wrGruppen->namen[i],
                                   i < w->wrGruppen->gebiete.size() ? w->wrGruppen->gebiete[i] : std::vector<std::string>{}, {}});
    for (const Bausteinbezug &g : w->gleichstand)
        if (g.kennung == kUntereWr && !r.wrGruppen.empty())
            r.gleichstandGruppe = r.wrGruppen.front().name; // die erste Gruppe („untere“)
}

void halteSchnappschussFest(Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || regeln.fehlt)
        return;
    Rundenschnappschuss s = schnappschussAusRegelwerk(t, ri, regeln);
    s.abgeleitet = false;
    t.runden[static_cast<std::size_t>(ri)].schnappschuss = std::move(s);
}

bool phaseVomAblaufGesetzt(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (r.phase.empty() || r.schnappschuss.leer() || r.schnappschuss.abgeleitet)
        return false;
    if (regeln.ablaeufe.ablaeufe.empty() || regeln.ablaeufe.implizit)
        return false;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    return b.ablauf && !b.implizit && b.ablauf->phase(r.phase);
}

void gibPhaseFrei(Runde &r)
{
    if (!r.direktWeiter.empty()) // im Ablauf angelegte Hoffnungsrunde: ihre Phase steht fest, ableiten ließe sich nur der Name
        return;
    r.phase.clear();
    r.phasentyp.reset();
    r.schnappschuss = {};
}

// --- Beispielrechnungen ------------------------------------------------------

namespace {

std::string nummern(const std::vector<int> &l)
{
    std::string s;
    for (int n : l)
        s += (s.empty() ? "" : ", ") + std::to_string(n);
    return "[" + s + "]";
}

// Spielt eine Beispielrechnung der Regeldatei mit der Engine nach und meldet Abweichungen.
class Beispielrechner
{
public:
    Beispielrechner(const Regelwerk &regeln, const Beispielrechnung &b, const std::string &B, std::vector<Ablaufmeldung> &m)
        : m_regeln(regeln), m_b(b), m_B(B), m_m(m)
    {
    }

    void rechne()
    {
        baueTurnier();
        m_bezug = ablaufDesTurniers(m_t, m_regeln);
        if (!m_bezug.ablauf || m_bezug.ablauf->name != m_b.ablauf) {
            abw(m_B + ".ablauf", "das Turnier läuft nach " + (m_bezug.ablauf ? q(m_bezug.ablauf->name) : std::string("keinem Ablauf"))
                                     + ", nicht nach " + q(m_b.ablauf));
            return;
        }
        if (!legeErsteAn())
            return;
        for (std::size_t ri = 0; ri < m_b.runden.size(); ++ri) {
            if (!tanzeRunde(ri))
                return;
            if (ri + 1 < m_b.runden.size() && !geheWeiter(ri))
                return;
        }
        pruefeFolge();
        pruefePlaetze();
    }

private:
    // Meldet die Abweichung; immer false, damit der Aufrufer damit abbrechen kann.
    bool abw(const std::string &pfad, const std::string &text)
    {
        m_m.push_back({pfad, "Beispielrechnung „" + m_b.name + "“: " + text});
        return false;
    }

    std::string pfad(std::size_t ri) const { return m_B + ".runden[" + std::to_string(ri) + "]"; }

    const std::vector<int> &feldDer(const Beispielrunde &br) const { return br.starter.empty() ? m_b.starter : br.starter; }

    void baueTurnier()
    {
        m_t.id = 1;
        m_t.wettbewerbsart = m_b.wettbewerbsart;
        m_t.turnierform = m_b.turnierform;
        m_t.startgruppe = m_b.startgruppe;
        const auto gewertet = std::find_if(m_b.runden.begin(), m_b.runden.end(), [](const Beispielrunde &br) { return !br.wertungen.empty(); });
        const std::size_t taenze = gewertet == m_b.runden.end() ? 1 : gewertet->wertungen.size();
        for (std::size_t i = 0; i < taenze; ++i)
            m_t.taenze.push_back("T" + std::to_string(i + 1));
        for (int i = 1; i <= m_b.wertungsrichter; ++i)
            m_t.wertungsrichterIds.push_back(i);
        for (int nr : m_b.starter) {
            Meldung me;
            me.starterId = nr;
            me.startnummer = nr;
            m_t.meldungen.push_back(me);
        }
    }

    bool legeErsteAn()
    {
        std::string einstieg; // andere als die erste Option des Einstiegs (JMC ohne Vorrunde)
        if (!m_b.runden.empty())
            for (const auto &[id, name] : entscheidungErsteRunde(m_t, false, m_regeln).optionen)
                if (id == m_b.runden.front().phase)
                    einstieg = id;
        return legeErsteRundeAn(m_t, false, m_regeln, &m_fehler, 0, einstieg) || abw(pfad(0), "erste Runde abgelehnt: " + m_fehler);
    }

    bool tanzeRunde(std::size_t ri)
    {
        const Beispielrunde &br = m_b.runden[ri];
        const std::string R = pfad(ri);
        if (ri >= m_t.runden.size())
            return abw(R, "die Engine hat keine Runde " + std::to_string(ri + 1) + " angelegt");
        if (!br.wertung.empty() && !stelleRundeAufWertungUm(m_t, static_cast<int>(ri), br.wertung, m_regeln, &m_fehler))
            return abw(R + ".wertung", m_fehler);
        Runde &rd = m_t.runden[ri];
        const std::string phase = phaseImAblauf(m_t, static_cast<int>(ri), m_bezug);
        if (phase != br.phase)
            return abw(R + ".phase", "die Engine legt die Phase " + q(phase) + " an, erwartet " + q(br.phase));
        std::vector<int> soll = feldDer(br);
        std::sort(soll.begin(), soll.end());
        if (soll != rd.startnummern)
            return abw(R + ".starter", "die Engine legt das Feld " + nummern(rd.startnummern) + " an, erwartet " + nummern(soll));
        if (erfassungsart(rd) != Erfassungsart::AjsWerte)
            trageWertungenEin(rd, br);
        else if (!trageAjsEin(rd, br, R))
            return false;
        if (rd.begegnungen && rd.auslosung.gruppen.empty()) // K.-o.-Runde nach einer Kreuz- oder AJS-Runde
            loseStartfolge(m_t, static_cast<int>(ri), 0, {});
        rd.erfassteZettel = m_t.wertungsrichterIds;
        rd.zettelstandBekannt = true;
        return true;
    }

    // Wertungen nach Startnummer der Beispielrunde in die Reihenfolge der Runde.
    void trageWertungenEin(Runde &rd, const Beispielrunde &br) const
    {
        const std::vector<int> &reihe = feldDer(br);
        for (std::size_t ti = 0; ti < br.wertungen.size() && ti < rd.wertungen.size(); ++ti)
            for (std::size_t s = 0; s < reihe.size() && s < br.wertungen[ti].size(); ++s) {
                const auto it = std::find(rd.startnummern.begin(), rd.startnummern.end(), reihe[s]);
                rd.wertungen[ti][static_cast<std::size_t>(it - rd.startnummern.begin())] = br.wertungen[ti][s];
            }
    }

    // Absolute Wertung: je WR zwei Werte (Hundertstel) nebeneinander, WR der
    // Reihe nach erst Gruppe 1, dann Gruppe 2; Toleranz je Runde in der Datei.
    bool trageAjsEin(Runde &rd, const Beispielrunde &br, const std::string &R)
    {
        // AJS 24 und Vorträge mit einer Gruppe: je WR so viele Werte nebeneinander, wie der Tanz verlangt.
        const bool skating = ajsMitSkating(rd.ajs.regeln), eineGruppe = skating || rd.ajs.regeln.gruppen.size() == 1;
        const std::vector<int> &wr = m_t.wertungsrichterIds;
        const auto mitte = wr.begin() + static_cast<std::ptrdiff_t>(wr.size() / 2);
        if (!skating)
            rd.ajs.toleranz = br.toleranz;
        if (!skating && eineGruppe)
            rd.ajs.gruppen = {wr};
        if (!eineGruppe)
            rd.ajs.gruppen = {{wr.begin(), mitte}, {mitte, wr.end()}};
        for (std::size_t ti = 0; ti < br.wertungen.size(); ++ti)
            for (std::size_t s = 0; s < feldDer(br).size() && s < br.wertungen[ti].size(); ++s) {
                if (eineGruppe)
                    trageAjsZeileEin(rd, static_cast<int>(ti), feldDer(br)[s], br.wertungen[ti][s]);
                else
                    trageAjsPaareEin(rd, static_cast<int>(ti), feldDer(br)[s], br.wertungen[ti][s]);
            }
        const AjsAuswertung e = werteAjsRunde(m_t, rd);
        return e.auswertbar || abw(R + ".wertungen", e.fehler.empty() ? std::string("nicht auswertbar") : e.fehler.front());
    }

    void trageAjsZeileEin(Runde &rd, int tanz, int startnummer, const std::vector<int> &werte) const
    {
        const std::size_t je = ajsSpalten(rd.ajs, tanz).size();
        for (std::size_t k = 0; (k + 1) * je <= werte.size() && k < m_t.wertungsrichterIds.size(); ++k) {
            const auto ab = werte.begin() + static_cast<std::ptrdiff_t>(k * je);
            setzeAjsWerte(rd.ajs, tanz, startnummer, m_t.wertungsrichterIds[k], {ab, ab + static_cast<std::ptrdiff_t>(je)});
        }
    }

    void trageAjsPaareEin(Runde &rd, int tanz, int startnummer, const std::vector<int> &werte) const
    {
        for (std::size_t k = 0; 2 * k + 1 < werte.size() && k < m_t.wertungsrichterIds.size(); ++k)
            setzeAjsWertung(rd.ajs, tanz, startnummer, m_t.wertungsrichterIds[k], werte[2 * k], werte[2 * k + 1]);
    }

    // Legt die Runde nach `ri` so an, wie das Beispiel weitergeht.
    bool geheWeiter(std::size_t ri)
    {
        const Runde &rd = m_t.runden[ri];
        const std::string phase = phaseImAblauf(m_t, static_cast<int>(ri), m_bezug);
        if (phasentypDerRunde(rd) == Phasentyp::Platzierung) // Parallele Platzierungen (Kleines, danach Großes Finale) liegen schon an.
            return ri + 1 < m_t.runden.size() || abw(pfad(ri), "nach der Platzierungsphase " + q(phase) + " folgt keine Runde");
        const Beispielrunde &nb = m_b.runden[ri + 1];
        const Phase *p = m_bezug.ablauf->phase(phase);
        const bool ok = p && !p->hoffnungsrunde.empty() && p->hoffnungsrunde == nb.phase ? legeHoffnungAn(ri) : legeFolgeAn(ri);
        if (!ok && !m_gemeldet)
            abw(pfad(ri + 1), "Runde abgelehnt: " + m_fehler);
        return ok;
    }

    // Hoffnungsrunde: Wie viele direkt weiterkommen und wie viele aufsteigen, steht in den folgenden Feldern.
    bool legeHoffnungAn(std::size_t ri)
    {
        const std::vector<int> &naechste = feldDer(m_b.runden[ri + 1]);
        const std::vector<int> aktiv = aktiveStarter(m_t, m_t.runden[ri]);
        const std::vector<int> danach = ri + 2 < m_b.runden.size() ? m_b.runden[ri + 2].starter : std::vector<int>{};
        const auto auf = std::count_if(naechste.begin(), naechste.end(), [&](int n) { return std::find(danach.begin(), danach.end(), n) != danach.end(); });
        return legeHoffnungsrundeAn(m_t, static_cast<int>(ri), static_cast<int>(aktiv.size()) - static_cast<int>(naechste.size()),
                                    std::max(1, static_cast<int>(auf)), m_regeln, &m_fehler);
    }

    bool legeFolgeAn(std::size_t ri)
    {
        const Beispielrunde &br = m_b.runden[ri];
        const int runde = static_cast<int>(ri);
        const int anzahl = anzahlWeiter(ri);
        const std::optional<Rundenart> art = folgeart(ri, anzahl);
        if (!art)
            return false;
        if (!br.entscheidung.empty() && offeneEntscheidung(m_t, runde, anzahl, m_regeln).noetig)
            return legeNaechsteRundeNachEntscheidungAn(m_t, runde, anzahl, br.entscheidung, "Beispielrechnung", {}, m_regeln, &m_fehler);
        return erfassungsart(m_t.runden[ri]) == Erfassungsart::AjsWerte
                   ? legeFolgerundeNachAjsAn(m_t, runde, anzahl, *art, m_regeln, &m_fehler)
                   : legeNaechsteRundeAn(m_t, runde, anzahl, *art, m_regeln, &m_fehler);
    }

    int anzahlWeiter(std::size_t ri) const
    {
        const Runde &rd = m_t.runden[ri];
        // Mehrheit der Kreuze: die Regel nennt die Zahl selbst (die nächste Runde
        // kann das Kleine Finale sein, ihr Feld sagt darüber nichts).
        if (m_b.runden[ri].entscheidung.empty() && kreuzphase(m_t, static_cast<int>(ri), m_regeln)) {
            const Schnittanalyse sa = schnittanalyse(m_t, static_cast<int>(ri), m_regeln);
            if (sa.vorschlag >= 0)
                return sa.optionen[static_cast<std::size_t>(sa.vorschlag)].paare;
        }
        const std::vector<int> &naechste = feldDer(m_b.runden[ri + 1]);
        return static_cast<int>(std::count_if(naechste.begin(), naechste.end(), [&](int n) { return std::find(rd.startnummern.begin(), rd.startnummern.end(), n) != rd.startnummern.end(); }));
    }

    // Art der nächsten Runde; ohne Wert ist die Abweichung schon gemeldet.
    std::optional<Rundenart> folgeart(std::size_t ri, int anzahl)
    {
        const Beispielrunde &br = m_b.runden[ri];
        if (!br.entscheidung.empty()) {
            const Phase *o = m_bezug.ablauf->phase(br.entscheidung);
            return rundenartDesTyps(o ? o->typ : Phasentyp::Auswahl, false);
        }
        if (phasentypDerRunde(m_t.runden[ri]) != Phasentyp::Sichtung)
            return zielFuerSchnitt(m_t, static_cast<int>(ri), anzahl, m_regeln);
        Schrittanfrage a;
        a.runde = static_cast<int>(ri);
        a.paare = anzahl;
        const Engineschritt s = naechsterSchritt(m_t, m_regeln, a);
        if (s.art == Schrittart::Phase)
            return rundenartDesTyps(s.ziele.front().typ, false);
        m_gemeldet = true;
        abw(pfad(ri), s.fehler.empty() ? std::string("nach der Sichtung kein Schritt") : s.fehler);
        return std::nullopt;
    }

    void pruefeFolge()
    {
        if (m_b.erwarteteFolge.empty())
            return;
        std::vector<std::string> ist;
        for (int i = 0; i < static_cast<int>(m_t.runden.size()); ++i)
            ist.push_back(phaseImAblauf(m_t, i, m_bezug));
        if (ist == m_b.erwarteteFolge)
            return;
        std::string s;
        for (const auto &x : ist)
            s += (s.empty() ? "" : ", ") + x;
        abw(m_B + ".erwartet.folge", "die Engine wählt die Folge [" + s + "]");
    }

    void pruefePlaetze()
    {
        if (m_b.erwartetePlaetze.empty())
            return;
        if (!platzierungAusgewertet(m_t)) {
            abw(m_B + ".erwartet.plaetze", "die Platzierung ist nicht auswertbar");
            return;
        }
        // Sichtung: Nach außen gibt es keine Plätze; das Beispiel prüft die Rangfolge der Klassen.
        const Gesamtergebnis g = istSichtung(m_t) ? gesamtergebnisOhneStichrunden(m_t, &m_regeln) : gesamtergebnisImTurnier(m_t, m_regeln);
        for (std::size_t i = 0; i < m_b.erwartetePlaetze.size(); ++i)
            pruefePlatz(g, m_b.erwartetePlaetze[i], m_B + ".erwartet.plaetze[" + std::to_string(i) + "]");
    }

    void pruefePlatz(const Gesamtergebnis &g, const Beispielplatz &x, const std::string &X)
    {
        const Ergebniszeile *z = nullptr;
        for (const auto &e : g.zeilen)
            if (e.startnummer == x.startnummer)
                z = &e;
        if (!z || z->platz.von <= 0) {
            abw(X, "Startnummer " + std::to_string(x.startnummer) + " hat keinen Platz");
            return;
        }
        const double ist = (z->platz.von + z->platz.bis) / 2.0;
        if (std::abs(ist - x.platz) > 1e-9) {
            char text[64];
            std::snprintf(text, sizeof text, "%g", ist);
            abw(X, "Startnummer " + std::to_string(x.startnummer) + " bekommt Platz " + text);
        }
    }

    const Regelwerk &m_regeln;
    const Beispielrechnung &m_b;
    const std::string &m_B;
    std::vector<Ablaufmeldung> &m_m;
    Turnier m_t;
    Ablaufbezug m_bezug;
    std::string m_fehler;
    bool m_gemeldet = false;
};

} // namespace

std::vector<Ablaufmeldung> fuehreBeispieleAus(const Regelwerk &regeln)
{
    std::vector<Ablaufmeldung> m;
    const Ablaufdaten &d = regeln.ablaeufe;
    for (std::size_t i = 0; i < d.beispiele.size(); ++i) {
        const Beispielrechnung &b = d.beispiele[i];
        const Ablaufdefinition *a = d.ablaufdefinition(b.ablauf);
        if (!a || !a->startbar || !nichtAusfuehrbar(d, *a, regeln).empty())
            continue;
        Beispielrechner(regeln.fuerWettbewerbsart(b.wettbewerbsart), b, "beispiele[" + std::to_string(i) + "]", m).rechne();
    }
    return m;
}

} // namespace tz
