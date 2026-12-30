#include "kern/doppelstart.h"
#include "kern/satz.h"

#include "kern/aufstieg.h"
#include "kern/equality.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"

#include <algorithm>

namespace tz {

namespace {

std::string normal(const std::string &s)
{
    std::string n;
    for (char c : s) {
        if (c == '.' || c == ' ' || c == '-' || c == '_')
            continue;
        n += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return n;
}

std::string gross(const std::string &s)
{
    std::string n;
    for (char c : s)
        if (c != ' ')
            n += static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
    return n;
}

bool enthaelt(const std::vector<std::string> &l, const std::string &x)
{
    return std::find(l.begin(), l.end(), x) != l.end();
}

std::string verbinde(const std::vector<std::string> &l, const std::string &trenner)
{
    std::string s;
    for (const std::string &x : l)
        s += (s.empty() ? "" : trenner) + x;
    return s;
}

std::string praefix(const Regelwerk &rw)
{
    return rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix;
}

std::string fs(const Regelwerk &rw, const std::string &f) { return "(" + praefix(rw) + " " + f + ")"; }

std::string fsSchluessel(const Regelwerk &rw, const std::string &schluessel)
{
    const Doppelstartregeln &d = rw.regeln.doppelstart;
    std::string f = d.fundstelle(schluessel);
    if (f.empty())
        f = d.fundstelle("doppelstart");
    return fs(rw, f.empty() ? std::string("F I 5.3") : f);
}

// Anzeige der Startgruppe des Turniers: wie die Analyse („Jun II → Jugend“).
std::string anzeige(const std::string &name)
{
    return name == "Jugend" ? name : startgruppeKurz(name);
}

std::vector<std::string> bekannteGruppen(const Regelwerk &rw, const Turnier &t)
{
    std::vector<std::string> b;
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart))
        b = w->startgruppen;
    for (const Doppelstartzeile &z : rw.regeln.doppelstart.matrix) {
        if (!enthaelt(b, z.einstufung))
            b.push_back(z.einstufung);
        for (const std::string &g : z.startberechtigt)
            if (!enthaelt(b, g))
                b.push_back(g);
    }
    return b;
}

// Startgruppen, in denen der Starter in Turnieren derselben Turnierart gemeldet ist.
std::vector<std::string> gemeldeteGruppen(const Veranstaltung &v, const Starter &s, const std::string &art)
{
    std::vector<std::string> g;
    for (const Turnier &t : v.turniere) {
        if (aufstiegsTurnierart(t.turnierart) != art || !hatStartbuchbezug(v, t))
            continue;
        const Meldung *m = meldungVon(t, s.id);
        if (!m || !startet(*m) || m->sonderstart != Sonderstart::Keine)
            continue;
        if (const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart); w && w->istZusatzgruppe(t.startgruppe))
            continue; // kein Doppelstart (F I 1.4)
        const std::string n = normal(t.startgruppe);
        if (!n.empty() && !enthaelt(g, n))
            g.push_back(n);
    }
    return g;
}

} // namespace

std::string startgruppeImRegelwerk(const std::string &gruppe, const std::vector<std::string> &bekannt)
{
    if (gruppe.empty())
        return {};
    if (enthaelt(bekannt, gruppe))
        return gruppe;
    const std::string n = normal(gruppe);
    for (const std::string &x : bekannt)
        if (normal(x) == n)
            return x;
    struct Praefix {
        const char *vorne;
        const char *name;
    };
    // Längere Präfixe zuerst; die römische Ziffer (oder Zahl) am Ende entscheidet.
    static const Praefix praefixe[] = {{"hauptgruppe", "Hauptgruppe"}, {"hgr", "Hauptgruppe"}, {"hg", "Hauptgruppe"},
                                       {"senioren", "Senioren"},       {"sen", "Senioren"},    {"junioren", "Junioren"},
                                       {"jun", "Junioren"},            {"jugend", "Jugend"},   {"jug", "Jugend"},
                                       {"kinder", "Kinder"},           {"kin", "Kinder"},      {"kind", "Kinder"}};
    static const char *roemisch[] = {"i", "ii", "iii", "iv", "v"};
    static const char *ziffer[] = {"1", "2", "3", "4", "5"};
    static const char *zeichen[] = {"I", "II", "III", "IV", "V"};
    for (const Praefix &p : praefixe) {
        const std::string vorne = p.vorne;
        if (n.rfind(vorne, 0) != 0)
            continue;
        const std::string rest = n.substr(vorne.size());
        std::string kandidat;
        if (rest.empty()) {
            kandidat = p.name;
        } else {
            for (int i = 0; i < 5; ++i)
                if (rest == roemisch[i] || rest == ziffer[i])
                    kandidat = std::string(p.name) + " " + zeichen[i];
        }
        if (!kandidat.empty() && enthaelt(bekannt, kandidat))
            return kandidat;
        if (!kandidat.empty())
            return {};
    }
    return {};
}

