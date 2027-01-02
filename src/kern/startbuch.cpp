#include "kern/startbuch.h"
#include "kern/satz.h"

#include "kern/regelfassung.h"
#include "kern/kombiniert.h"
#include "kern/stammdaten.h"
#include "kern/startbuchpunkte.h"

#include <algorithm>
#include <cctype>

namespace tz {

namespace {

std::string gross(std::string s)
{
    std::string r;
    for (char c : s)
        if (!std::isspace(static_cast<unsigned char>(c)))
            r += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

bool enthaelt(const std::string &text, const char *teil)
{
    std::string k = text;
    for (char &c : k)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return k.find(teil) != std::string::npos;
}

std::string tagVon(const Turnier &t) { return t.datum.substr(0, std::min<std::size_t>(10, t.datum.size())); }

// Grenze aus der Aufstiegstabelle des Regelwerks, wenn sie für den Turniertag gilt.
bool grenzeAusTabelle(const Veranstaltung &v, const Turnier &t, const Aufstiegstabellenwahl &wahl, Startbuchsektion &s)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    if (!r.fuerArt.empty())
        return false; // die Tabelle gilt für Paare (Anhang 5 zu F I)
    if (!wahl || r.fehlt || r.regeln.schalter.aufstiegstabelle.empty())
        return false;
    const Aufstiegstabelle *tab = wahl(r.regeln.schalter.aufstiegstabelle);
    if (!tab || (!tab->gueltigBis.empty() && !tagVon(t).empty() && tagVon(t) > tab->gueltigBis))
        return false;
    const Aufstiegsregel *regel =
        tab->regel(aufstiegsStartgruppe(t.startgruppe), aufstiegsTurnierart(t.turnierart), gross(t.startklasse));
    if (!regel)
        return false;
    s.grenzePunkte = regel->punkte;
    s.grenzePlatzierungen = regel->platzierungen;
    s.grenzeBisPlatz = regel->bisPlatz;
    s.grenzeQuelle = satz("%1, Aufstiegstabelle Stand %2", regelwerkAnzeige(r), tab->stand);
    return true;
}

} // namespace

const char *startbuchhinweisText(Startbuchhinweis h)
{
    switch (h) {
    case Startbuchhinweis::KeineDaten: return SATZTEXT("Keine Buchdaten vorhanden – Startbuch vorlegen lassen.");
    case Startbuchhinweis::KlasseWeichtAb: return SATZTEXT("Gemeldete Klasse weicht von der Klasse laut Buchdaten ab.");
    case Startbuchhinweis::AufstiegErfuellt: return SATZTEXT("Aufstiegsbedingungen laut Buchdaten bereits erfüllt.");
    case Startbuchhinweis::Keiner: break;
    }
    return "";
}

bool klasseGehoertZum(const Veranstaltung &v, const Turnier &t, const std::string &startklasse)
{
    if (gross(startklasse) == gross(t.startklasse))
        return true;
    const Wettbewerbsart *w = regelnDesTurniers(v, t).wettbewerbsart(t.wettbewerbsart);
    if (!w)
        return false;
    // Zusätzliche Startgruppen (F I 1.4): Die Klassen der Gruppe tanzen zusammen (2.1, „A&S“).
    if (w->istZusatzgruppe(t.startgruppe) && w->klasseZulaessig(t.startgruppe, gross(startklasse), t.turnierart))
        return true;
    // Einzeltanzwettbewerb: D-Klasse im Paso Doble und Wiener Walzer (F I 4.9.4, F III 73.5.4).
    if (const Turnierform *f = w->turnierform(t.turnierform); f && t.taenze.size() == 1)
        for (const WeitereStarter &x : f->weitereStarter)
            if (x.klasse == gross(startklasse) && x.turnierart == t.turnierart && x.tanz == t.taenze.front())
                return true;
    const auto l = w->einzelklassen(t.startklasse);
    return std::any_of(l.begin(), l.end(), [&](const std::string &k) { return gross(k) == gross(startklasse); });
}

bool hatStartbuchbezug(const Veranstaltung &v, const Turnier &t)
{
    if (verbandDesTurniers(t) != Verband::DTV)
        return false;
    if (aufstiegsTurnierart(t.turnierart).empty())
        return false;
    // Startgruppen ohne Aufstiegstabelle („Unter 8“, „Junioren I/II“, „Unter 21“): was das Regelwerk führt.
    const Regelwerk &r = regelnDesTurniers(v, t);
    const Wettbewerbsart *w = r.wettbewerbsart(t.wettbewerbsart);
    if (aufstiegsStartgruppe(t.startgruppe).empty()
        && !(w && std::find(w->startgruppen.begin(), w->startgruppen.end(), t.startgruppe) != w->startgruppen.end()))
        return false;
    const std::string klasse = gross(t.startklasse);
    if (klasse.empty() || klasse == "BSW" || istBreitensportwettbewerb(t))
        return false;
    for (const std::string *feld : {&t.wettbewerbsart, &t.titel, &t.turnierform})
        if (enthaelt(*feld, "formation") || enthaelt(*feld, "breitensport"))
            return false;
    return true;
}

namespace {

Startbuchsektion neueSektion(const Starter &starter, const std::string &art)
{
    Startbuchsektion neu;
    neu.turnierart = art;
    const auto st = std::find_if(starter.startbuch.begin(), starter.startbuch.end(), [&](const Startbuchstand &x) {
        return aufstiegsTurnierart(x.turnierart) == art && !x.startklasse.empty();
    });
    if (st != starter.startbuch.end()) {
        neu.daten = true;
        neu.stand = *st;
    }
    return neu;
}

bool ohneGrenze(const Startbuchsektion &s) { return s.grenzePunkte < 0 && s.grenzePlatzierungen < 0; }

void nimmTurnier(Startbuchsektion &s, const Veranstaltung &v, int turnier, int starterId, const Aufstiegstabellenwahl &tabelle)
{
    const Turnier &t = v.turniere[static_cast<std::size_t>(turnier)];
    s.turniere.push_back(turnier);
    // Mittanzende Sieger und Aufsteiger tanzen regulär in einer anderen Klasse.
    const Meldung *m = meldungVon(t, starterId);
    const bool regulaer = !m || m->sonderstart == Sonderstart::Keine;
    const std::string klasse = gross(t.startklasse);
    if (regulaer && s.gemeldeteKlasse.find(klasse) == std::string::npos)
        s.gemeldeteKlasse += (s.gemeldeteKlasse.empty() ? "" : "/") + klasse;
    if (ohneGrenze(s) && regulaer)
        grenzeAusTabelle(v, t, tabelle, s);
    if (!s.daten)
        s.hinweis = Startbuchhinweis::KeineDaten;
    else if (regulaer && !klasseGehoertZum(v, t, s.stand.startklasse))
        s.hinweis = std::max(s.hinweis, Startbuchhinweis::KlasseWeichtAb);
}

// Ohne Grenze aus der Tabelle gilt die laut Buchdaten; damit prüfen, ob der Aufstieg schon erfüllt ist.
void pruefeGrenze(Startbuchsektion &s)
{
    if (!s.daten)
        return;
    if (ohneGrenze(s) && (s.stand.zielPunkte >= 0 || s.stand.zielPlatzierungen >= 0)) {
        s.grenzePunkte = s.stand.zielPunkte;
        s.grenzePlatzierungen = s.stand.zielPlatzierungen;
        s.grenzeBisPlatz = s.stand.platzierungBis;
        s.grenzeQuelle = s.stand.quelle.empty() ? satz("laut Buchdaten") : s.stand.quelle;
    }
    if (s.hinweis == Startbuchhinweis::Keiner
        && aufstiegsgrenzeErreicht(s.stand.punkte, s.stand.platzierungen, s.grenzePunkte, s.grenzePlatzierungen)
               == Dreiwert::Ja)
        s.hinweis = Startbuchhinweis::AufstiegErfuellt;
}

} // namespace

Startbuchpruefung pruefeStartbuch(const Veranstaltung &v, const Checkinbereich &b, int starterId,
                                  const Aufstiegstabellenwahl &tabelle)
{
    Startbuchpruefung p;
    const Starter *starter = findeStarter(v, starterId);
    if (!starter || starter->art == StarterArt::Team)
        return p;
    for (const Checkinzeile &z : meldungenZumCheckin(v, b, starterId)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(z.turnier)];
        if (!hatStartbuchbezug(v, t))
            continue;
        const std::string art = aufstiegsTurnierart(t.turnierart);
        auto s = std::find_if(p.sektionen.begin(), p.sektionen.end(),
                              [&](const Startbuchsektion &x) { return x.turnierart == art; });
        if (s == p.sektionen.end())
            s = p.sektionen.insert(s, neueSektion(*starter, art));
        nimmTurnier(*s, v, z.turnier, starterId, tabelle);
    }
    for (Startbuchsektion &s : p.sektionen) {
        pruefeGrenze(s);
        p.dringendster = std::max(p.dringendster, s.hinweis);
    }
    return p;
}

