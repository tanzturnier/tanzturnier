#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <list>
#include <mutex>
#include <shared_mutex>

namespace tz {

namespace {

std::list<Regelwerk> &katalog()
{
    static std::list<Regelwerk> k; // list: Verweise bleiben beim Entfernen gültig
    return k;
}

std::shared_mutex &sperre()
{
    static std::shared_mutex m;
    return m;
}
thread_local int aenderungstiefe = 0;

bool passt(const Regelwerk &r, Verband v, const std::string &kennung)
{
    Verband rv;
    return verbandAusKennung(r.verband, rv) && rv == v && r.fassung == kennung;
}

} // namespace

Regelkataloglesung::Regelkataloglesung() { sperre().lock_shared(); }
Regelkataloglesung::~Regelkataloglesung() { sperre().unlock_shared(); }

Regelkatalogaenderung::Regelkatalogaenderung()
{
    if (aenderungstiefe++ == 0)
        sperre().lock();
}
Regelkatalogaenderung::~Regelkatalogaenderung()
{
    if (--aenderungstiefe == 0)
        sperre().unlock();
}

const char *verbandKennung(Verband v)
{
    switch (v) {
    case Verband::DTV: return "DTV";
    case Verband::WDSF: return "WDSF";
    case Verband::TAF: return "TAF";
    }
    return "";
}

bool verbandAusKennung(const std::string &s, Verband &v)
{
    if (s == "DTV")
        v = Verband::DTV;
    else if (s == "WDSF")
        v = Verband::WDSF;
    else if (s == "TAF")
        v = Verband::TAF;
    else
        return false;
    return true;
}

const Fassungsfelder &fassungsfelder(Verband v)
{
    using F = Regelwerksfassung;
    static const Fassungsfelder dtv{"tso", &F::tso, &F::tsoPruefsumme, &F::tsoInhalt, &F::tsoMitgeliefert, &F::tsoEinbettungFehler, &F::tsoEinbettungHinweis};
    static const Fassungsfelder wdsf{"wdsf", &F::wdsf, &F::wdsfPruefsumme, &F::wdsfInhalt, &F::wdsfMitgeliefert, &F::wdsfEinbettungFehler, &F::wdsfEinbettungHinweis};
    static const Fassungsfelder taf{"taf", &F::taf, &F::tafPruefsumme, &F::tafInhalt, &F::tafMitgeliefert, &F::tafEinbettungFehler, &F::tafEinbettungHinweis};
    switch (v) {
    case Verband::DTV: break;
    case Verband::WDSF: return wdsf;
    case Verband::TAF: return taf;
    }
    return dtv;
}

namespace {

bool schonBekannt(const Regelwerk &r, Verband v)
{
    return !r.pruefsumme.empty()
           && std::any_of(katalog().begin(), katalog().end(),
                          [&](const Regelwerk &a) { return a.pruefsumme == r.pruefsumme && passt(a, v, r.fassung); });
}

// Was gegen die Anmeldung neben den mitgelieferten Fassungen spricht; leer = nichts.
std::string widerspruch(const Regelwerk &r, Verband v)
{
    for (const Regelwerk &a : katalog()) {
        if (a.herkunft != Regelherkunft::Mitgeliefert)
            continue;
        if (r.herkunft == Regelherkunft::Eigen && passt(a, v, r.fassung))
            return satz("Die Kennung „%1“ gehört zu einer mitgelieferten Fassung (%2) und darf nicht überdeckt werden.", r.fassung,
                        a.anzeigename);
        // Die Vorgabe aus dem Datum hängt allein an gültigAb: zwei
        // mitgelieferte Fassungen eines Verbands dürfen nicht am selben Tag beginnen.
        Verband av;
        if (r.herkunft == Regelherkunft::Mitgeliefert && verbandAusKennung(a.verband, av) && av == v && a.fassung != r.fassung
            && a.gueltigAb == r.gueltigAb)
            return satz("Fassung „%1“ beginnt am selben Tag (%2) wie „%3“; gueltigAb muss je Verband eindeutig sein.", r.fassung,
                        (r.gueltigAb.empty() ? satz("ohne gueltigAb") : r.gueltigAb), a.fassung);
    }
    return {};
}

} // namespace

bool registriereRegelwerk(Regelwerk r, std::string *fehler)
{
    const Regelkatalogaenderung aenderung;
    r.bildeVarianten(); // Herkunft und Prüfsumme stehen jetzt fest
    Verband v;
    if (!verbandAusKennung(r.verband, v)) {
        if (fehler)
            *fehler = satz("unbekannter Verband „%1“", r.verband);
        return false;
    }
    auto &k = katalog();
    if (r.herkunft == Regelherkunft::Eingebettet) {
        if (!schonBekannt(r, v))
            k.push_back(std::move(r));
        return true;
    }
    if (std::string grund = widerspruch(r, v); !grund.empty()) {
        if (fehler)
            *fehler = std::move(grund);
        return false;
    }
    k.remove_if([&](const Regelwerk &a) { return a.herkunft == r.herkunft && passt(a, v, r.fassung); });
    if (r.herkunft == Regelherkunft::Mitgeliefert) // mitgelieferte gehen vor
        k.remove_if([&](const Regelwerk &a) { return a.herkunft == Regelherkunft::Eigen && passt(a, v, r.fassung); });
    k.push_back(std::move(r));
    return true;
}

void entferneRegelwerke(Regelherkunft herkunft)
{
    const Regelkatalogaenderung aenderung;
    katalog().remove_if([&](const Regelwerk &a) { return a.herkunft == herkunft; });
}

std::vector<const Regelwerk *> angemeldeteRegelwerke()
{
    std::vector<const Regelwerk *> l;
    for (const Regelwerk &r : katalog())
        if (r.herkunft != Regelherkunft::Eingebettet)
            l.push_back(&r);
    std::stable_sort(l.begin(), l.end(), [](const Regelwerk *a, const Regelwerk *b) {
        if (a->verband != b->verband)
            return a->verband < b->verband;
        if (a->gueltigAb != b->gueltigAb)
            return a->gueltigAb < b->gueltigAb;
        return a->fassung < b->fassung;
    });
    return l;
}

std::vector<Regelfassung> regelfassungen()
{
    std::vector<Regelfassung> l;
    for (const Regelwerk *r : angemeldeteRegelwerke()) {
        Regelfassung f;
        verbandAusKennung(r->verband, f.verband);
        f.kennung = r->fassung;
        f.name = r->anzeigename.empty() ? r->fassung : r->anzeigename;
        f.gueltigAb = r->gueltigAb;
        f.gueltigBis = r->gueltigBis;
        f.herkunft = r->herkunft;
        f.basiertAuf = r->basiertAuf;
        l.push_back(std::move(f));
    }
    return l;
}

const Regelwerk *findeRegelwerk(Verband verband, const std::string &kennung, const std::string &pruefsumme)
{
    if (!pruefsumme.empty())
        for (const Regelwerk &r : katalog())
            if (r.pruefsumme == pruefsumme && passt(r, verband, kennung))
                return &r;
    for (const Regelwerk &r : katalog())
        if (r.herkunft != Regelherkunft::Eingebettet && passt(r, verband, kennung))
            return &r;
    return nullptr;
}

bool fassungBekannt(Verband verband, const std::string &kennung)
{
    return findeRegelwerk(verband, kennung) != nullptr;
}

std::string neuesteFassung(Verband verband)
{
    std::string n;
    for (const Regelfassung &f : regelfassungen())
        if (f.verband == verband && f.herkunft == Regelherkunft::Mitgeliefert)
            n = f.kennung; // aufsteigend nach gültigAb
    return n;
}

Fassungswahl waehleFassungFuerDatum(Verband verband, const std::string &datum)
{
    Fassungswahl w;
    std::vector<Regelfassung> l; // aufsteigend nach gültigAb
    for (const Regelfassung &f : regelfassungen())
        if (f.verband == verband && f.herkunft == Regelherkunft::Mitgeliefert)
            l.push_back(f);
    if (l.empty())
        return w;
    if (datum.size() < 10) {
        w.kennung = l.back().kennung;
        return w;
    }
    const std::string tag = datum.substr(0, 10);
    // Tagesgenau nach gültigAb (mehrere Fassungen je Jahr möglich): es gilt die
    // zuletzt begonnene Fassung. Eine Fassung endet spätestens mit dem Beginn
    // der nächsten; bei Überlappung (gültigBis nach diesem Beginn) gewinnt also
    // das spätere gültigAb (der Lader warnt, pruefeFassungsfolge).
    const Regelfassung *letzte = nullptr;
    for (const Regelfassung &f : l)
        if (f.gueltigAb.empty() || f.gueltigAb <= tag)
            letzte = &f;
    if (letzte && (letzte->gueltigBis.empty() || tag <= letzte->gueltigBis)) {
        w.kennung = letzte->kennung;
        return w;
    }
    // Keine Fassung deckt das Datum ab: die zuletzt begonnene (nach dem Ende
    // der jüngsten oder in einer Lücke), sonst die älteste.
    const std::string anzeige = tag.substr(8, 2) + "." + tag.substr(5, 2) + "." + tag.substr(0, 4);
    w.ersatz = true;
    if (letzte) {
        w.kennung = letzte->kennung;
        w.hinweis = satz("Für den %1 liegt keine eigene Fassung vor; es gilt die letzte vorhandene: %2.", anzeige, letzte->name);
    } else {
        w.kennung = l.front().kennung;
        w.hinweis = satz("Für den %1 liegt keine Fassung vor; es gilt die älteste vorhandene: %2.", anzeige, l.front().name);
    }
    return w;
}

std::vector<std::string> pruefeFassungsfolge()
{
    std::vector<std::string> w;
    const std::vector<Regelfassung> l = regelfassungen(); // je Verband aufsteigend nach gültigAb
    for (std::size_t i = 0; i + 1 < l.size(); ++i) {
        const Regelfassung &a = l[i];
        if (a.herkunft != Regelherkunft::Mitgeliefert)
            continue;
        for (std::size_t j = i + 1; j < l.size(); ++j) {
            const Regelfassung &b = l[j];
            if (b.verband != a.verband || b.herkunft != Regelherkunft::Mitgeliefert)
                continue;
            // Ohne gueltigBis endet eine Fassung stillschweigend mit dem Beginn der nächsten.
            if (!a.gueltigBis.empty() && a.gueltigBis >= b.gueltigAb)
                w.push_back(satz("%1 „%2“ gilt laut gueltigBis %3 über den Beginn von „%4“ (%5) hinaus; ab diesem Tag gilt „%6“.",
                                 std::string(verbandKennung(a.verband)), a.kennung, a.gueltigBis, b.kennung, b.gueltigAb,
                                 b.kennung));
            break; // nur die unmittelbar folgende Fassung
        }
    }
    return w;
}

std::string fassungFuerDatum(Verband verband, const std::string &datum)
{
    return waehleFassungFuerDatum(verband, datum).kennung;
}

std::string fassungsName(Verband verband, const std::string &kennung)
{
    const Regelwerk *r = findeRegelwerk(verband, kennung);
    return r && !r->anzeigename.empty() ? r->anzeigename : kennung;
}

std::string bezugsdatum(const Veranstaltung &v)
{
    if (v.datumVon.size() >= 10)
        return v.datumVon;
    std::string frueh;
    for (const Turnier &t : v.turniere)
        if (t.datum.size() >= 10 && (frueh.empty() || t.datum < frueh))
            frueh = t.datum;
    return frueh;
}

void belegeRegelwerkVor(Veranstaltung &v)
{
    const std::string d = bezugsdatum(v);
    for (const Verband verband : verbaendeDerVeranstaltung(v))
        if (std::string &k = v.regelwerk.*fassungsfelder(verband).kennung; k.empty())
            k = fassungFuerDatum(verband, d);
}

std::string fassungDerVeranstaltung(const Veranstaltung &v, Verband verband)
{
    const std::string &k = v.regelwerk.*fassungsfelder(verband).kennung;
    if (!k.empty())
        return k;
    std::string f = fassungFuerDatum(verband, bezugsdatum(v));
    if (f.empty() && verband == Verband::TAF) // nur eigene Fassungen geladen: die jüngste
        for (const Regelfassung &x : regelfassungen())
            if (x.verband == verband)
                f = x.kennung;
    return f;
}

std::string tsoFassung(const Veranstaltung &v) { return fassungDerVeranstaltung(v, Verband::DTV); }
std::string wdsfFassung(const Veranstaltung &v) { return fassungDerVeranstaltung(v, Verband::WDSF); }

std::vector<Verband> verbaendeDerVeranstaltung(const Veranstaltung &v)
{
    std::vector<Verband> l{Verband::DTV, Verband::WDSF};
    if (std::any_of(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) { return verbandDesTurniers(t) == Verband::TAF; }))
        l.push_back(Verband::TAF);
    return l;
}