std::string startgruppeKurz(const std::string &name)
{
    static const std::pair<const char *, const char *> lang[] = {
        {"Hauptgruppe", "Hgr"}, {"Senioren", "Sen"}, {"Junioren", "Jun"}, {"Kinder", "Kin"}};
    if (name == "Jugend")
        return "Jug";
    for (const auto &[l, k] : lang) {
        const std::string vorne = l;
        if (name.rfind(vorne, 0) == 0)
            return k + name.substr(vorne.size());
    }
    return name;
}

const Startbuchstand *einstufungZurTurnierart(const Starter &s, const Turnier &t)
{
    const std::string art = aufstiegsTurnierart(t.turnierart);
    if (art.empty())
        return nullptr;
    for (const Startbuchstand &st : s.startbuch)
        if (aufstiegsTurnierart(st.turnierart) == art && !st.startgruppe.empty())
            return &st;
    return nullptr;
}

Doppelstartbefund pruefeDoppelstart(const Veranstaltung &v, const Turnier &t, const Starter &s)
{
    Doppelstartbefund b;
    if (istEquality(s) || !hatStartbuchbezug(v, t)) // Equality: Altersgruppe nach Anhang 8 (AP1.17)
        return b;
    const Meldung *m = meldungVon(t, s.id);
    if (m && m->sonderstart != Sonderstart::Keine) // mittanzende Sieger/Aufsteiger: andere Regeln
        return b;
    const Regelwerk &rw = regelnDesTurniers(v, t);
    if (const Wettbewerbsart *w = rw.wettbewerbsart(t.wettbewerbsart); w && w->istZusatzgruppe(t.startgruppe))
        return b; // zusätzlich zur eigenen Startgruppe, Zugang nach dem Alter (F I 1.4)
    const Doppelstartregeln &d = rw.regeln.doppelstart;
    const Startbuchstand *st = einstufungZurTurnierart(s, t);
    if (!st) {
        // Einstufung unbekannt: nur melden, wenn der Starter in dieser Turnierart in
        // mehreren Startgruppen gemeldet ist (dann ist eine Meldung sicher ein Doppelstart).
        const std::vector<std::string> g = gemeldeteGruppen(v, s, aufstiegsTurnierart(t.turnierart));
        if (g.size() > 1) {
            b.art = Doppelstartart::EinstufungUnbekannt;
            b.satz = satz("in mehreren Startgruppen gemeldet, Einstufung unbekannt – Doppelstart mit dem Startbuch prüfen %1",
                          fsSchluessel(rw, "doppelstart"));
        }
        return b;
    }
    const std::vector<std::string> bekannt = bekannteGruppen(rw, t);
    const std::string eigen = startgruppeImRegelwerk(st->startgruppe, bekannt);
    const std::string ziel = startgruppeImRegelwerk(t.startgruppe, bekannt);
    b.eigeneGruppe = eigen.empty() ? st->startgruppe : startgruppeKurz(eigen);
    if (eigen.empty() || ziel.empty()) {
        if (normal(st->startgruppe) == normal(t.startgruppe))
            return b; // gleich geschrieben: kein Doppelstart
        b.art = Doppelstartart::NichtPruefbar;
        b.satz = satz("Doppelstart %1 → %2: Startgruppe %3 nicht zuzuordnen – Startberechtigung von Hand prüfen %4",
                      b.eigeneGruppe, (ziel.empty() ? t.startgruppe : anzeige(ziel)),
                      (eigen.empty() ? satz("laut Startbuch „%1“", st->startgruppe) : satz("des Turniers „%1“", t.startgruppe)),
                      fsSchluessel(rw, "doppelstart"));
        return b;
    }
    if (eigen == ziel)
        return b;
    // Zusammen durchgeführte Startgruppen und Startklassen (F III 70.6, 70.7, 71.6, 71.7).
    const Wettbewerbsart *wa = rw.wettbewerbsart(t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart);
    const std::vector<std::string> ziele = wa ? wa->einzelgruppen(ziel) : std::vector<std::string>{ziel};
    if (enthaelt(ziele, eigen))
        return b; // „Kinder I“ in „Kinder“: die eigene Startgruppe
    const std::string kopf = satz("Doppelstart %1 → %2", startgruppeKurz(eigen), anzeige(ziel));
    if (!d.vorhanden) {
        b.art = Doppelstartart::NichtPruefbar;
        b.satz = satz("%1: das Regelwerk %2 enthält keine Doppelstart-Regeln – Startberechtigung von Hand prüfen (TSO F I 5.3)",
                      kopf, regelwerkAnzeige(rw));
        return b;
    }
    const Doppelstartzeile *z = d.zeile(eigen);
    const bool zielInMatrix = std::any_of(d.matrix.begin(), d.matrix.end(), [&](const Doppelstartzeile &x) {
        return std::any_of(ziele.begin(), ziele.end(),
                           [&](const std::string &g) { return x.einstufung == g || enthaelt(x.startberechtigt, g); });
    });
    if (!z || !zielInMatrix) {
        b.art = Doppelstartart::NichtPruefbar;
        b.satz = satz("%1: %2 steht nicht in der Doppelstart-Tabelle – Startberechtigung von Hand prüfen %3", kopf,
                      (z ? anzeige(ziel) : startgruppeKurz(eigen)), fsSchluessel(rw, "doppelstart"));
        return b;
    }
    const std::string eigeneKlasse = gross(st->startklasse);
    const std::string turnierKlasse = gross(t.startklasse);
    for (const std::string &k : d.ausgeschlosseneKlassen)
        if (gross(k) == eigeneKlasse || gross(k) == turnierKlasse) {
            b.art = Doppelstartart::Unzulaessig;
            b.satz = satz("%1 nicht zulässig: Doppelstart in der %2-Klasse nicht gestattet %3", kopf, k,
                          fsSchluessel(rw, "ausgeschlosseneKlassen"));
            return b;
        }
    if (std::none_of(ziele.begin(), ziele.end(), [&](const std::string &g) { return enthaelt(z->startberechtigt, g); })) {
        std::vector<std::string> erlaubt;
        for (const std::string &g : z->startberechtigt)
            if (g != eigen)
                erlaubt.push_back(anzeige(g));
        b.art = Doppelstartart::Unzulaessig;
        b.satz = satz("%1 nicht zulässig – zulässig: %2 %3", kopf,
                      (erlaubt.empty() ? satz("kein Doppelstart") : verbinde(erlaubt, ", ")), fs(rw, z->fundstelle));
        return b;
    }
    b.art = Doppelstartart::Zulaessig;
    b.satz = satz("%1 zulässig %2", kopf, fs(rw, z->fundstelle));
    for (const auto &[g, text] : z->strittig)
        if (enthaelt(ziele, g))
            b.zusatz.push_back(kopf + ": " + text + " " + fs(rw, z->fundstelle));
    if (!eigeneKlasse.empty() && !turnierKlasse.empty() && !klasseGehoertZum(v, t, eigeneKlasse)) {
        const Doppelstartklassenausnahme *ausnahme = nullptr;
        for (const Doppelstartklassenausnahme &x : d.klassenausnahmen)
            if (enthaelt(x.einstufungen, eigen) && gross(x.klasse) == eigeneKlasse && enthaelt(ziele, x.startgruppe)
                && klasseGehoertZum(v, t, x.startklasse))
                ausnahme = &x;
        if (ausnahme)
            b.zusatz.push_back(satz(
                "Startklasse %1 statt %2: im Doppelstart nur nach Aufstieg in die %3 %4-Klasse zulässig – Startbuch prüfen %5",
                turnierKlasse, eigeneKlasse, ziel, turnierKlasse, fs(rw, ausnahme->fundstelle)));
        else
            b.klasse.push_back(satz("Startklasse %1 statt %2: Doppelstart nur in der eigenen Startklasse %3", turnierKlasse,
                                    eigeneKlasse, fs(rw, z->fundstelle)));
    }
    if (m && m->status == Meldestatus::Nachgemeldet && enthaelt(d.meisterschaftsformen, t.turnierform)
        && !d.fundstelle("nachmeldung").empty())
        b.zusatz.push_back(satz("Nachmeldung als Doppelstarter zur Meisterschaft auch nach Meldeschluss zulässig %1",
                                fsSchluessel(rw, "nachmeldung")));
    return b;
}

