#include "kern/startbuch.h"
#include "kern/satz.h"

#include "kern/regelfassung.h"
#include "kern/stammdaten.h"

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

bool hatStartbuchbezug(const Veranstaltung &v, const Turnier &t)
{
    (void)v;
    if (verbandDesTurniers(t) != Verband::DTV)
        return false;
    if (aufstiegsTurnierart(t.turnierart).empty() || aufstiegsStartgruppe(t.startgruppe).empty())
        return false;
    const std::string klasse = gross(t.startklasse);
    if (klasse.empty() || klasse == "BSW")
        return false;
    for (const std::string *feld : {&t.wettbewerbsart, &t.titel, &t.turnierform})
        if (enthaelt(*feld, "formation") || enthaelt(*feld, "breitensport"))
            return false;
    return true;
}

Startbuchpruefung pruefeStartbuch(const Veranstaltung &v, const Checkinbereich &b, int starterId,
                                  const Aufstiegstabellenwahl &tabelle)
{
    Startbuchpruefung p;
    const Starter *starter = findeStarter(v, starterId);
    if (!starter || starter->art != StarterArt::Paar)
        return p;
    for (const Checkinzeile &z : meldungenZumCheckin(v, b, starterId)) {
        const Turnier &t = v.turniere[static_cast<std::size_t>(z.turnier)];
        if (!hatStartbuchbezug(v, t))
            continue;
        const std::string art = aufstiegsTurnierart(t.turnierart);
        auto s = std::find_if(p.sektionen.begin(), p.sektionen.end(),
                              [&](const Startbuchsektion &x) { return x.turnierart == art; });
        if (s == p.sektionen.end()) {
            Startbuchsektion neu;
            neu.turnierart = art;
            for (const Startbuchstand &st : starter->startbuch)
                if (aufstiegsTurnierart(st.turnierart) == art && !st.startklasse.empty()) {
                    neu.daten = true;
                    neu.stand = st;
                    break;
                }
            p.sektionen.push_back(neu);
            s = p.sektionen.end() - 1;
        }
        s->turniere.push_back(z.turnier);
        // Mittanzende Sieger und Aufsteiger tanzen regulär in einer anderen Klasse.
        const Meldung *m = meldungVon(t, starterId);
        const bool regulaer = !m || m->sonderstart == Sonderstart::Keine;
        const std::string klasse = gross(t.startklasse);
        if (regulaer && s->gemeldeteKlasse.find(klasse) == std::string::npos)
            s->gemeldeteKlasse += (s->gemeldeteKlasse.empty() ? "" : "/") + klasse;
        if (s->grenzePunkte < 0 && s->grenzePlatzierungen < 0 && regulaer)
            grenzeAusTabelle(v, t, tabelle, *s);
        if (!s->daten) {
            s->hinweis = Startbuchhinweis::KeineDaten;
        } else if (regulaer && klasse != gross(s->stand.startklasse)) {
            s->hinweis = std::max(s->hinweis, Startbuchhinweis::KlasseWeichtAb);
        }
    }
    for (Startbuchsektion &s : p.sektionen) {
        if (s.daten && s.grenzePunkte < 0 && s.grenzePlatzierungen < 0
            && (s.stand.zielPunkte >= 0 || s.stand.zielPlatzierungen >= 0)) {
            s.grenzePunkte = s.stand.zielPunkte;
            s.grenzePlatzierungen = s.stand.zielPlatzierungen;
            s.grenzeBisPlatz = s.stand.platzierungBis;
            s.grenzeQuelle = s.stand.quelle.empty() ? satz("laut Buchdaten") : s.stand.quelle;
        }
        if (s.daten && s.hinweis == Startbuchhinweis::Keiner
            && aufstiegsgrenzeErreicht(s.stand.punkte, s.stand.platzierungen, s.grenzePunkte, s.grenzePlatzierungen)
                   == Dreiwert::Ja)
            s.hinweis = Startbuchhinweis::AufstiegErfuellt;
        p.dringendster = std::max(p.dringendster, s.hinweis);
    }
    return p;
}

std::vector<int> abweichendeKlassen(const Veranstaltung &v, const Turnier &t)
{
    std::vector<int> r;
    if (!hatStartbuchbezug(v, t))
        return r;
    const std::string art = aufstiegsTurnierart(t.turnierart);
    for (const Meldung &m : t.meldungen) {
        if (m.status == Meldestatus::Abgemeldet || m.anwesenheit == Anwesenheit::FehltEntschuldigt
            || m.anwesenheit == Anwesenheit::FehltUnentschuldigt || m.sonderstart != Sonderstart::Keine)
            continue;
        const Starter *s = findeStarter(v, m.starterId);
        if (!s || s->art != StarterArt::Paar)
            continue;
        const auto b = std::find_if(s->startbuch.begin(), s->startbuch.end(), [&](const Startbuchstand &x) {
            return aufstiegsTurnierart(x.turnierart) == art && !x.startklasse.empty();
        });
        if (b != s->startbuch.end() && gross(b->startklasse) != gross(t.startklasse))
            r.push_back(m.startnummer);
    }
    std::sort(r.begin(), r.end());
    return r;
}

} // namespace tz