bool fassungsgrenze(const std::string &datumAlt, const std::string &datumNeu)
{
    return fassungFuerDatum(Verband::DTV, datumAlt) != fassungFuerDatum(Verband::DTV, datumNeu);
}

namespace {
std::string nummer(const std::string &dtv, const std::string &wdsf, const Turnier &t)
{
    const Verband verband = verbandDesTurniers(t);
    if (verband == Verband::TAF)
        return {}; // DTV-ID und MIN sagen dort nichts
    const bool w = verband == Verband::WDSF;
    const std::string &erste = w ? wdsf : dtv, &zweite = w ? dtv : wdsf;
    return erste.empty() ? zweite : erste;
}
} // namespace

std::string verbandsnummer(const Wertungsrichter &w, const Turnier &t) { return nummer(w.verbandsId, w.wdsfId, t); }
std::string verbandsnummer(const Funktionaer &f, const Turnier &t) { return nummer(f.verbandsId, f.wdsfId, t); }

Verband verbandDesTurniers(const Turnier &t)
{
    if (t.verband == "TAF") // geht vor: Die Zulassung ist Freitext
        return Verband::TAF;
    auto wdsf = [](const std::string &s) { return s.rfind("WDSF", 0) == 0; };
    return wdsf(t.turnierform) || wdsf(t.zulassung) ? Verband::WDSF : Verband::DTV;
}

