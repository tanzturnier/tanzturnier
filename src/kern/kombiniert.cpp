#include "kern/kombiniert.h"
#include "kern/paarsperre.h"
#include "kern/satz.h"
#include "kern/begriffe.h"

#include "kern/auswertung.h"
#include "kern/checkin.h"
#include "kern/doppelstart.h"
#include "kern/regelfassung.h"
#include "kern/regelwerk.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <set>
#include <utility>

namespace tz {

namespace {

const Turnier *turnierMitId(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}
Turnier *turnierMitId(Veranstaltung &v, int id)
{
    for (Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

std::string praefix(const Regelwerk &rw)
{
    return rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix;
}

// Fundstelle aus dem Kombinationsblock mit Präfix; Rückfall auf "kombiniert".
std::string fs(const Regelwerk &rw, const std::string &schluessel, const std::string &rueckfall = "F I 6.1")
{
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    std::string f = k.fundstelle(schluessel);
    if (f.empty())
        f = k.fundstelle("kombiniert");
    return praefix(rw) + " " + (f.empty() ? rueckfall : f);
}

// Eigene Regeln der Wettbewerbsart für kombinierte Turniere (JMC, I 12 und 57); nullptr = keine.
const Artkombination *artkombination(const Regelwerk &rw, const Turnier &t)
{
    const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart);
    return w && w->kombination.vorhanden ? &w->kombination : nullptr;
}

// Fundstelle für das Turnier: aus den Regeln seiner Art, sonst aus dem Kombinationsblock.
std::string fsFuer(const Regelwerk &rw, const Turnier &t, const std::string &schluessel, const std::string &rueckfall = "F I 6.1")
{
    if (const Artkombination *a = artkombination(rw, t))
        return praefix(rw) + " " + a->fundstelle(schluessel);
    return fs(rw, schluessel, rueckfall);
}

std::vector<std::string> bekannteGruppen(const Regelwerk &rw, const Turnier &t)
{
    std::vector<std::string> b = rw.regeln.kombiniert.gruppenfolge;
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart))
        for (const std::string &g : w->startgruppen)
            if (std::find(b.begin(), b.end(), g) == b.end())
                b.push_back(g);
    return b;
}

// F I 7.1.10 und Anhang 5 gelten für Einzelwettbewerbe Standard/Latein; F III
// 76.1.10 regelt es für Solo und Synchro Duo ebenso (Regeln an der Art).
bool nachAnhang5(const Regelwerk &rw, const Turnier &t)
{
    return t.wettbewerbsart.empty() || t.wettbewerbsart == "Einzel" || (rw.fuerArt == t.wettbewerbsart && rw.regeln.kombiniert.vorhanden);
}

std::string gruppeImRegelwerk(const Regelwerk &rw, const Turnier &t)
{
    return startgruppeImRegelwerk(t.startgruppe, bekannteGruppen(rw, t));
}

int indexIn(const std::vector<std::string> &l, const std::string &x)
{
    const auto it = std::find(l.begin(), l.end(), x);
    return it == l.end() ? -1 : static_cast<int>(it - l.begin());
}

// Rang der Startklasse (E < D < … < S) aus der Wettbewerbsart; -1 unbekannt.
// Zusammen durchgeführte Klassen („B/A/S“) zählen mit ihrer höchsten.
int klassenrang(const Regelwerk &rw, const Turnier &t, const std::string &klasse)
{
    int rang = -1;
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart))
        for (const std::string &k : w->einzelklassen(klasse))
            rang = std::max(rang, indexIn(w->startklassen, k));
    return rang;
}

// Alle Einzelwerte hinter einem Namen liegen in der Folge nebeneinander: Anfang und Ende; {-1, -1} = nicht darin.
std::pair<int, int> spanne(const std::vector<std::string> &folge, const std::vector<std::string> &teile)
{
    std::pair<int, int> s{-1, -1};
    for (const std::string &x : teile) {
        const int i = indexIn(folge, x);
        if (i < 0)
            return {-1, -1};
        s = {s.first < 0 ? i : std::min(s.first, i), std::max(s.second, i)};
    }
    return s;
}

// Einzelne Startgruppen/Startklassen eines Turniers (F III 70.6, 70.7, 71.6, 71.7).
std::vector<std::string> einzelgruppen(const Regelwerk &rw, const Turnier &t, const std::string &gruppe)
{
    const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart);
    return w ? w->einzelgruppen(gruppe) : std::vector<std::string>{gruppe};
}
std::vector<std::string> einzelklassen(const Regelwerk &rw, const Turnier &t)
{
    const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart);
    return w ? w->einzelklassen(t.startklasse) : std::vector<std::string>{t.startklasse};
}

std::string bezeichnung(const Turnier &t)
{
    std::string s = artzusatz(t, t.startgruppe.empty() ? "" : " ") + t.startgruppe;
    if (!t.startklasse.empty())
        s += (s.empty() ? "" : " ") + t.startklasse;
    if (const std::string art = artImNamen(t); !art.empty())
        s += (s.empty() ? "" : " ") + art;
    return s.empty() ? t.titel : s;
}

// Name in Texten: Titel, sonst Startgruppe/Startklasse/Turnierart.
std::string name(const Turnier &t) { return t.titel.empty() ? bezeichnung(t) : t.titel; }

std::string verbinde(const std::vector<std::string> &l, const std::string &trenner)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : trenner) + x;
    return s;
}

