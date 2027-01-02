#include "kern/startbuchpunkte.h"

#include "kern/auswertung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {

bool enthaelt(const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); }

const Startbuchregel::Punkte *punkteregel(const Startbuchregel &r, const Turnier &t)
{
    for (const auto &p : r.punkte)
        if (enthaelt(p.formen, t.turnierform))
            return &p;
    return nullptr;
}

int klassenrang(const Startbuchregel &r, const std::string &klasse)
{
    const auto it = std::find(r.klassenfolge.begin(), r.klassenfolge.end(), klasse);
    return it == r.klassenfolge.end() ? -1 : static_cast<int>(it - r.klassenfolge.begin());
}

// Höchste im Buch eingetragene Klasse dieser Disziplin und Altersgruppe, -1 = keine.
int hoechsteKlasse(const Startbuchregel &r, const Starter &s, const Turnier &t)
{
    int h = -1;
    for (const Startbuchstand &b : s.startbuch)
        if (b.turnierart == t.wettbewerbsart && b.startgruppe == t.startgruppe)
            h = std::max(h, klassenrang(r, b.startklasse));
    return h;
}

bool beendet(const Veranstaltung &v, const Turnier &t)
{
    return !t.ablauf.ende.empty() && platzierungAusgewertet(t) && !stichrundeUmPlatzEinsOffen(t)
           && !stichrundeUmPlatzEins(t, regelnDesTurniers(v, t)).moeglich;
}

bool mitPlatz(const Ergebniszeile &z) { return z.status == Ergebnisstatus::Platziert && !z.platz.ohnePlatz(); }

// Punkte und Platzierung eines platzierten Paars
void rechnePunkte(Startbuchzeile &x, const Ergebniszeile &z, const Gesamtergebnis &g, const Turnier &t, const Startbuchregel &regel,
                  const Startbuchregel::Punkte &p, int teilnehmer)
{
    for (const Ergebniszeile &y : g.zeilen)
        x.geschlagen += mitPlatz(y) && y.platz.von > z.platz.bis;
    if (z.platz.von <= static_cast<int>(p.mindestens.size()))
        x.mindestpunkte = p.mindestens[static_cast<std::size_t>(z.platz.von - 1)];
    int punkte = x.geschlagen * p.jeGeschlagenes;
    if (p.hoechstens > 0)
        punkte = std::min(punkte, p.hoechstens);
    x.punkte = std::max(punkte, x.mindestpunkte);
    const bool finale = z.letzteRunde >= 0 && z.letzteRunde < static_cast<int>(t.runden.size())
                        && istPlatzierungsrunde(t.runden[static_cast<std::size_t>(z.letzteRunde)]);
    x.platzierung = finale && x.geschlagen > 0 && x.geschlagen * 100 >= regel.platzierungAbProzent * teilnehmer;
}

// Nur Punkte und Platzierungen dieses Turniers, ohne Buchstand.
Startbuchergebnis nurTurnier(const Veranstaltung &v, const Turnier &t, const Startbuchregel &regel)
{
    Startbuchergebnis e;
    const Startbuchregel::Punkte *p = punkteregel(regel, t);
    if (!p) {
        e.grund = satz("Für die Turnierform „%1“ nennt das Regelwerk keine Punkte.", t.turnierform);
        return e;
    }
    if (!platzierungAusgewertet(t)) {
        e.grund = satz("Die Endrunde ist noch nicht ausgewertet.");
        return e;
    }
    if (const Regelwerk &r = regelnDesTurniers(v, t); stichrundeUmPlatzEinsOffen(t) || stichrundeUmPlatzEins(t, r).moeglich) {
        e.grund = satz("Platz 1 ist noch nicht entschieden.");
        return e;
    }
    e.jeGeschlagenes = p->jeGeschlagenes;
    e.hoechstens = p->hoechstens;
    e.naechsteKlasse = naechsteStartbuchklasse(regel, t.startklasse);
    const Gesamtergebnis g = gesamtergebnisImTurnier(t, regelnDesTurniers(v, t));
    for (const Ergebniszeile &z : g.zeilen)
        e.teilnehmer += mitPlatz(z);
    for (const Ergebniszeile &z : g.zeilen) {
        Startbuchzeile &x = e.zeilen.emplace_back();
        x.startnummer = z.startnummer;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == z.startnummer && m.status != Meldestatus::Abgemeldet)
                x.starterId = m.starterId;
        x.platz = z.platz;
        if (mitPlatz(z)) {
            rechnePunkte(x, z, g, t, regel, *p, e.teilnehmer);
            continue;
        }
        x.aufstieg = Dreiwert::Nein;
        x.hinweis = z.status == Ergebnisstatus::Disqualifiziert ? satz("Disqualifiziert: keine Punkte, keine Platzierung")
                                                               : satz("Ohne Platz");
    }
    return e;
}