bool meldetAnEsv(const Turnier &t)
{
    const Verband verband = verbandDesTurniers(t);
    return (verband == Verband::DTV || (t.ausEsv && verband == Verband::WDSF)) && !istBreitensportwettbewerb(t);
}

std::string leiterbezeichnung(const Turnier &t)
{
    return verbandDesTurniers(t) == Verband::TAF ? SATZTEXT("Supervisor") : SATZTEXT("Turnierleiter");
}

bool nurTurnierleiterAlsBeisitzer(const Turnier &t)
{
    const std::vector<int> &b = t.rollen.beisitzerIds;
    return beisitzerVorgesehen(t) && !b.empty() && std::all_of(b.begin(), b.end(), [&t](int id) { return id == t.rollen.turnierleiterId; });
}

bool beisitzerVorgesehen(const Turnier &t) { return verbandDesTurniers(t) == Verband::DTV; }

TurnierRegelwerk regelwerkDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    TurnierRegelwerk r;
    r.verband = verbandDesTurniers(t);
    r.fassung = fassungDerVeranstaltung(v, r.verband);
    const Regelwerk &rw = regelnDesTurniers(v, t);
    r.name = rw.fehlt ? fassungsName(r.verband, r.fassung) : regelwerkAnzeige(rw);
    return r;
}