// Behält Ursprungsturnier `o` gegenüber `x` die Plätze laut Gesamtergebnis
// (F I 7.1.10)? `fs`: Fundstelle (ohne Präfix) der angewandten Regel.
bool behaeltGesamt(const Regelwerk &rw, const Turnier &o, const Turnier &x, std::string *fundstelle)
{
    if (!nachAnhang5(rw, o)) { // eigene Platzierung je Turnier (docs/anforderungen-dtv.md 2.1.2, 2.1.3)
        if (fundstelle)
            fundstelle->clear();
        return false;
    }
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const std::string go = gruppeImRegelwerk(rw, o), gx = gruppeImRegelwerk(rw, x);
    const Kombinationsbereich *b = k.vorhanden ? k.bereich(einzelgruppen(rw, o, go).front()) : nullptr;
    auto setze = [&](bool gesamt) {
        if (fundstelle)
            *fundstelle = b ? b->fundstelle + (gesamt ? ".1" : ".2") : k.fundstelle("ergebnis");
        return gesamt;
    };
    if (!k.vorhanden)
        return setze(false);
    if (go == gx && !go.empty() && o.startklasse != x.startklasse) {
        const int ro = klassenrang(rw, o, o.startklasse), rx = klassenrang(rw, x, x.startklasse);
        if (ro < 0 || rx < 0)
            return setze(false);
        return setze((ro > rx) == k.hoehereKlasseBehaeltGesamt);
    }
    if (go != gx && o.startklasse == x.startklasse && b) {
        const int io = spanne(k.gruppenfolge, einzelgruppen(rw, o, go)).first, ix = spanne(k.gruppenfolge, einzelgruppen(rw, x, gx)).first;
        if (io < 0 || ix < 0)
            return setze(false);
        // Jugend mit Hauptgruppe liegt in zwei Bereichen: Es gilt der der jüngeren Gruppe (AP1.22).
        if (const Kombinationsbereich *bx = k.bereich(einzelgruppen(rw, x, gx).front()); bx && ix < io)
            b = bx;
        return setze((io > ix) == b->aeltereBehaeltGesamt);
    }
    return setze(false);
}

} // namespace

bool startnummernVerdeckt(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &g = f ? *f : t;
    return vomDtvVergeben(t.turnierform) && g.runden.empty() && turnierstand(g).zustand != Turnierzustand::Abgeschlossen;
}

const Turnier *fuehrendesTurnier(const Veranstaltung &v, const Turnier &t)
{
    for (const Turnier &f : v.turniere)
        if (f.id != t.id
            && std::find(f.kombination.mitTurnierIds.begin(), f.kombination.mitTurnierIds.end(), t.id)
                   != f.kombination.mitTurnierIds.end())
            return &f;
    return nullptr;
}

std::vector<const Turnier *> partnerturniere(const Veranstaltung &v, const Turnier &fuehrend)
{
    std::vector<const Turnier *> l;
    for (int id : fuehrend.kombination.mitTurnierIds)
        if (const Turnier *p = turnierMitId(v, id); p && p->id != fuehrend.id)
            l.push_back(p);
    return l;
}

bool istKombiniert(const Veranstaltung &v, const Turnier &t)
{
    return t.kombination.gesetzt() || fuehrendesTurnier(v, t);
}

std::vector<const Meldung *> meldungenDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    std::vector<const Meldung *> l;
    for (const Meldung &m : t.meldungen)
        l.push_back(&m);
    if (const Turnier *f = fuehrendesTurnier(v, t))
        for (const Meldung &m : f->meldungen)
            if (ursprungDerMeldung(*f, m) == t.id)
                l.push_back(&m);
    return l;
}

bool gemeinsamTanzbar(const Turnier &a, const Turnier &b)
{
    const auto solo = [](const Turnier &t) { return t.wettbewerbsart == "SoloMaennlich" || t.wettbewerbsart == "SoloWeiblich"; };
    return a.wettbewerbsart == b.wettbewerbsart || (solo(a) && solo(b));
}

namespace {

// JMC: Formationen nach I 12, Solo und Duo nach I 57 und 52.5.
Kombinationspruefung pruefeArtkombination(const Regelwerk &rw, const Artkombination &k, const Turnier &a, const Turnier &b)
{
    Kombinationspruefung p;
    const auto stelle = [&](const char *schluessel) { return praefix(rw) + " " + k.fundstelle(schluessel); };
    const auto dagegen = [&](std::string grund) {
        p.urteil = Kombinationsurteil::Unzulaessig;
        p.gruende.push_back(std::move(grund));
    };
    const std::string ga = gruppeImRegelwerk(rw, a), gb = gruppeImRegelwerk(rw, b);
    const bool gruppen = !ga.empty() ? ga != gb : a.startgruppe != b.startgruppe, klassen = a.startklasse != b.startklasse;
    const bool arten = a.wettbewerbsart != b.wettbewerbsart;
    p.art = arten ? "Wettbewerbsarten" : gruppen ? "Startgruppen" : "Startklassen";
    p.urteil = Kombinationsurteil::Zulaessig;
    if (a.turnierart != b.turnierart)
        dagegen(satz("Turnierart verschieden (%1 / %2)", a.turnierart, b.turnierart));
    if (arten && k.fundstellen.count("geschlecht") == 0)
        dagegen(satz("Wettbewerbsart verschieden"));
    if (!arten && !gruppen && !klassen)
        dagegen(satz("gleiche Startgruppe und Startklasse – das ist kein kombiniertes Turnier (%1)", stelle("kombiniert")));
    if (klassen && !k.klassen)
        dagegen(satz("Startklassen verschieden – kombiniert werden Startgruppen derselben Startklasse (%1)", stelle("startgruppen")));
    if (klassen && gruppen && k.klassen)
        dagegen(satz("Startgruppe und Startklasse verschieden – kombiniert werden Startgruppen "
                     "derselben Startklasse (%1) oder Startklassen derselben Startgruppe (%2)", stelle("startgruppen"), stelle("startklassen")));
    if (gruppen && !k.gruppenpaare.empty()
        && std::none_of(k.gruppenpaare.begin(), k.gruppenpaare.end(), [&](const auto &x) {
               return (x.first == ga && x.second == gb) || (x.first == gb && x.second == ga);
           })) {
        std::vector<std::string> paare;
        for (const auto &[x, y] : k.gruppenpaare)
            paare.push_back(x + "/" + y);
        dagegen(satz("Startgruppen %1 und %2 nicht kombinierbar, zulässig nur %3 (%4)", a.startgruppe, b.startgruppe, verbinde(paare, ", "),
                     stelle("startgruppen")));
    }
    for (const Turnier *t : {&a, &b})
        if (!k.startklassen.empty() && indexIn(k.startklassen, t->startklasse) < 0) {
            dagegen(satz("nur in %1 vorgesehen (%2)", verbinde(k.startklassen, ", "), stelle("startklassen")));
            break;
        }
    if (p.urteil == Kombinationsurteil::Zulaessig)
        p.gruende.push_back(satz("Plätze getrennt ermittelt; Zustimmung: %1 (%2)", k.genehmigung,
                                 stelle(arten && !gruppen && !klassen ? "geschlecht" : "genehmigung")));
    p.zeile = satz("Kombination %1 / %2: ", bezeichnung(a), bezeichnung(b))
              + (p.urteil == Kombinationsurteil::Zulaessig ? satz("zulässig") : satz("nicht zulässig")) + " (" + verbinde(p.gruende, "; ") + ")";
    if (a.turnierform != b.turnierform)
        p.zusatz.push_back(
            satz("Turnierform verschieden (%1 / %2) – es gilt die des führenden Turniers.", a.turnierform, b.turnierform));
    return p;
}

} // namespace

