#include "kern/paarsperre.h"

#include "kern/ablauf.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>

namespace tz {

namespace {

bool enthaelt(const std::vector<int> &l, int x) { return std::find(l.begin(), l.end(), x) != l.end(); }

bool selbePerson(const Person &a, const Person &b)
{
    if (!a.dtvId.empty() && !b.dtvId.empty())
        return a.dtvId == b.dtvId;
    if (!a.wdsfId.empty() && !b.wdsfId.empty())
        return a.wdsfId == b.wdsfId;
    return !a.nachname.empty() && a.nachname == b.nachname && a.vorname == b.vorname;
}

std::vector<const Person *> personen(const Starter &s)
{
    std::vector<const Person *> l;
    if (s.art != StarterArt::Team)
        l.push_back(&s.partner);
    if (s.art == StarterArt::Paar)
        l.push_back(&s.partnerin);
    for (const Aktiver &a : s.aufstellung)
        l.push_back(&a.person);
    return l;
}

// Noch keine Wertung und kein Ende: Nur dann dürfen Sperren das Feld ändern.
bool unberuehrt(const Runde &r)
{
    if (!r.beendet.empty() || !r.erfassteZettel.empty() || !r.erfassteTanzzettel.empty() || !r.zettelsummen.empty()
        || !r.ajs.wertungen.empty())
        return false;
    if (std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int k) { return k >= 0; }))
        return false;
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            if (std::any_of(zeile.begin(), zeile.end(), [](int w) { return w != 0; }))
                return false;
    return true;
}

// Index der ersten Runde, die noch nicht getanzt wird.
int ersteOffene(const Turnier &t)
{
    const int alle = static_cast<int>(t.runden.size());
    switch (t.ablauf.zustand) {
    case Ablaufzustand::Abgeschlossen:
    case Ablaufzustand::Ausgefallen: return alle;
    case Ablaufzustand::NichtBegonnen:
    case Ablaufzustand::Unbestimmt: return 0;
    case Ablaufzustand::Laeuft: break;
    }
    if (t.ablauf.schritt == Ablaufschritt::Pruefung || t.ablauf.schritt == Ablaufschritt::Checkin)
        return 0;
    return std::clamp(t.ablauf.runde, 0, alle) + (t.ablauf.schritt == Ablaufschritt::Rundenermittlung ? 0 : 1);
}

template <class T> void ohneZeilen(std::vector<T> &l, const std::vector<bool> &weg)
{
    std::vector<T> neu;
    for (std::size_t i = 0; i < l.size(); ++i)
        if (i >= weg.size() || !weg[i])
            neu.push_back(std::move(l[i]));
    l = std::move(neu);
}

void verbirg(Runde &r, const Runde &voll, const std::vector<int> &nummern, const std::vector<int> &starter)
{
    r.voll = &voll;
    const auto nr = [&](const auto &x) { return enthaelt(nummern, x.startnummer); };
    const auto id = [&](const auto &x) { return enthaelt(starter, x.starterId); };
    std::vector<bool> weg;
    for (int n : r.startnummern)
        weg.push_back(enthaelt(nummern, n));
    ohneZeilen(r.startnummern, weg);
    for (auto &tanz : r.wertungen)
        ohneZeilen(tanz, weg);
    ohneZeilen(r.kreuzsummen, weg);
    for (auto &tanz : r.auslosung.gruppen) {
        for (auto &gruppe : tanz)
            std::erase_if(gruppe, [&](int n) { return enthaelt(nummern, n); });
        std::erase_if(tanz, [](const auto &gruppe) { return gruppe.empty(); });
    }
    std::erase_if(r.ausfaelle, nr);
    std::erase_if(r.lifts, nr);
    std::erase_if(r.schrittvermerke, nr);
    std::erase_if(r.trickvermerke, nr);
    std::erase_if(r.zettelsummen, nr);
    std::erase_if(r.verwarnungen, nr);
    std::erase_if(r.direktWeiter, [&](int n) { return enthaelt(nummern, n); });
    for (auto &tanz : r.partner)
        std::erase_if(tanz, nr);
    std::erase_if(r.ajs.wertungen, nr);
    std::erase_if(r.ajs.abzuege, nr);
    std::erase_if(r.nachgerueckt, nr);
    for (Nachruecker &n : r.nachgerueckt)
        if (enthaelt(nummern, n.fuer))
            n.fuer = 0;
    std::erase_if(r.feldBehalten, [&](int n) { return enthaelt(nummern, n); });
    std::erase_if(r.aufstellungen, id);
    std::erase_if(r.digitaleAufstellungen, id);
}