const Regelwerk &regelnDerVeranstaltung(const Veranstaltung &v, Verband verband)
{
    const std::string kennung = fassungDerVeranstaltung(v, verband);
    const std::string &summe = v.regelwerk.*fassungsfelder(verband).pruefsumme;
    if (const Regelwerk *r = findeRegelwerk(verband, kennung, summe))
        return *r;
    // Platzhalter je Verband/Kennung, damit Verweise gültig bleiben.
    static std::list<Regelwerk> platzhalter;
    static std::mutex m; // auch ein Arbeits-Thread kann hier einen anlegen
    const std::lock_guard<std::mutex> l(m);
    for (const Regelwerk &p : platzhalter)
        if (p.verband == verbandKennung(verband) && p.fassung == kennung)
            return p;
    Regelwerk p;
    p.verband = verbandKennung(verband);
    p.fassung = kennung;
    p.anzeigename = kennung;
    p.fehlt = true;
    platzhalter.push_back(std::move(p));
    return platzhalter.back();
}

const Regelwerk &regelnDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    return regelnDerVeranstaltung(v, verbandDesTurniers(t)).fuerWettbewerbsart(t.wettbewerbsart);
}

std::string regelwerkFehlt(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    if (!r.fehlt)
        return {};
    return satz("Regelwerk %1 „%2“ ist nicht geladen; ohne Regelwerk rechnet das Programm nicht weiter.", r.verband,
                (r.fassung.empty() ? "?" : r.fassung));
}