Kombinationspruefung pruefeKombination(const Veranstaltung &v, const Turnier &a, const Turnier &b)
{
    Kombinationspruefung p;
    if (!nachAnhang5(regelnDesTurniers(v, a), a) && gemeinsamTanzbar(a, b)) {
        if (const Artkombination *k = artkombination(regelnDesTurniers(v, a), a))
            return pruefeArtkombination(regelnDesTurniers(v, a), *k, a, b);
        // Für Small Groups und Formationen Standard/Latein nennt die TSO keine Bedingungen.
        p.art = a.wettbewerbsart != b.wettbewerbsart ? "Wettbewerbsarten" : "Startgruppen";
        p.gruende.push_back(satz("die Plätze zählen je Turnier für sich, nicht nach Anhang 5"));
        p.zeile = satz("Kombination %1 / %2: ", bezeichnung(a), bezeichnung(b)) + satz("nicht prüfbar") + " (" + p.gruende.back() + ")";
        return p;
    }
    const Regelwerk &rw = regelnDesTurniers(v, a);
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const std::string kopf = satz("Kombination %1 / %2: ", bezeichnung(a), bezeichnung(b));
    auto urteil = [&](Kombinationsurteil u, std::string grund) {
        p.urteil = u;
        if (!grund.empty())
            p.gruende.push_back(std::move(grund));
    };
    if (a.wettbewerbsart != b.wettbewerbsart || a.turnierart != b.turnierart)
        p.zusatz.push_back(
            satz("Wettbewerbsart oder Turnierart verschieden (%1 / %2) – kombiniert werden nur Turniere derselben Turnierart.",
                 bezeichnung(a), bezeichnung(b)));
    if (a.taenze != b.taenze)
        p.zusatz.push_back(satz("Tänze verschieden – getanzt werden die des führenden Turniers (%1).", verbinde(a.taenze, ", ")));
    if (a.turnierform != b.turnierform)
        p.zusatz.push_back(
            satz("Turnierform verschieden (%1 / %2) – es gilt die des führenden Turniers.", a.turnierform, b.turnierform));
    if (!k.vorhanden) {
        urteil(Kombinationsurteil::NichtPruefbar,
               satz("Regelwerk %1 enthält keine Regeln für kombinierte Turniere – Zulässigkeit nicht prüfbar.", rw.anzeigename));
        p.zeile = satz("%1nicht prüfbar (%2)", kopf, p.gruende.back());
        return p;
    }
    if (a.wettbewerbsart != b.wettbewerbsart || a.turnierart != b.turnierart)
        urteil(Kombinationsurteil::Unzulaessig, "");
    const std::string ga = gruppeImRegelwerk(rw, a), gb = gruppeImRegelwerk(rw, b);
    const bool gleicheGruppe = !ga.empty() ? ga == gb : a.startgruppe == b.startgruppe;
    const bool gleicheKlasse = a.startklasse == b.startklasse;
    if (gleicheGruppe && gleicheKlasse) {
        urteil(Kombinationsurteil::Unzulaessig,
               satz("gleiche Startgruppe und Startklasse – das ist kein kombiniertes Turnier (%1)", fs(rw, "kombiniert")));
    } else if (!gleicheGruppe && !gleicheKlasse) {
        urteil(Kombinationsurteil::Unzulaessig, satz("Startgruppe und Startklasse verschieden – kombiniert werden Startgruppen "
                                                     "derselben Startklasse (%1) oder Startklassen derselben Startgruppe (%2)",
                                                     fs(rw, "startgruppen"), fs(rw, "startklassen")));
    } else if (!gleicheGruppe) {
        p.art = "Startgruppen";
        const auto sa = spanne(k.gruppenfolge, einzelgruppen(rw, a, ga)), sb = spanne(k.gruppenfolge, einzelgruppen(rw, b, gb));
        const int ia = sa.first, ib = sb.first;
        if (ia < 0 || ib < 0) {
            urteil(Kombinationsurteil::NichtPruefbar,
                   satz("Startgruppe „%1“ nicht in der Reihe der Startgruppen – Zulässigkeit nicht prüfbar (%2)",
                        (ia < 0 ? a.startgruppe : b.startgruppe), fs(rw, "startgruppen")));
        } else {
            // Überschneiden sie sich („Kinder“ und „Kinder I“), ist der Abstand höchstens 0: nicht aufeinanderfolgend.
            const int abstand = std::max(sb.first - sa.second, sa.first - sb.second);
            if (p.urteil != Kombinationsurteil::Unzulaessig) {
                if (abstand == 1)
                    urteil(Kombinationsurteil::Zulaessig, satz("%1 und %2 aufeinanderfolgend, gleiche Startklasse (%3)",
                                                               startgruppeKurz(ga), startgruppeKurz(gb), fs(rw, "startgruppen")));
                else if (abstand == 2 && k.ueberEineGruppeMitAusnahme)
                    urteil(
                        Kombinationsurteil::MitAusnahme,
                        satz("über eine Startgruppe hinweg nur in Ausnahmefällen mit Genehmigung (%1)", fs(rw, "startgruppen")));
                else
                    urteil(Kombinationsurteil::Unzulaessig,
                           satz("Startgruppen nicht aufeinanderfolgend (%1)", fs(rw, "startgruppen")));
            }
            const Kombinationsbereich *ba = k.bereich(einzelgruppen(rw, a, ga).front()), *bb = k.bereich(einzelgruppen(rw, b, gb).front());
            if (ba && bb && ba != bb)
                p.zusatz.push_back(
                    satz("Startgruppen aus verschiedenen Altersbereichen (%1 / %2): Die ältere Startgruppe behält die Plätze laut "
                         "Gesamtergebnis, die jüngere wird neu durchnummeriert und bekommt Punkte für geschlagene Paare beider "
                         "Startgruppen (%3 %4; Annahme AP1.22).",
                         ba->name, bb->name, praefix(rw), std::min(ba, bb)->fundstelle)); // der Bereich der jüngeren
        }
    } else {
        p.art = "Startklassen";
        bool gefunden = false;
        // Zusammen durchgeführte Klassen schließen mit ihrer niedrigsten bzw. höchsten an („C“ und „B/A/S“).
        const Wettbewerbsart *w = rw.wettbewerbsart(a.wettbewerbsart.empty() ? std::string("Einzel") : a.wettbewerbsart);
        const auto rand = [&](const Turnier &t, bool oben) {
            const std::vector<std::string> l = einzelklassen(rw, t);
            return !w ? l.front() : *std::max_element(l.begin(), l.end(), [&](const std::string &x, const std::string &y) {
                const int i = indexIn(w->startklassen, x), j = indexIn(w->startklassen, y);
                return oben ? i < j : i > j;
            });
        };
        for (const auto &[n, h] : k.klassenpaare)
            gefunden = gefunden || (n == rand(a, true) && h == rand(b, false)) || (n == rand(b, true) && h == rand(a, false));
        if (p.urteil != Kombinationsurteil::Unzulaessig) {
            std::vector<std::string> paare;
            for (const auto &[n, h] : k.klassenpaare)
                paare.push_back(n + "/" + h);
            urteil(gefunden ? Kombinationsurteil::Zulaessig : Kombinationsurteil::Unzulaessig,
                   gefunden ? satz("Startklassen %1 und %2 aufeinanderfolgend mit gleicher Tanzzahl (%3)", a.startklasse,
                                   b.startklasse, fs(rw, "startklassen"))
                            : satz("Startklassen %1 und %2 nicht kombinierbar, zulässig nur %3 (%4)", a.startklasse,
                                   b.startklasse, verbinde(paare, ", "), fs(rw, "startklassen")));
        }
    }
    const std::string wort = p.urteil == Kombinationsurteil::Zulaessig   ? satz("zulässig")
                       : p.urteil == Kombinationsurteil::MitAusnahme ? satz("nur mit Ausnahmegenehmigung")
                       : p.urteil == Kombinationsurteil::Unzulaessig ? satz("nicht zulässig")
                                                                      : satz("nicht prüfbar");
    p.zeile = kopf + wort + (p.gruende.empty() ? std::string() : " (" + verbinde(p.gruende, "; ") + ")");
    return p;
}