void verbirg(Turnier &t, const Turnier &voll, const std::vector<int> &starter)
{
    const auto id = [&](const auto &x) { return enthaelt(starter, x.starterId); };
    std::vector<int> nummern;
    for (const Meldung &m : t.meldungen)
        if (id(m) && m.startnummer > 0)
            nummern.push_back(m.startnummer);
    std::erase_if(t.trickProbe, [&](int s) { return enthaelt(starter, s); });
    std::erase_if(t.letzteAufstellungen, id);
    std::erase_if(t.startkarten, id);
    std::erase_if(t.ersatzleute, id);
    if (std::none_of(t.meldungen.begin(), t.meldungen.end(), id))
        return;
    std::erase_if(t.meldungen, id);
    t.voll = &voll;
    for (std::size_t i = 0; i < t.runden.size(); ++i)
        verbirg(t.runden[i], voll.runden[i], nummern, starter);
    // Eine Stichrunde mit Lücke verriete den Gegner; ihr Ergebnis steckt in den Plätzen.
    std::erase_if(t.stichrunden, [&](const Stichrunde &s) {
        return std::any_of(s.startnummern.begin(), s.startnummern.end(), [&](int n) { return enthaelt(nummern, n); });
    });
    // Freie Texte können das Paar nennen, öffentlich sind sie nicht.
    t.ablauf.vermerke.clear();
    t.ablauf.vorkommnisse.clear();
    t.ablauf.gerichtswechsel.clear();
    std::erase_if(t.ablauf.platzGeteilt, [&](int n) { return enthaelt(nummern, n); });
    std::erase_if(t.relegation, [&](int n) { return enthaelt(nummern, n); });
}

} // namespace

bool istGesperrt(const Veranstaltung &v, int starterId)
{
    const Starter *s = findeStarter(v, starterId);
    return s && s->gesperrt;
}

bool hatGesperrte(const Veranstaltung &v)
{
    return std::any_of(v.starter.begin(), v.starter.end(), [](const Starter &s) { return s.gesperrt; });
}

std::vector<int> weitereStarterDerPersonen(const Veranstaltung &v, int starterId)
{
    std::vector<int> l;
    const Starter *s = findeStarter(v, starterId);
    if (!s)
        return l;
    for (const Starter &x : v.starter) {
        if (x.id == starterId)
            continue;
        bool gleich = false;
        for (const Person *a : personen(*s))
            for (const Person *b : personen(x))
                gleich = gleich || selbePerson(*a, *b);
        if (gleich)
            l.push_back(x.id);
    }
    return l;
}

void lasseGesperrteAus(const Veranstaltung &v, Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    // Mehrmals: Mit weniger Paaren kann das Sternchen entfallen, dann beginnen die Gesetzten in der ersten Runde.
    for (bool weiter = true; weiter;) {
        weiter = false;
        const std::vector<int> feld = starterfeldErsteRunde(t, nurAnwesende, regeln);
        for (Meldung &m : t.meldungen)
            if (istGesperrt(v, m.starterId) && enthaelt(feld, m.startnummer)) {
                m.anwesenheit = Anwesenheit::FehltEntschuldigt;
                weiter = true;
            }
    }
}

bool legeErsteRundeOhneGesperrteAn(const Veranstaltung &v, Turnier &t, bool nurAnwesende, const Regelwerk &regeln,
                                   std::string *fehler, int manuelleKreuzvorgabe, const std::string &option)
{
    if (!hatGesperrte(v))
        return legeErsteRundeAn(t, nurAnwesende, regeln, fehler, manuelleKreuzvorgabe, option);
    Turnier neu = t;
    lasseGesperrteAus(v, neu, nurAnwesende, regeln);
    if (!legeErsteRundeAn(neu, nurAnwesende, regeln, fehler, manuelleKreuzvorgabe, option))
        return false;
    neu.meldungen = t.meldungen;
    t = std::move(neu);
    return true;
}