// Direktaufstieg (F.2.8.15.4): der Beste unter den ersten `direktaufstiegBisPlatz`, der nicht schon höher eingetragen ist.
void direktaufstieg(const Veranstaltung &v, const Turnier &t, const Startbuchregel &regel, Startbuchergebnis &e)
{
    if (!enthaelt(regel.direktaufstiegFormen, t.turnierform) || e.naechsteKlasse.empty())
        return;
    const int eigene = klassenrang(regel, t.startklasse);
    const auto schonAufgestiegen = [&](const Startbuchzeile &z) {
        const Starter *s = findeStarter(v, z.starterId);
        return s && (hoechsteKlasse(regel, *s, t) > eigene || !startbuchsumme(v, t, z.starterId).aufgestiegenMit.empty());
    };
    for (int platz = 1; platz <= regel.direktaufstiegBisPlatz; ++platz) {
        std::vector<Startbuchzeile *> offen;
        for (Startbuchzeile &z : e.zeilen) {
            if (z.platz.von != platz)
                continue;
            if (!schonAufgestiegen(z)) {
                offen.push_back(&z);
                continue;
            }
            z.aufstieg = Dreiwert::Nein;
            z.hinweis = satz("Schon vor diesem Turnier aufgestiegen: Der Direktaufstieg geht auf den nächsten Platz über.");
        }
        if (offen.empty())
            continue;
        const bool allein = offen.size() == 1;
        for (Startbuchzeile *z : offen) {
            z->direktaufstieg = allein;
            z->aufstieg = allein ? Dreiwert::Ja : Dreiwert::Unbekannt;
            z->hinweis = allein ? satz("Direktaufstieg in die %1-Klasse", e.naechsteKlasse)
                                : satz("Direktaufstieg bei geteiltem Platz: entscheidet die Turnierleitung");
        }
        return;
    }
}

} // namespace

const Startbuchregel *startbuchregel(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    const Wettbewerbsart *w = r.fehlt ? nullptr : r.wettbewerbsart(t.wettbewerbsart);
    return w ? w->startbuch.get() : nullptr;
}

bool mitStartbuch(const Startbuchregel &r, const Turnier &t)
{
    return !enthaelt(r.ohneStartgruppen, t.startgruppe) && klassenrang(r, t.startklasse) >= 0;
}

std::string naechsteStartbuchklasse(const Startbuchregel &r, const std::string &klasse)
{
    const int i = klassenrang(r, klasse);
    return i >= 0 && i + 1 < static_cast<int>(r.klassenfolge.size()) ? r.klassenfolge[static_cast<std::size_t>(i + 1)] : std::string();
}

Dreiwert startbuchGrenzeErreicht(const Startbuchregel &r, int punkte, int platzierungen)
{
    Dreiwert e = r.aufstieg.empty() ? Dreiwert::Unbekannt : Dreiwert::Nein;
    for (const auto &g : r.aufstieg) {
        const Dreiwert d = aufstiegsgrenzeErreicht(punkte, platzierungen, g.punkte, g.platzierungen);
        if (d == Dreiwert::Ja)
            return d;
        if (d == Dreiwert::Unbekannt)
            e = d;
    }
    return e;
}

std::string startbuchgrenzenText(const Startbuchregel &r)
{
    const auto &l = r.aufstieg;
    if (l.size() == 2 && l[0].platzierungen > 0 && l[1].platzierungen == 0)
        return satz("%1 Platzierungen und %2 Punkte oder %3 Punkte", l[0].platzierungen, l[0].punkte, l[1].punkte);
    std::string s;
    for (const auto &g : l)
        s += (s.empty() ? "" : "; ") + (g.platzierungen > 0 ? satz("%1 Platzierungen und %2 Punkte", g.platzierungen, g.punkte) : satz("%1 Punkte", g.punkte));
    return s;
}