int offeneMeldungenImPartner(const Veranstaltung &v, const Turnier &fuehrend)
{
    int n = 0;
    for (const Turnier *p : partnerturniere(v, fuehrend))
        n += static_cast<int>(std::count_if(p->meldungen.begin(), p->meldungen.end(), [](const Meldung &m) { return m.status != Meldestatus::Abgemeldet; }));
    return n;
}

std::string partnermeldungenHinweis(const Veranstaltung &v, const Turnier &fuehrend)
{
    const int n = offeneMeldungenImPartner(v, fuehrend);
    if (n == 0)
        return {};
    const std::string steht = n == 1 ? satz("Meldung steht") : satz("Meldungen stehen");
    if (const std::string grund = nachmeldungZuSpaet(v, fuehrend); !grund.empty())
        return satz("Kombination: %1 %2 noch im Partnerturnier. Diese Paare haben nicht mitgetanzt und fehlen in Ergebnis und ESV-Datei. %3", n, steht, grund);
    return satz("Kombination: %1 %2 noch im Partnerturnier und damit in keiner Runde. Nächster Schritt: „Sonderfall …“, „Meldungen übernehmen …“ "
                "(im Netz am Hauptrechner; das Turnier vorher am Arbeitsplatz schließen).", n, steht);
}

Turnier &meldeort(Veranstaltung &v, Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    return f ? *turnierMitId(v, f->id) : t;
}

int meldeortIndex(const Veranstaltung &v, int turnier)
{
    const Turnier *f = fuehrendesTurnier(v, v.turniere[static_cast<std::size_t>(turnier)]);
    return f ? static_cast<int>(f - v.turniere.data()) : turnier;
}

const Meldung *meldungZu(const Veranstaltung &v, const Turnier &t, int starterId)
{
    if (const Meldung *m = meldungVon(t, starterId); m && ursprungDerMeldung(t, *m) == t.id)
        return m;
    const Turnier *f = fuehrendesTurnier(v, t);
    const Meldung *m = f ? meldungVon(*f, starterId) : nullptr;
    return m && m->ursprungTurnierId == t.id ? m : nullptr;
}

std::string startgeldluecke(const std::vector<const Turnier *> &gemeinsam)
{
    std::string mit, ohne;
    for (const Turnier *t : gemeinsam) {
        std::string &l = t->startgeld > 0 ? mit : ohne;
        l += (l.empty() ? "„" : ", „") + name(*t) + "“";
    }
    if (mit.empty() || ohne.empty())
        return {};
    return satz("Gemeinsam getanzt, aber nur für %1 ist ein Startgeld eingetragen, für %2 nicht. Wer aus %2 kommt, schuldet damit nichts, schon "
                "Bezahltes gilt als überzahlt. Ist das nicht gewollt, dort das Startgeld eintragen.",
                mit, ohne);
}

