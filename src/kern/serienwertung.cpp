#include "kern/serienwertung.h"

#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/ligatabelle.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <set>

namespace tz {
namespace {

bool enthaelt(const std::vector<std::string> &l, const std::string &s) { return std::find(l.begin(), l.end(), s) != l.end(); }

bool gleichesPaar(const Serienpaar &p, const Serienteilnehmer &x)
{
    if (!p.starterId.empty() && !x.starterId.empty())
        return p.starterId == x.starterId;
    return vergleichsform(p.name) == vergleichsform(x.name) && vergleichsform(p.verein) == vergleichsform(x.verein);
}

const Serienteilnehmer *teilnahme(const Serienturnier &t, int paarId)
{
    for (const Serienteilnehmer &x : t.teilnehmer)
        if (x.paarId == paarId)
            return &x;
    return nullptr;
}

int naechsteId(const Serienzusammenstellung &z)
{
    int id = 0;
    for (const Serienpaar &p : z.paare)
        id = std::max(id, p.id);
    return id + 1;
}

void raeumeAuf(Serienzusammenstellung &z)
{
    std::erase_if(z.paare, [&](const Serienpaar &p) {
        return !p.vonHand && std::none_of(z.turniere.begin(), z.turniere.end(), [&](const Serienturnier &t) { return teilnahme(t, p.id); });
    });
}

void sortiere(Serienzusammenstellung &z)
{
    std::stable_sort(z.turniere.begin(), z.turniere.end(), [](const Serienturnier &a, const Serienturnier &b) {
        return a.datum.empty() != b.datum.empty() ? b.datum.empty() : a.datum < b.datum;
    });
}

// Starter-ID, sonst Name und Verein. Zwei verschiedene IDs sind nie dasselbe Paar; gleiche ID geht vor gleichem Namen.
void ordnePaareZu(Serienzusammenstellung &z)
{
    for (Serienturnier &t : z.turniere)
        for (Serienteilnehmer &x : t.teilnehmer) {
            if (x.paarId || x.vonHand)
                continue;
            Serienpaar *treffer = nullptr;
            for (Serienpaar &p : z.paare)
                if (gleichesPaar(p, x) && !teilnahme(t, p.id)
                    && (!treffer || (treffer->starterId.empty() && !p.starterId.empty() && !x.starterId.empty())))
                    treffer = &p;
            if (treffer) {
                if (treffer->starterId.empty())
                    treffer->starterId = x.starterId;
                x.paarId = treffer->id;
            } else {
                z.paare.push_back({naechsteId(z), x.name, x.verein, x.starterId});
                x.paarId = z.paare.back().id;
            }
        }
}

} // namespace

// --- Einlesen ------------------------------------------------------------------------

std::optional<Serienregeln> serienregelnImTurnier(const Veranstaltung &v, const Turnier &t)
{
    const TurnierRegelwerk tr = regelwerkDesTurniers(v, t);
    if (tr.verband != Verband::DTV)
        return std::nullopt;
    const auto passt = [&t](const Regelwerk &r) {
        return !r.fehlt && r.regeln.turnierserien.vorhanden && enthaelt(r.regeln.turnierserien.startgruppen, t.startgruppe);
    };
    const Regelwerk &eigene = regelnDesTurniers(v, t);
    if (passt(eigene))
        return eigene.regeln.turnierserien;
    const Regelwerk *neu = findeRegelwerk(tr.verband, tr.fassung);
    return neu && !eigene.eigen() && passt(*neu) ? std::optional(neu->regeln.turnierserien) : std::nullopt;
}

std::optional<Serienregeln> serienregelnAm(const std::string &datum, std::string *regelwerk)
{
    const Regelwerk *r = findeRegelwerk(Verband::DTV, fassungFuerDatum(Verband::DTV, datum));
    if (!r || !r->regeln.turnierserien.vorhanden)
        return std::nullopt;
    if (regelwerk)
        *regelwerk = r->anzeigename.empty() ? r->fassung : r->anzeigename;
    return r->regeln.turnierserien;
}

std::string serienturnierHindernis(const Veranstaltung &v, const Turnier &t)
{
    if (istKombiniert(v, t))
        return satz("Das Turnier wurde mit einem anderen gemeinsam getanzt. Bitte von Hand ergänzen.");
    if (!endergebnisSteht(t))
        return satz("Das Ergebnis steht noch nicht fest.");
    return {};
}

Serienturnier leseSerienturnier(const Veranstaltung &v, const Turnier &t, const std::string &datei)
{
    Serienturnier s;
    s.titel = t.titel;
    s.datum = t.datum.substr(0, 10);
    s.ort = v.turnierstaette.ort.empty() ? v.turnierstaette.name : v.turnierstaette.ort;
    s.startgruppe = t.startgruppe;
    s.turnierNummer = t.turnierNummer;
    s.regelwerk = regelwerkDesTurniers(v, t).name;
    s.datei = datei;
    s.turnierId = t.id;
    const auto regeln = serienregelnImTurnier(v, t);
    s.abschluss = regeln && !regeln->abschlussform.empty() && t.turnierform == regeln->abschlussform;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen) {
        Serienteilnehmer x;
        x.startnummer = z.startnummer;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == z.startnummer && m.status != Meldestatus::Abgemeldet)
                if (const Starter *st = findeStarter(v, m.starterId)) {
                    x.name = anzeigename(*st);
                    x.verein = st->verein.name;
                    x.starterId = st->paarId;
                }
        // Nur wer nie getanzt hat, hat nicht teilgenommen; in der ersten Runde ausgefallen ist kein Start (SW-5).
        const bool nieDa = z.letzteRunde == 0 && !t.runden.empty()
                           && std::any_of(t.runden[0].ausfaelle.begin(), t.runden[0].ausfaelle.end(), [&](const Rundenausfall &a) {
                                  return a.startnummer == z.startnummer && a.abTanz == 0 && a.art == Ausfallart::NichtAngetreten;
                              });
        x.status = nieDa                                          ? Serienstatus::NichtAngetreten
                   : z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz() ? Serienstatus::Disqualifiziert
                                                                                        : Serienstatus::Platziert;
        x.platz = x.status == Serienstatus::Platziert ? z.platz.von : 0;
        s.teilnehmer.push_back(std::move(x));
    }
    return s;
}