std::vector<std::string> doppelstarthinweise(const Veranstaltung &v, const Turnier &t, const Starter &s, int startnummer,
                                             bool mitZulaessig, bool mitKlasse)
{
    std::vector<std::string> h;
    const Doppelstartbefund b = pruefeDoppelstart(v, t, s);
    if (b.art == Doppelstartart::KeinDoppelstart)
        return h;
    const std::string wer = satz("Nr. %1: ", startnummer);
    if (b.art != Doppelstartart::Zulaessig || mitZulaessig)
        h.push_back(wer + b.satz);
    for (const std::string &x : b.zusatz)
        h.push_back(wer + x);
    if (mitKlasse)
        for (const std::string &x : b.klasse)
            h.push_back(wer + x);
    return h;
}

std::vector<std::string> doppelstarthinweiseImTurnier(const Veranstaltung &v, const Turnier &t)
{
    std::vector<std::pair<int, const Starter *>> liste;
    for (const Meldung &m : t.meldungen)
        if (startet(m))
            if (const Starter *s = findeStarter(v, m.starterId))
                liste.emplace_back(m.startnummer, s);
    std::sort(liste.begin(), liste.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<std::string> h;
    for (const auto &[nr, s] : liste)
        if (pruefeDoppelstart(v, t, *s).auffaellig())
            for (const std::string &x : doppelstarthinweise(v, t, *s, nr, false, true))
                h.push_back(x);
    return h;
}

std::vector<std::string> doppelstarthinweiseImBereich(const Veranstaltung &v, const Checkinbereich &b, int starterId)
{
    std::vector<std::string> h;
    const Starter *s = findeStarter(v, starterId);
    if (!s)
        return h;
    const std::vector<int> turniere = turniereImBereich(v, b);
    for (int i : turniere) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(i)];
        const Meldung *m = meldungVon(t, starterId);
        if (!m || m->status == Meldestatus::Abgemeldet)
            continue;
        const std::string titel = t.titel.empty() ? artzusatz(t, " ") + t.startgruppe + " " + t.startklasse + " " + artImNamen(t) : t.titel;
        for (const std::string &x : doppelstarthinweise(v, t, *s, m->startnummer, true, false))
            h.push_back(turniere.size() == 1 ? x : titel + " – " + x);
    }
    return h;
}

bool istDoppelstarter(const Veranstaltung &v, const Starter &s)
{
    for (const Turnier &t : v.turniere)
        if (const Meldung *m = meldungVon(t, s.id); m && startet(*m))
            if (pruefeDoppelstart(v, t, s).doppelstart())
                return true;
    return false;
}

} // namespace tz