std::vector<const Turnier *> gemeinsamGetanzt(const Veranstaltung &v, const Turnier &t)
{
    std::vector<const Turnier *> l;
    if (t.kombination.gesetzt()) {
        l = partnerturniere(v, t);
        l.insert(l.begin(), &t);
    }
    return l;
}

const Turnier *bisherigesTurnierDerAbmeldung(const Veranstaltung &v, const Turnier &t, int starterId)
{
    const Turnier *partnerVon = fuehrendesTurnier(v, t);
    const Turnier &f = partnerVon ? *partnerVon : t;
    const Meldung *m = f.kombination.gesetzt() ? meldungVon(f, starterId) : nullptr;
    if (!m || m->status != Meldestatus::Abgemeldet || ursprungDerMeldung(f, *m) == t.id)
        return nullptr;
    for (const Runde &r : f.runden)
        if (m->startnummer > 0 && std::find(r.startnummern.begin(), r.startnummern.end(), m->startnummer) != r.startnummern.end())
            return nullptr; // hat dort getanzt: Ergebnis und Meldung bleiben beisammen
    return turnierMitId(v, ursprungDerMeldung(f, *m));
}

bool setzeMeldungUm(Veranstaltung &v, const Turnier &t, int starterId)
{
    if (!bisherigesTurnierDerAbmeldung(v, t, starterId))
        return false;
    const Turnier *partnerVon = fuehrendesTurnier(v, t);
    const int ort = partnerVon ? partnerVon->id : t.id, zu = t.id;
    for (Turnier &f : v.turniere)
        if (f.id == ort)
            for (Meldung &m : f.meldungen)
                if (m.starterId == starterId) {
                    m.ursprungTurnierId = zu == ort ? 0 : zu;
                    // Gilt nur für das bisherige Turnier: Mit `ausEsv` nähme der nächste Abruf die Meldung wieder heraus.
                    m.ausEsv = false;
                    m.wdsfTeilnehmer = 0;
                    m.gebuehr = {};
                    m.beschluss = {};
                }
    return true;
}

std::string kombinationSperrtMeldung(const Veranstaltung &v, const Turnier &t, int starterId)
{
    const Turnier *partnerVon = fuehrendesTurnier(v, t);
    const Turnier &f = partnerVon ? *partnerVon : t;
    if (!f.kombination.gesetzt())
        return {};
    if (const Meldung *m = meldungVon(f, starterId)) {
        const int zu = ursprungDerMeldung(f, *m);
        if (zu == t.id)
            return m->status == Meldestatus::Abgemeldet ? std::string()
                                                        : satz("Schon gemeldet: Gemeinsam getanzt wird in „%1“, dort steht die Meldung.", name(f));
        const Turnier *u = turnierMitId(v, zu);
        if (bisherigesTurnierDerAbmeldung(v, t, starterId))
            return satz("Schon gemeldet: Die Meldung steht in „%1“, gehört zu „%2“ und ist dort abgemeldet. Zu „%3“ wechselt das Paar auf der "
                        "Turnierseite von „%1“ mit „Paar nachmelden …“.", name(f), u ? name(*u) : std::to_string(zu), name(t));
        return satz("Schon gemeldet: Die Meldung steht in „%1“ und gehört zu „%2“. Gemeinsam getanzt zählt jedes Paar nur einmal. Soll es zu „%3“ "
                    "gehören, bitte zuerst dort „Aus dem Turnier nehmen …“ wählen.", name(f), u ? name(*u) : std::to_string(zu), name(t));
    }
    for (const Turnier *p : partnerturniere(v, f))
        if (p->id != t.id && meldungVon(*p, starterId))
            return satz("Schon gemeldet: Die Meldung steht noch in „%1“ und ist nicht in das gemeinsam getanzte Turnier „%2“ übernommen. Bitte dort "
                        "„Meldungen übernehmen …“ wählen.", name(*p), name(f));
    return {};
}