// --- Bearbeiten -----------------------------------------------------------------------

const Serienpaar *findeSerienpaar(const Serienzusammenstellung &z, int id)
{
    for (const Serienpaar &p : z.paare)
        if (p.id == id)
            return &p;
    return nullptr;
}

std::string serienturnierName(const Serienturnier &t)
{
    return !t.ort.empty() ? t.ort : !t.titel.empty() ? t.titel : t.datum;
}

std::string fuegeSerienturnierHinzu(Serienzusammenstellung &z, Serienturnier t)
{
    for (const Serienturnier &x : z.turniere) {
        if (!t.vonHand() && ((x.datei == t.datei && x.turnierId == t.turnierId)
                             || (!t.turnierNummer.empty() && x.turnierNummer == t.turnierNummer)))
            return satz("%1 steht schon in der Zusammenstellung.", serienturnierName(t));
        if (t.abschluss && x.abschluss)
            return satz("Ein Abschlussturnier steht schon in der Wertung: %1.", serienturnierName(x));
    }
    if (!t.startgruppe.empty()) {
        if (!z.startgruppe.empty() && z.startgruppe != t.startgruppe)
            return satz("%1 gehört zu einer anderen Serie (%2 statt %3).", serienturnierName(t), t.startgruppe, z.startgruppe);
        z.startgruppe = t.startgruppe;
    }
    z.turniere.push_back(std::move(t));
    sortiere(z);
    ordnePaareZu(z);
    return {};
}

void aktualisiereSerienturnier(Serienzusammenstellung &z, std::size_t turnier, Serienturnier neu)
{
    if (turnier >= z.turniere.size())
        return;
    const Serienturnier &alt = z.turniere[turnier];
    neu.abschluss = alt.abschluss;
    for (Serienteilnehmer &x : neu.teilnehmer)
        for (const Serienteilnehmer &a : alt.teilnehmer)
            if (!a.starterId.empty() && !x.starterId.empty() ? a.starterId == x.starterId : a.startnummer == x.startnummer && a.name == x.name) {
                x.paarId = a.paarId;
                x.vonHand = a.vonHand;
            }
    z.turniere[turnier] = std::move(neu);
    sortiere(z);
    ordnePaareZu(z);
    raeumeAuf(z);
}

void entferneSerienturnier(Serienzusammenstellung &z, std::size_t turnier)
{
    if (turnier >= z.turniere.size())
        return;
    z.turniere.erase(z.turniere.begin() + static_cast<std::ptrdiff_t>(turnier));
    if (std::all_of(z.turniere.begin(), z.turniere.end(), [](const Serienturnier &t) { return t.startgruppe.empty(); }))
        z.startgruppe.clear();
    raeumeAuf(z);
}