namespace {

Startbuchangabe neueAngabe(const Starter &s, const Turnier &t, const Startbuchregel &r)
{
    Startbuchangabe neu;
    neu.art = t.wettbewerbsart;
    neu.startgruppe = t.startgruppe;
    neu.klassen = r.klassenfolge;
    for (const Startbuchstand &b : s.startbuch)
        if (b.turnierart == neu.art && b.startgruppe == neu.startgruppe && !b.startklasse.empty()) {
            neu.startklasse = b.startklasse;
            neu.punkte = b.punkte;
            neu.platzierungen = b.platzierungen;
        }
    return neu;
}

std::string angabenhinweis(const Veranstaltung &v, const Startbuchangabe &a, const Turnier &t, const Startbuchregel &r, int starterId)
{
    if (a.startklasse.empty())
        return satz("Startbuch vorlegen lassen und den Stand eintragen.");
    if (a.startklasse != t.startklasse)
        return satz("Laut Startbuch %1-Klasse, gemeldet in %2: mit der Turnierleitung klären.", a.startklasse, t.startklasse);
    if (a.punkte < 0 || a.platzierungen < 0)
        return satz("Punkte oder Platzierungen fehlen noch: Ohne sie lässt sich ein Aufstieg nicht feststellen.");
    const Startbuchsumme x = startbuchsumme(v, t, starterId);
    if (!x.aufgestiegenMit.empty())
        return satz("Aufstieg heute mit „%1“ erreicht: gilt sofort, mit der Turnierleitung klären.", x.aufgestiegenMit);
    if (!naechsteStartbuchklasse(r, t.startklasse).empty() && startbuchGrenzeErreicht(r, x.punkte, x.platzierungen) == Dreiwert::Ja)
        return satz("Der Stand genügt schon für den Aufstieg (%1): mit der Turnierleitung klären.", startbuchgrenzenText(r));
    return {};
}

} // namespace

std::vector<Startbuchangabe> startbuchangaben(const Veranstaltung &v, const std::vector<int> &turniere, int starterId)
{
    std::vector<Startbuchangabe> l;
    const Starter *s = findeStarter(v, starterId);
    if (!s)
        return l;
    for (int i : turniere) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Startbuchregel *r = startbuchregel(v, t);
        if (!r || !mitStartbuch(*r, t))
            continue;
        auto a = std::find_if(l.begin(), l.end(), [&](const Startbuchangabe &x) { return x.art == t.wettbewerbsart && x.startgruppe == t.startgruppe; });
        if (a == l.end())
            a = l.insert(a, neueAngabe(*s, t, *r));
        a->turniere.push_back(i);
        if (("/" + a->gemeldeteKlasse + "/").find("/" + t.startklasse + "/") == std::string::npos)
            a->gemeldeteKlasse += (a->gemeldeteKlasse.empty() ? "" : "/") + t.startklasse;
        // Ohne neuen Hinweis bleibt der eines früheren Turniers stehen.
        if (std::string h = angabenhinweis(v, *a, t, *r, starterId); !h.empty())
            a->hinweis = std::move(h);
    }
    return l;
}

void trageStartbuchEin(Starter &s, const Startbuchstand &b)
{
    std::erase_if(s.startbuch, [&](const Startbuchstand &x) { return x.turnierart == b.turnierart && x.startgruppe == b.startgruppe; });
    if (!b.startklasse.empty())
        s.startbuch.push_back(b);
}

bool mitStartbuchregel(const Veranstaltung &v, const Startbuchstand &b)
{
    return std::any_of(v.turniere.begin(), v.turniere.end(),
                       [&](const Turnier &t) { return t.wettbewerbsart == b.turnierart && startbuchregel(v, t); });
}

bool startbuchUnveraendert(const Starter &s, const Startbuchstand &vorher, const Startbuchstand &neu)
{
    Startbuchstand ist; // kein Eintrag
    for (const Startbuchstand &x : s.startbuch)
        if (x.turnierart == neu.turnierart && x.startgruppe == neu.startgruppe)
            ist = x;
    const auto gleich = [](const Startbuchstand &a, const Startbuchstand &b) {
        return a.startklasse == b.startklasse && (a.startklasse.empty() || (a.punkte == b.punkte && a.platzierungen == b.platzierungen));
    };
    return gleich(ist, vorher) || gleich(ist, neu);
}