std::vector<std::string> kombinationshinweise(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::string> h;
    if (const Turnier *f = fuehrendesTurnier(v, t)) {
        const Regelwerk &rw = regelnDesTurniers(v, *f);
        h.push_back(satz("Kombiniert mit „%1“: gemeinsam getanzt wird dort, die Plätze dieses Turniers ergeben sich aus dem "
                         "Teilergebnis (%2).",
                         name(*f), fsFuer(rw, *f, "ergebnis", "F I 7.1.10")));
        if (const auto n = std::count_if(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.status != Meldestatus::Abgemeldet; }))
            h.push_back(satz("%1 %2 noch hier und nicht im führenden Turnier – dort mit „Meldungen übernehmen …“ übernehmen.", n,
                             (n == 1 ? satz("Meldung steht") : satz("Meldungen stehen"))));
        return h;
    }
    if (!t.kombination.gesetzt())
        return h;
    const Regelwerk &rw = regelnDesTurniers(v, t);
    const Kombinationsregeln &k = rw.regeln.kombiniert;
    const auto partner = partnerturniere(v, t);
    for (int id : t.kombination.mitTurnierIds)
        if (!turnierMitId(v, id) || id == t.id)
            h.push_back(satz("Kombination: Partnerturnier %1 fehlt in der Veranstaltung.", id));
    const Artkombination *art = artkombination(rw, t);
    const int hoechstens = k.vorhanden && !art ? k.hoechstens : 2;
    if ((!art || !art->gruppenpaare.empty()) && static_cast<int>(partner.size()) + 1 > hoechstens)
        h.push_back(satz("Kombination: %1 Turniere – kombiniert werden immer nur %2 (%3).", partner.size() + 1, hoechstens,
                         fsFuer(rw, t, "hoechstens")));
    for (const Turnier *p : partner) {
        const Kombinationspruefung pr = pruefeKombination(v, t, *p);
        h.push_back(pr.zeile + ".");
        for (const std::string &z : pr.zusatz)
            h.push_back(z);
    }
    if (t.kombination.genehmigtVon.empty())
        h.push_back(satz("Kombination: nicht vermerkt, wer genehmigt hat – Entscheidung vor Turnierbeginn (%1), Vermerk im "
                         "Turnierbericht mit Namen (%2).",
                         fsFuer(rw, t, "entscheidung"), fsFuer(rw, t, "genehmigung")));
    if (const int n = offeneMeldungenImPartner(v, t))
        h.push_back(t.runden.empty()
                        ? satz("Kombination: %1 %2 noch im Partnerturnier – im Kasten „Kombiniertes Turnier“ übernehmen (im Netz am Hauptrechner; das Turnier vorher am Arbeitsplatz schließen).", n,
                               (n == 1 ? satz("Meldung steht") : satz("Meldungen stehen")))
                        : partnermeldungenHinweis(v, t));
    std::set<int> erlaubt(t.kombination.mitTurnierIds.begin(), t.kombination.mitTurnierIds.end());
    for (const Meldung &m : t.meldungen)
        if (m.ursprungTurnierId != 0 && !erlaubt.count(m.ursprungTurnierId))
            h.push_back(satz("Nr. %1: Ursprungsturnier %2 gehört nicht zur Kombination.", m.startnummer, m.ursprungTurnierId));
    // F I 7.1.10: maßgeblich ist die eigene Startgruppe, nie die Doppelstartgruppe.
    for (const Meldung &m : t.meldungen) {
        const Turnier *u = ursprungDerMeldung(t, m) == t.id ? &t : turnierMitId(v, m.ursprungTurnierId);
        const Starter *s = findeStarter(v, m.starterId);
        if (!u || !s)
            continue;
        const Doppelstartbefund d = pruefeDoppelstart(v, *u, *s);
        if (d.doppelstart() && !d.eigeneGruppe.empty())
            h.push_back(satz("Nr. %1: Doppelstart (eigene Startgruppe %2) – im kombinierten Turnier gilt die eigene Startgruppe, "
                             "nie die Doppelstartgruppe (%3); Teilliste „%4“ mit der Turnierleitung prüfen (Annahme AP1.24).",
                             m.startnummer, d.eigeneGruppe, fs(rw, "ergebnis", "F I 7.1.10"), name(*u)));
    }
    return h;
}

std::string kombinationshindernis(const Veranstaltung &v, const Turnier &fuehrend)
{
    if (!fuehrend.kombination.gesetzt())
        return {};
    const Regelwerk &rw = regelnDesTurniers(v, fuehrend);
    if (rw.regeln.kombiniert.genehmigungPflicht && fuehrend.kombination.genehmigtVon.empty())
        return satz("Kombiniertes Turnier: vermerken, wer genehmigt hat (%1; Entscheidung vor Turnierbeginn, %2) – im Kasten "
                    "„Kombiniertes Turnier“ eintragen.",
                    fsFuer(rw, fuehrend, "genehmigung"), fsFuer(rw, fuehrend, "entscheidung"));
    if (const int n = offeneMeldungenImPartner(v, fuehrend))
        return satz("Kombiniertes Turnier: %1 %2 noch im Partnerturnier – im Kasten „Kombiniertes Turnier“ übernehmen (im Netz am Hauptrechner; das Turnier vorher am Arbeitsplatz schließen).", n,
                    (n == 1 ? satz("Meldung steht") : satz("Meldungen stehen")));
    return {};
}

std::string kombiniere(Veranstaltung &v, int fuehrendId, int partnerId, const std::string &genehmigtVon,
                       const std::string &genehmigtAm)
{
    Turnier *f = turnierMitId(v, fuehrendId);
    Turnier *p = turnierMitId(v, partnerId);
    if (!f || !p)
        return satz("Turnier nicht gefunden.");
    if (f == p)
        return satz("Ein Turnier lässt sich nicht mit sich selbst kombinieren.");
    if (fuehrendesTurnier(v, *f))
        return satz("„%1“ ist selbst schon in einem anderen Turnier kombiniert.", name(*f));
    if (p->kombination.gesetzt())
        return satz("„%1“ führt selbst eine Kombination.", name(*p));
    if (const Turnier *x = fuehrendesTurnier(v, *p); x && x != f)
        return satz("„%1“ ist schon mit „%2“ kombiniert.", name(*p), name(*x));
    if (!gemeinsamTanzbar(*f, *p))
        return satz("Verschiedene Wettbewerbsarten lassen sich nicht gemeinsam tanzen.");
    if (!p->runden.empty())
        return satz("„%1“ hat schon Runden – kombinieren nur vor dem Start.", name(*p));
    const bool neu = std::find(f->kombination.mitTurnierIds.begin(), f->kombination.mitTurnierIds.end(), partnerId)
                     == f->kombination.mitTurnierIds.end();
    if (!f->runden.empty() && neu)
        return satz("„%1“ hat schon Runden – kombinieren nur vor dem Start.", name(*f));
    if (!f->runden.empty() && !p->meldungen.empty())
        if (const std::string grund = nachmeldungZuSpaet(v, *f); !grund.empty())
            return grund;
    std::vector<std::string> doppelt;
    for (const Meldung &m : p->meldungen) {
        for (const Meldung &o : f->meldungen) {
            if (o.starterId == m.starterId)
                doppelt.push_back(satz("Starter von Nr. %1 in beiden Turnieren gemeldet", m.startnummer));
            else if (o.startnummer == m.startnummer && m.startnummer > 0)
                doppelt.push_back(satz("Startnummer %1 in beiden Turnieren vergeben", m.startnummer));
        }
    }
    if (!doppelt.empty())
        return satz("Kombinieren nicht möglich: %1. Bitte vorher umnummerieren bzw. eine Meldung streichen.",
                    verbinde(doppelt, "; "));
    if (neu)
        f->kombination.mitTurnierIds.push_back(partnerId);
    f->kombination.genehmigtVon = genehmigtVon;
    f->kombination.genehmigtAm = genehmigtAm;
    for (Meldung &m : p->meldungen) {
        m.ursprungTurnierId = partnerId;
        f->meldungen.push_back(m);
    }
    p->meldungen.clear();
    return {};
}