void setzeAbschlussturnier(Serienzusammenstellung &z, std::size_t turnier, bool abschluss)
{
    for (std::size_t i = 0; i < z.turniere.size(); ++i)
        if (i == turnier)
            z.turniere[i].abschluss = abschluss;
        else if (abschluss)
            z.turniere[i].abschluss = false;
}

std::string setzeSerienzuordnung(Serienzusammenstellung &z, std::size_t turnier, std::size_t teilnehmer, int paarId)
{
    Serienturnier &t = z.turniere.at(turnier);
    Serienteilnehmer &x = t.teilnehmer.at(teilnehmer);
    if (paarId == x.paarId)
        return {};
    if (paarId == kNeuesSerienpaar) {
        z.paare.push_back({naechsteId(z), x.name, x.verein, x.starterId});
        paarId = z.paare.back().id;
    } else if (paarId != 0) {
        const Serienpaar *p = findeSerienpaar(z, paarId);
        if (!p)
            return satz("Dieses Paar gibt es nicht mehr.");
        if (teilnahme(t, paarId))
            return satz("%1 steht in diesem Turnier schon bei einem anderen Teilnehmer.", p->name);
    }
    x.paarId = paarId;
    x.vonHand = true;
    raeumeAuf(z);
    return {};
}

int neuesSerienpaar(Serienzusammenstellung &z, const std::string &name, const std::string &verein)
{
    z.paare.push_back({naechsteId(z), name, verein, {}, true});
    return z.paare.back().id;
}

std::string setzeSerienplatz(Serienzusammenstellung &z, std::size_t turnier, int paarId, const std::string &text)
{
    Serienturnier &t = z.turniere.at(turnier);
    const Serienpaar *p = findeSerienpaar(z, paarId);
    if (!t.vonHand() || !p)
        return satz("Nur Turniere, die von Hand ergänzt sind, lassen sich ändern.");
    // Die unverändert bestätigte Anzeige „(3. / 72)“ heißt weiter Platz 3.
    std::string s = vergleichsform(text);
    std::erase_if(s, [](char c) { return c == '(' || c == ')'; });
    s = s.substr(0, s.find('/'));
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    if (s.empty()) {
        std::erase_if(t.teilnehmer, [&](const Serienteilnehmer &x) { return x.paarId == paarId; });
        return {};
    }
    const bool dq = s == "d";
    if (!dq && (s.size() > 3 || s.find_first_not_of("0123456789") != std::string::npos || std::stoi(s) < 1))
        return satz("Bitte den Platz als ganze Zahl eingeben, bei Platzgleichheit den besseren, „D“ für disqualifiziert.");
    auto it = std::find_if(t.teilnehmer.begin(), t.teilnehmer.end(), [&](const Serienteilnehmer &x) { return x.paarId == paarId; });
    if (it == t.teilnehmer.end()) {
        Serienteilnehmer x;
        x.name = p->name;
        x.verein = p->verein;
        x.starterId = p->starterId;
        x.paarId = paarId;
        x.vonHand = true;
        it = t.teilnehmer.insert(t.teilnehmer.end(), std::move(x));
    }
    it->status = dq ? Serienstatus::Disqualifiziert : Serienstatus::Platziert;
    it->platz = dq ? 0 : std::stoi(s);
    return {};
}

// --- Auswerten ------------------------------------------------------------------------

int serienpunkte(const Serienregeln &r, int platz)
{
    if (platz < 1)
        return 0;
    const auto i = static_cast<std::size_t>(platz - 1);
    return i < r.punkte.size() ? r.punkte[i] : r.punkteDanach;
}

std::string serienzellenText(const Serienzelle &c)
{
    if (!c.teilgenommen)
        return {};
    const std::string s = (c.status == Serienstatus::Disqualifiziert ? "D" : std::to_string(c.platz) + ".") + " / " + std::to_string(c.punkte);
    return c.gestrichen ? "(" + s + ")" : s;
}