namespace {

void merke(std::vector<int> &l, int nr)
{
    if (!enthaelt(l, nr))
        l.push_back(nr);
}

void gleicheRundeAb(const Veranstaltung &v, Turnier &t, int ri, const std::string &jetzt, Sperrabgleich &e)
{
    for (const Meldung &m : t.meldungen) {
        const int nr = m.startnummer;
        Runde &r = t.runden[static_cast<std::size_t>(ri)];
        if (nr <= 0 || !enthaelt(r.startnummern, nr))
            continue;
        const auto a = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
        if (istGesperrt(v, m.starterId)) {
            if (a != r.ausfaelle.end())
                continue; // fehlt schon aus anderem Grund, der bleibt nach der Rücknahme
            zieheVorRundeZurueck(t, ri, nr, true, 0);
            for (Rundenausfall &x : t.runden[static_cast<std::size_t>(ri)].ausfaelle)
                if (x.startnummer == nr) {
                    x.sperre = true;
                    vermerke(t, jetzt, "Ausfall", satz("Nr. %1 tritt auf Entscheidung der Turnierleitung vorläufig nicht zur %2 an.", nr, rundenName(t, ri)));
                    merke(e.herausgenommen, nr);
                }
        } else if (a != r.ausfaelle.end() && a->sperre && nimmRueckzugZurueck(t, ri, nr).empty()) {
            vermerke(t, jetzt, "Ausfall", satz("Nr. %1 tritt zur %2 wieder an.", nr, rundenName(t, ri)));
            merke(e.wiederDabei, nr);
        }
    }
}

} // namespace

Sperrabgleich gleicheSperrenAb(const Veranstaltung &v, Turnier &t, const std::string &jetzt)
{
    Sperrabgleich e;
    for (int ri = ersteOffene(t); ri < static_cast<int>(t.runden.size()); ++ri)
        if (unberuehrt(t.runden[static_cast<std::size_t>(ri)]))
            gleicheRundeAb(v, t, ri, jetzt, e);
    return e;
}

void vermerkeSperre(Turnier &t, int nr, bool gesperrt, const std::string &jetzt)
{
    vermerke(t, jetzt, "Entscheidung", gesperrt ? satz("Nr. %1 vorläufig gesperrt.", nr) : satz("Vorläufige Sperre von Nr. %1 aufgehoben.", nr));
}

OeffentlicheFassung::OeffentlicheFassung(const Veranstaltung &v)
    : m_v(v)
{
    std::vector<int> starter;
    for (const Starter &s : v.starter)
        if (s.gesperrt)
            starter.push_back(s.id);
    if (starter.empty())
        return;
    Veranstaltung &k = m_kopie.emplace(v);
    k.voll = &v;
    std::erase_if(k.starter, [](const Starter &s) { return s.gesperrt; });
    std::erase_if(k.zahlungen, [&](const Zahlung &z) { return enthaelt(starter, z.starterId); });
    k.assistentProtokoll.clear();
    for (std::size_t i = 0; i < k.turniere.size(); ++i)
        verbirg(k.turniere[i], v.turniere[i], starter);
}

const Turnier &OeffentlicheFassung::turnier(const Turnier &t) const
{
    if (m_kopie)
        for (const Turnier &x : m_kopie->turniere)
            if (x.id == t.id)
                return x;
    return t;
}

Gesamtergebnis ohneVerborgene(Gesamtergebnis g, const Turnier &t)
{
    std::vector<Ergebniszeile> bleibt;
    for (Ergebniszeile &z : g.zeilen) {
        const auto gemeldet = [&](const Turnier &x) {
            return std::any_of(x.meldungen.begin(), x.meldungen.end(), [&](const Meldung &m) { return m.startnummer == z.startnummer; });
        };
        (t.voll && gemeldet(*t.voll) && !gemeldet(t) ? g.verborgen : bleibt).push_back(std::move(z));
    }
    g.zeilen = std::move(bleibt);
    g.hinweise.clear();
    return g;
}

Gesamtergebnis mitVerborgenen(Gesamtergebnis g)
{
    for (Ergebniszeile &h : g.verborgen) {
        auto ort = g.zeilen.end();
        if (!h.platz.ohnePlatz())
            ort = std::find_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &z) { return !z.platz.ohnePlatz() && z.platz.von > h.platz.von; });
        g.zeilen.insert(ort, std::move(h));
    }
    g.verborgen.clear();
    return g;
}

} // namespace tz