void gibPartnermeldungenZurueck(Veranstaltung &v, Turnier &fuehrend)
{
    std::vector<Meldung> bleiben;
    for (Meldung &m : fuehrend.meldungen) {
        Turnier *u = m.ursprungTurnierId != 0 ? turnierMitId(v, m.ursprungTurnierId) : nullptr;
        if (u && u != &fuehrend) {
            Meldung zurueck = m;
            zurueck.ursprungTurnierId = 0;
            u->meldungen.push_back(zurueck);
        } else {
            m.ursprungTurnierId = 0; // Ursprung fehlt: bleibt im führenden Turnier
            bleiben.push_back(m);
        }
    }
    fuehrend.meldungen = std::move(bleiben);
}

std::string loeseKombination(Veranstaltung &v, int fuehrendId)
{
    Turnier *f = turnierMitId(v, fuehrendId);
    if (!f || !f->kombination.gesetzt())
        return satz("Das Turnier ist nicht kombiniert.");
    if (!f->runden.empty())
        return satz("„%1“ hat schon Runden – die Kombination lässt sich nicht mehr lösen.", name(*f));
    gibPartnermeldungenZurueck(v, *f);
    f->kombination = {};
    return {};
}

bool setzePartnermerkerZurueck(Veranstaltung &v)
{
    bool geaendert = false;
    for (Turnier &t : v.turniere)
        if (std::exchange(t.ablauf.partnerVeraltet, false))
            for (int id : t.kombination.mitTurnierIds)
                if (Turnier *p = turnierMitId(v, id); p && p->ablauf.zustand != Ablaufzustand::Ausgefallen) // dessen Ausfallmeldung gilt weiter
                    geaendert = std::exchange(p->ablauf.esvErstellt, false) || geaendert;
    return geaendert;
}

std::vector<Teilzeile> teilzeilen(const Gesamtergebnis &g, const std::vector<int> &nummern, bool lautGesamt)
{
    std::vector<Teilzeile> z;
    std::vector<int> frei; // wie `z`: Platz, den ein Disqualifizierter frei lässt
    for (const Ergebniszeile &e : g.zeilen)
        if (std::find(nummern.begin(), nummern.end(), e.startnummer) != nummern.end()) {
            z.push_back({e.startnummer, e.platz, e.platz});
            frei.push_back(e.freierPlatz);
        }
    if (lautGesamt)
        return z;
    // Neu durchnummerieren: wer im Gesamtergebnis denselben Platzbereich hat,
    // teilt sich auch hier den Platz (nur unter den Paaren dieses Turniers).
    // Ein eigener Disqualifizierter lässt auch hier seinen Platz frei (C 19.1).
    std::vector<std::size_t> folge;
    for (std::size_t i = 0; i < z.size(); ++i) {
        z[i].turnier = {};
        if (!z[i].gesamt.ohnePlatz() || frei[i] > 0)
            folge.push_back(i);
    }
    const auto stelle = [&](std::size_t i) { return z[i].gesamt.ohnePlatz() ? frei[i] : z[i].gesamt.von; };
    std::stable_sort(folge.begin(), folge.end(), [&](std::size_t a, std::size_t b) { return stelle(a) < stelle(b); });
    int platziert = 0;
    for (std::size_t i = 0; i < folge.size();) {
        const Platzbereich gesamt = z[folge[i]].gesamt;
        if (gesamt.ohnePlatz()) {
            ++platziert;
            ++i;
            continue;
        }
        std::size_t j = i + 1;
        while (j < folge.size() && z[folge[j]].gesamt == gesamt)
            ++j;
        const int von = platziert + 1, bis = platziert + static_cast<int>(j - i);
        for (std::size_t x = i; x < j; ++x)
            z[folge[x]].turnier = {von, bis};
        platziert = bis;
        i = j;
    }
    return z;
}

std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend, const Gesamtergebnis &g)
{
    std::vector<Teilergebnis> l;
    if (!fuehrend.kombination.gesetzt())
        return l;
    if (fuehrend.voll) { // öffentliche Fassung: Gesperrte zählen bei den Plätzen mit
        l = teilergebnisse(v, *fuehrend.voll, mitVerborgenen(g));
        for (Teilergebnis &te : l)
            std::erase_if(te.zeilen, [&](const Teilzeile &z) {
                return std::any_of(g.verborgen.begin(), g.verborgen.end(), [&](const Ergebniszeile &h) { return h.startnummer == z.startnummer; });
            });
        return l;
    }
    const Regelwerk &rw = regelnDesTurniers(v, fuehrend);
    std::vector<const Turnier *> alle{&fuehrend};
    for (const Turnier *p : partnerturniere(v, fuehrend))
        alle.push_back(p);
    for (const Turnier *o : alle) {
        Teilergebnis te;
        te.turnierId = o->id;
        te.titel = name(*o);
        te.startgruppe = o->startgruppe;
        te.startklasse = o->startklasse;
        // Gesamtergebnis nur, wenn die Regel es gegenüber jedem anderen Turnier sagt.
        bool gesamt = alle.size() > 1;
        std::string f;
        for (const Turnier *x : alle)
            if (x != o) {
                std::string fx;
                gesamt = behaeltGesamt(rw, *o, *x, &fx) && gesamt;
                if (f.empty() || !gesamt)
                    f = fx;
            }
        te.lautGesamt = gesamt;
        te.fundstelle = artkombination(rw, *o) ? fsFuer(rw, *o, "kombiniert")
                        : nachAnhang5(rw, *o) ? praefix(rw) + " " + (f.empty() ? std::string("F I 7.1.10") : f)
                                        : std::string("DTV, Anforderungen an Turniersoftware ") + (o->wettbewerbsart.starts_with("Solo") ? "2.1.3" : "2.1.2");
        std::vector<int> nummern;
        for (const Meldung &m : fuehrend.meldungen)
            if (ursprungDerMeldung(fuehrend, m) == o->id)
                nummern.push_back(m.startnummer);
        te.zeilen = teilzeilen(g, nummern, gesamt);
        l.push_back(std::move(te));
    }
    return l;
}