Serienwertung werteSerie(const Serienzusammenstellung &z)
{
    Serienwertung e;
    const std::size_t m = z.turniere.size();
    e.gewertet = z.regeln.teiler > 0 ? z.qualifikationen / z.regeln.teiler : 0;

    int qualifikationen = 0;
    const Serienturnier *abschluss = nullptr;
    std::set<std::string> jahre;
    std::string letzte; // Datum der letzten Qualifikation
    for (const Serienturnier &t : z.turniere) {
        if (t.abschluss) {
            abschluss = &t;
        } else {
            ++qualifikationen;
            letzte = std::max(letzte, t.datum);
        }
        if (t.datum.size() >= 4)
            jahre.insert(t.datum.substr(0, 4));
    }
    e.endgueltig = abschluss && qualifikationen == z.qualifikationen;

    for (const Serienpaar &p : z.paare) {
        if (p.ausserWertung)
            continue;
        Serienzeile zeile;
        zeile.paarId = p.id;
        zeile.zellen.resize(m);
        std::vector<Serienzelle *> quali;
        for (std::size_t i = 0; i < m; ++i) {
            const Serienteilnehmer *x = teilnahme(z.turniere[i], p.id);
            if (!x || x->status == Serienstatus::NichtAngetreten)
                continue;
            Serienzelle &c = zeile.zellen[i];
            c.teilgenommen = true;
            c.status = x->status;
            c.platz = x->platz;
            c.punkte = serienpunkte(z.regeln, x->platz) * (z.turniere[i].abschluss ? z.regeln.faktorAbschluss : 1);
            if (z.turniere[i].abschluss)
                zeile.summe += c.punkte;
            else
                quali.push_back(&c);
        }
        // Die besten zählen; bei gleichen Punkten bleibt das frühere Turnier stehen.
        std::stable_sort(quali.begin(), quali.end(), [](const Serienzelle *a, const Serienzelle *b) { return a->punkte > b->punkte; });
        for (std::size_t i = 0; i < quali.size(); ++i)
            if (static_cast<int>(i) < e.gewertet)
                zeile.summe += quali[i]->punkte;
            else
                quali[i]->gestrichen = true;
        e.zeilen.push_back(std::move(zeile));
    }
    std::stable_sort(e.zeilen.begin(), e.zeilen.end(), [](const Serienzeile &a, const Serienzeile &b) { return a.summe > b.summe; });
    for (std::size_t i = 0; i < e.zeilen.size();) {
        std::size_t j = i;
        while (j < e.zeilen.size() && e.zeilen[j].summe == e.zeilen[i].summe)
            ++j;
        if (e.zeilen[i].summe > 0) // ohne Punkte kein Platz
            for (std::size_t k = i; k < j; ++k)
                e.zeilen[k].platz = {static_cast<int>(i) + 1, static_cast<int>(j)};
        i = j;
    }

    // --- Hinweise
    if (!m)
        return e;
    if (qualifikationen < z.qualifikationen)
        e.hinweise.push_back(satz("Zwischenstand: %1 von %2 Qualifikationsturnieren. Es zählen die besten %3.", qualifikationen, z.qualifikationen, e.gewertet));
    else if (qualifikationen > z.qualifikationen)
        e.hinweise.push_back(satz("%1 Qualifikationsturniere in der Liste, vorgesehen sind %2. Bitte die Zahl prüfen: Davon hängt ab, wie viele Wertungen zählen.",
                                  qualifikationen, z.qualifikationen));
    else if (!abschluss)
        e.hinweise.push_back(satz("Alle %1 Qualifikationsturniere sind da, es zählen die besten %2. Das Abschlussturnier fehlt noch.", qualifikationen, e.gewertet));
    if (abschluss && !letzte.empty() && !abschluss->datum.empty() && abschluss->datum < letzte)
        e.hinweise.push_back(satz("Das Abschlussturnier %1 liegt vor einer Qualifikation. Bitte prüfen, ob das richtige Turnier doppelt zählt.",
                                  serienturnierName(*abschluss)));
    if (jahre.size() > 1)
        e.hinweise.push_back(satz("Die Turniere stammen aus mehreren Jahren."));
    std::set<std::string> gesehen, doppelt;
    for (const Serienpaar &p : z.paare)
        if (!p.ausserWertung && !gesehen.insert(vergleichsform(p.name)).second && doppelt.insert(vergleichsform(p.name)).second)
            e.hinweise.push_back(satz("%1 steht zweimal in der Wertung. Bitte die Zuordnung prüfen.", p.name));
    if (e.endgueltig && !e.zeilen.empty() && e.zeilen.front().summe > 0) {
        const Serienzeile &erster = e.zeilen.front();
        if (erster.platz.geteilt())
            e.hinweise.push_back(satz("Platz 1 ist geteilt (%1 Punkte). Die TSO nennt dafür keine Entscheidung.", erster.summe));
        else
            e.hinweise.push_back(satz("Seriensieger: %1 mit %2 Punkten.", findeSerienpaar(z, erster.paarId)->name, erster.summe));
    }
    return e;
}

} // namespace tz