namespace {
std::string nameOderKennung(const Regelwerk &r) { return r.anzeigename.empty() ? r.fassung : r.anzeigename; }
std::string eigenerName(const Regelwerk &r)
{
    Verband v = Verband::DTV;
    verbandAusKennung(r.verband, v);
    return r.basiertAuf.empty() ? nameOderKennung(r) : satz("%1 (Basis %2)", nameOderKennung(r), fassungsName(v, r.basiertAuf));
}
} // namespace

std::string regelwerkAnzeige(const Regelwerk &r)
{
    return r.eigen() ? satz("angepasstes Regelwerk %1", eigenerName(r)) : nameOderKennung(r);
}

std::string regelwerkVermerk(const Regelwerk &r)
{
    if (r.verband == "TAF")
        return satz("ausgewertet mit Regeldatei %1", nameOderKennung(r));
    return r.eigen() ? satz("nach angepasstem Regelwerk %1", eigenerName(r)) : satz("nach %1", regelwerkAnzeige(r));
}

std::string regelwerkVermerk(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    if (r.fehlt && verbandDesTurniers(t) == Verband::TAF)
        return satz("Regeldatei des TAF nicht geladen");
    if (r.fehlt)
        return satz("nach %1 (nicht geladen)", regelwerkDesTurniers(v, t).name);
    return regelwerkVermerk(r);
}

bool mitgelieferteFassung(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    return !r.fehlt && !r.eigen();
}

std::vector<Regelstandabweichung> pruefeRegelstand(const Veranstaltung &v)
{
    std::vector<Regelstandabweichung> l;
    for (const Verband verband : verbaendeDerVeranstaltung(v)) {
        const Fassungsfelder &feld = fassungsfelder(verband);
        const std::string &summe = v.regelwerk.*feld.pruefsumme;
        const std::string kennung = fassungDerVeranstaltung(v, verband);
        const Regelwerk *installiert = findeRegelwerk(verband, kennung);
        if (summe.empty() || !installiert || installiert->pruefsumme == summe)
            continue;
        Regelstandabweichung a;
        a.verband = verband;
        a.kennung = kennung;
        a.name = installiert->anzeigename.empty() ? kennung : installiert->anzeigename;
        a.installiert = installiert;
        a.einbettungFehler = v.regelwerk.*feld.einbettungFehler;
        const Regelwerk *gespeichert = findeRegelwerk(verband, kennung, summe);
        if (gespeichert && gespeichert != installiert) {
            a.gespeichert = gespeichert;
            const bool gleich = !gespeichert->pruefsummeRechengrundlage.empty()
                                && gespeichert->pruefsummeRechengrundlage == installiert->pruefsummeRechengrundlage;
            a.art = gleich ? Standabweichung::NurTexte : Standabweichung::GespeicherterStand;
        }
        l.push_back(std::move(a));
    }
    return l;
}

std::string regelwerkDatei(Verband verband, const std::string &kennung)
{
    switch (verband) {
    case Verband::DTV: break;
    case Verband::WDSF: return "wdsf-" + kennung + ".json";
    case Verband::TAF: return "taf-" + kennung + ".json";
    }
    return "dtv-tso-" + kennung + ".json";
}

} // namespace tz