std::vector<Teilergebnis> teilergebnisse(const Veranstaltung &v, const Turnier &fuehrend)
{
    if (!fuehrend.kombination.gesetzt())
        return {};
    return teilergebnisse(v, fuehrend,
                          fuehrend.runden.empty() ? Gesamtergebnis{}
                                                  : gesamtergebnisImTurnier(fuehrend, regelnDesTurniers(v, fuehrend)));
}

const Teilergebnis *teilergebnisVon(const std::vector<Teilergebnis> &l, int turnierId)
{
    for (const Teilergebnis &t : l)
        if (t.turnierId == turnierId)
            return &t;
    return nullptr;
}

Turnierendstand endstandDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    Turnierendstand e;
    const Turnier *fuehrend = fuehrendesTurnier(v, t);
    e.getanzt = fuehrend ? fuehrend : &t;
    const Regelwerk &rw = regelnDesTurniers(v, *e.getanzt);
    e.ergebnis = gesamtergebnisImTurnier(*e.getanzt, rw);
    e.kombiniert = e.getanzt->kombination.gesetzt();
    if (!e.kombiniert)
        return e;
    // Öffentliche Fassung: Gesperrte zählen bei Plätzen und geschlagenen Paaren mit, stehen aber nicht da.
    const std::vector<Ergebniszeile> verborgen = e.ergebnis.verborgen;
    const Gesamtergebnis g = e.getanzt->voll ? mitVerborgenen(e.ergebnis) : e.ergebnis;
    const std::vector<Teilergebnis> teile = teilergebnisse(v, e.getanzt->voll ? *e.getanzt->voll : *e.getanzt, g);
    const Teilergebnis *te = teilergebnisVon(teile, t.id);
    e.ergebnis.zeilen.clear();
    e.ergebnis.verborgen.clear();
    if (!te)
        return e;
    Gesamtergebnis eigene;
    for (const Ergebniszeile &z : g.zeilen)
        if (const auto x = std::find_if(te->zeilen.begin(), te->zeilen.end(), [&](const Teilzeile &y) { return y.startnummer == z.startnummer; });
            x != te->zeilen.end()) {
            eigene.zeilen.push_back(z);
            eigene.zeilen.back().platz = x->turnier;
        }
    if (te->lautGesamt || !nachAnhang5(rw, t))
        zaehleGeschlagene(eigene);
    for (const Ergebniszeile &z : eigene.zeilen) {
        const bool gesperrt = std::any_of(verborgen.begin(), verborgen.end(), [&](const Ergebniszeile &x) { return x.startnummer == z.startnummer; });
        (gesperrt ? e.ergebnis.verborgen : e.ergebnis.zeilen).push_back(z);
    }
    return e;
}

bool gehoertZurSiegerehrung(const Turnierendstand &e, const Ergebniszeile &z)
{
    return (e.getanzt && gehoertZurEndrunde(*e.getanzt, z.letzteRunde)) || (e.kombiniert && z.platz.von >= 1 && z.platz.von <= 3);
}

bool stehtAufSiegerehrungsliste(const Turnierendstand &e, const Ergebniszeile &z)
{
    return gehoertZurSiegerehrung(e, z)
           || (e.getanzt && z.letzteRunde >= 0 && z.letzteRunde < static_cast<int>(e.getanzt->runden.size())
               && e.getanzt->runden[static_cast<std::size_t>(z.letzteRunde)].phase == "kleines-finale");
}

std::string kombinationsvermerk(const Veranstaltung &v, const Turnier &t, bool englisch)
{
    const Turnier *f = t.kombination.gesetzt() ? &t : fuehrendesTurnier(v, t);
    if (!f)
        return {};
    const Regelwerk &rw = regelnDesTurniers(v, *f);
    std::vector<std::string> namen{"„" + name(*f) + "“"};
    for (const Turnier *p : partnerturniere(v, *f))
        namen.push_back("„" + name(*p) + "“");
    if (englisch) {
        // Ohne Titel: Bezeichnung englisch (Senior II C Latin), Titel bleiben wie erfasst.
        auto en = [](const Turnier &x) { return "“" + (x.titel.empty() ? englischeBezeichnung(bezeichnung(x)) : x.titel) + "”"; };
        std::vector<std::string> enNamen{en(*f)};
        for (const Turnier *p : partnerturniere(v, *f))
            enNamen.push_back(en(*p));
        std::string s = "Combined competition (" + fsFuer(rw, *f, "kombiniert") + "): " + verbinde(enNamen, " and ")
                        + " danced together, results determined separately (" + fsFuer(rw, *f, "ergebnis", "F I 7.1.10") + "). ";
        s += f->kombination.genehmigtVon.empty()
                 ? "Approval: not recorded."
                 : "Approved by " + f->kombination.genehmigtVon
                       + (f->kombination.genehmigtAm.empty() ? std::string() : " (" + f->kombination.genehmigtAm + ")") + ".";
        return s;
    }
    std::string s = satz("Kombiniertes Turnier (%1): %2 gemeinsam getanzt, Plätze getrennt ermittelt (%3). ",
                         fsFuer(rw, *f, "kombiniert"), verbinde(namen, " und "), fsFuer(rw, *f, "ergebnis", "F I 7.1.10"));
    s += f->kombination.genehmigtVon.empty()  ? satz("Genehmigung: nicht vermerkt (%1).", fsFuer(rw, *f, "genehmigung"))
         : f->kombination.genehmigtAm.empty() ? satz("Genehmigt von %1 (%2).", f->kombination.genehmigtVon, fsFuer(rw, *f, "genehmigung"))
                                              : satz("Genehmigt von %1 am %2 (%3).", f->kombination.genehmigtVon,
                                                     f->kombination.genehmigtAm, fsFuer(rw, *f, "genehmigung"));
    return s;
}

} // namespace tz