// Gemeinsam getanzt: Klasse und Gruppe stehen am Turnier, für das das Paar gemeldet hat (KO-5).
static const Turnier &meldeturnier(const Veranstaltung &v, const Turnier &t, const Meldung &m)
{
    const auto u = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &x) { return x.id == ursprungDerMeldung(t, m); });
    return u != v.turniere.end() ? *u : t;
}

std::vector<int> abweichendeKlassen(const Veranstaltung &v, const Turnier &t)
{
    std::vector<int> r;
    if (const Startbuchregel *regel = startbuchregel(v, t); regel && mitStartbuch(*regel, t)) {
        for (const Meldung &m : t.meldungen) {
            if (m.status == Meldestatus::Abgemeldet || m.anwesenheit == Anwesenheit::FehltEntschuldigt
                || m.anwesenheit == Anwesenheit::FehltUnentschuldigt)
                continue;
            const Starter *s = findeStarter(v, m.starterId);
            const Turnier &u = meldeturnier(v, t, m);
            if (s && std::any_of(s->startbuch.begin(), s->startbuch.end(), [&](const Startbuchstand &b) {
                    return b.turnierart == u.wettbewerbsart && b.startgruppe == u.startgruppe && !b.startklasse.empty() && b.startklasse != u.startklasse;
                }))
                r.push_back(m.startnummer);
        }
        std::sort(r.begin(), r.end());
        return r;
    }
    if (!hatStartbuchbezug(v, t))
        return r;
    const std::string art = aufstiegsTurnierart(t.turnierart);
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet || m.anwesenheit == Anwesenheit::FehltEntschuldigt
            || m.anwesenheit == Anwesenheit::FehltUnentschuldigt || m.sonderstart != Sonderstart::Keine)
            continue;
        const Starter *s = findeStarter(v, m.starterId);
        if (!s || s->art == StarterArt::Team)
            continue;
        const auto b = std::find_if(s->startbuch.begin(), s->startbuch.end(), [&](const Startbuchstand &x) {
            return aufstiegsTurnierart(x.turnierart) == art && !x.startklasse.empty();
        });
        if (b != s->startbuch.end() && !klasseGehoertZum(v, meldeturnier(v, t, m), b->startklasse))
            r.push_back(m.startnummer);
    }
    std::sort(r.begin(), r.end());
    return r;
}

} // namespace tz