const Startbuchstand *startbuchstand(const Starter &s, const Turnier &t)
{
    for (const Startbuchstand &b : s.startbuch)
        if (b.turnierart == t.wettbewerbsart && b.startgruppe == t.startgruppe && b.startklasse == t.startklasse)
            return &b;
    return nullptr;
}

namespace {

// Beendete Turniere derselben Disziplin, Altersgruppe und Klasse vor `t`, nach ihrem Ende geordnet
std::vector<const Turnier *> turniereDavor(const Veranstaltung &v, const Turnier &t)
{
    std::vector<const Turnier *> davor;
    for (const Turnier &x : v.turniere)
        if (x.id != t.id && x.wettbewerbsart == t.wettbewerbsart && x.startgruppe == t.startgruppe && x.startklasse == t.startklasse
            && x.verband == t.verband && beendet(v, x) && (t.ablauf.ende.empty() || x.ablauf.ende < t.ablauf.ende))
            davor.push_back(&x);
    std::sort(davor.begin(), davor.end(), [](const Turnier *a, const Turnier *c) { return a->ablauf.ende < c->ablauf.ende; });
    return davor;
}

void nimmZeile(Startbuchsumme &s, const Startbuchzeile &z, const Startbuchergebnis &e, const Startbuchregel &regel, const Turnier &x)
{
    if (s.punkte >= 0)
        s.punkte += z.punkte;
    if (s.platzierungen >= 0)
        s.platzierungen += z.platzierung ? 1 : 0;
    if (s.aufgestiegenMit.empty() && !e.naechsteKlasse.empty()
        && (z.direktaufstieg || startbuchGrenzeErreicht(regel, s.punkte, s.platzierungen) == Dreiwert::Ja))
        s.aufgestiegenMit = x.titel.empty() ? x.turnierNummer : x.titel;
}

} // namespace

Startbuchsumme startbuchsumme(const Veranstaltung &v, const Turnier &t, int starterId)
{
    Startbuchsumme s;
    const Startbuchregel *regel = startbuchregel(v, t);
    const Starter *starter = findeStarter(v, starterId);
    if (!regel || !starter)
        return s;
    const Startbuchstand *b = startbuchstand(*starter, t);
    s.punkte = b ? b->punkte : -1;
    s.platzierungen = b ? b->platzierungen : -1;
    for (const Turnier *x : turniereDavor(v, t)) {
        Startbuchergebnis e = nurTurnier(v, *x, *regel);
        direktaufstieg(v, *x, *regel, e);
        for (const Startbuchzeile &z : e.zeilen)
            if (z.starterId == starterId)
                nimmZeile(s, z, e, *regel, *x);
    }
    return s;
}

Startbuchergebnis startbuchergebnis(const Veranstaltung &v, const Turnier &t)
{
    Startbuchergebnis e;
    const Startbuchregel *regel = startbuchregel(v, t);
    if (!regel) {
        e.grund = satz("Dieses Turnier hat keine Startbuchpunkte.");
        return e;
    }
    e = nurTurnier(v, t, *regel);
    if (!e.grund.empty())
        return e;
    const bool buch = mitStartbuch(*regel, t);
    for (Startbuchzeile &z : e.zeilen) {
        if (!z.hinweis.empty())
            continue; // ohne Platz
        if (!buch) {
            z.aufstieg = Dreiwert::Nein;
            continue;
        }
        const Startbuchsumme s = startbuchsumme(v, t, z.starterId);
        z.punkteVorher = s.punkte;
        z.platzierungenVorher = s.platzierungen;
        if (e.naechsteKlasse.empty()) {
            z.aufstieg = Dreiwert::Nein;
        } else if (!s.aufgestiegenMit.empty()) {
            z.aufstieg = Dreiwert::Ja;
            z.hinweis = satz("Aufstieg schon mit „%1“ erreicht", s.aufgestiegenMit);
        } else {
            z.aufstieg = startbuchGrenzeErreicht(*regel, z.punkteNachher(), z.platzierungenNachher());
            if (z.aufstieg == Dreiwert::Ja)
                z.hinweis = satz("Aufstieg in die %1-Klasse", e.naechsteKlasse);
            else if (z.aufstieg == Dreiwert::Unbekannt)
                z.hinweis = satz("Buchstand fehlt: Aufstieg am Startbuch prüfen");
        }
    }
    if (buch)
        direktaufstieg(v, t, *regel, e);
    return e;
}

} // namespace tz
