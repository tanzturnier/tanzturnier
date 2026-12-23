#include "kern/regelfassung.h"

#include <algorithm>
#include <list>

namespace tz {

namespace {

std::list<Regelwerk> &katalog()
{
    static std::list<Regelwerk> k; // list: Verweise bleiben beim Entfernen gültig
    return k;
}

bool passt(const Regelwerk &r, Verband v, const std::string &kennung)
{
    Verband rv;
    return verbandAusKennung(r.verband, rv) && rv == v && r.fassung == kennung;
}

} // namespace

const char *verbandKennung(Verband v)
{
    return v == Verband::WDSF ? "WDSF" : "DTV";
}

bool verbandAusKennung(const std::string &s, Verband &v)
{
    if (s == "DTV")
        v = Verband::DTV;
    else if (s == "WDSF")
        v = Verband::WDSF;
    else
        return false;
    return true;
}

bool registriereRegelwerk(Regelwerk r, std::string *fehler)
{
    Verband v;
    if (!verbandAusKennung(r.verband, v)) {
        if (fehler)
            *fehler = "unbekannter Verband „" + r.verband + "“";
        return false;
    }
    auto &k = katalog();
    if (r.herkunft == Regelherkunft::Eingebettet) {
        for (const Regelwerk &a : k)
            if (!r.pruefsumme.empty() && a.pruefsumme == r.pruefsumme && passt(a, v, r.fassung))
                return true; // schon bekannt
        k.push_back(std::move(r));
        return true;
    }
    if (r.herkunft == Regelherkunft::Eigen)
        for (const Regelwerk &a : k)
            if (a.herkunft == Regelherkunft::Mitgeliefert && passt(a, v, r.fassung)) {
                if (fehler)
                    *fehler = "Die Kennung „" + r.fassung + "“ gehört zu einer mitgelieferten Fassung ("
                              + a.anzeigename + ") und darf nicht überdeckt werden.";
                return false;
            }
    if (r.herkunft == Regelherkunft::Mitgeliefert)
        for (const Regelwerk &a : k) {
            Verband av;
            // Die Vorgabe aus dem Datum hängt allein an gültigAb: zwei
            // mitgelieferte Fassungen eines Verbands dürfen nicht am selben Tag beginnen.
            if (a.herkunft == Regelherkunft::Mitgeliefert && verbandAusKennung(a.verband, av) && av == v
                && a.fassung != r.fassung && a.gueltigAb == r.gueltigAb) {
                if (fehler)
                    *fehler = "Fassung „" + r.fassung + "“ beginnt am selben Tag ("
                              + (r.gueltigAb.empty() ? std::string("ohne gueltigAb") : r.gueltigAb)
                              + ") wie „" + a.fassung + "“; gueltigAb muss je Verband eindeutig sein.";
                return false;
            }
        }
    k.remove_if([&](const Regelwerk &a) { return a.herkunft == r.herkunft && passt(a, v, r.fassung); });
    if (r.herkunft == Regelherkunft::Mitgeliefert) // mitgelieferte gehen vor
        k.remove_if([&](const Regelwerk &a) { return a.herkunft == Regelherkunft::Eigen && passt(a, v, r.fassung); });
    k.push_back(std::move(r));
    return true;
}

void entferneRegelwerke(Regelherkunft herkunft)
{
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
        w.hinweis = "Für den " + anzeige + " liegt keine eigene Fassung vor; es gilt die letzte vorhandene: "
                    + letzte->name + ".";
    } else {
        w.kennung = l.front().kennung;
        w.hinweis = "Für den " + anzeige + " liegt keine Fassung vor; es gilt die älteste vorhandene: "
                    + l.front().name + ".";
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
                w.push_back(std::string(verbandKennung(a.verband)) + " „" + a.kennung + "“ gilt laut gueltigBis "
                                + a.gueltigBis + " über den Beginn von „" + b.kennung + "“ (" + b.gueltigAb
                                + ") hinaus; ab diesem Tag gilt „" + b.kennung + "“.");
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
    if (v.regelwerk.tso.empty())
        v.regelwerk.tso = fassungFuerDatum(Verband::DTV, d);
    if (v.regelwerk.wdsf.empty())
        v.regelwerk.wdsf = fassungFuerDatum(Verband::WDSF, d);
}

std::string tsoFassung(const Veranstaltung &v)
{
    return v.regelwerk.tso.empty() ? fassungFuerDatum(Verband::DTV, bezugsdatum(v)) : v.regelwerk.tso;
}

std::string wdsfFassung(const Veranstaltung &v)
{
    return v.regelwerk.wdsf.empty() ? fassungFuerDatum(Verband::WDSF, bezugsdatum(v)) : v.regelwerk.wdsf;
}

bool fassungsgrenze(const std::string &datumAlt, const std::string &datumNeu)
{
    return fassungFuerDatum(Verband::DTV, datumAlt) != fassungFuerDatum(Verband::DTV, datumNeu);
}

Verband verbandDesTurniers(const Turnier &t)
{
    auto wdsf = [](const std::string &s) { return s.rfind("WDSF", 0) == 0; };
    return wdsf(t.turnierform) || wdsf(t.zulassung) ? Verband::WDSF : Verband::DTV;
}

TurnierRegelwerk regelwerkDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    TurnierRegelwerk r;
    r.verband = verbandDesTurniers(t);
    r.fassung = r.verband == Verband::WDSF ? wdsfFassung(v) : tsoFassung(v);
    const Regelwerk &rw = regelnDesTurniers(v, t);
    r.name = rw.fehlt ? fassungsName(r.verband, r.fassung) : regelwerkAnzeige(rw);
    return r;
}

const Regelwerk &regelnDerVeranstaltung(const Veranstaltung &v, Verband verband)
{
    const bool wdsf = verband == Verband::WDSF;
    const std::string kennung = wdsf ? wdsfFassung(v) : tsoFassung(v);
    const std::string &summe = wdsf ? v.regelwerk.wdsfPruefsumme : v.regelwerk.tsoPruefsumme;
    if (const Regelwerk *r = findeRegelwerk(verband, kennung, summe))
        return *r;
    // Platzhalter je Verband/Kennung, damit Verweise gültig bleiben.
    static std::list<Regelwerk> platzhalter;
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
    return regelnDerVeranstaltung(v, verbandDesTurniers(t));
}

std::string regelwerkFehlt(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    if (!r.fehlt)
        return {};
    return std::string("Regelwerk ") + r.verband + " „" + (r.fassung.empty() ? "?" : r.fassung)
           + "“ ist nicht geladen; ohne Regelwerk rechnet das Programm nicht weiter.";
}

std::string regelwerkAnzeige(const Regelwerk &r)
{
    const std::string name = r.anzeigename.empty() ? r.fassung : r.anzeigename;
    if (!r.eigen())
        return name;
    Verband v = Verband::DTV;
    verbandAusKennung(r.verband, v);
    const std::string basis = r.basiertAuf.empty() ? std::string() : " (Basis " + fassungsName(v, r.basiertAuf) + ")";
    return "angepasstes Regelwerk " + name + basis;
}

std::string regelwerkVermerk(const Regelwerk &r)
{
    const std::string a = regelwerkAnzeige(r);
    const std::string vorne = "angepasstes ";
    // Dativ: „nach angepasstem Regelwerk …“
    return a.rfind(vorne, 0) == 0 ? "nach angepasstem " + a.substr(vorne.size()) : "nach " + a;
}

std::string regelwerkVermerk(const Veranstaltung &v, const Turnier &t)
{
    const Regelwerk &r = regelnDesTurniers(v, t);
    if (r.fehlt)
        return "nach " + regelwerkDesTurniers(v, t).name + " (nicht geladen)";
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
    for (Verband verband : {Verband::DTV, Verband::WDSF}) {
        const bool wdsf = verband == Verband::WDSF;
        const std::string &summe = wdsf ? v.regelwerk.wdsfPruefsumme : v.regelwerk.tsoPruefsumme;
        const std::string kennung = wdsf ? wdsfFassung(v) : tsoFassung(v);
        const Regelwerk *installiert = findeRegelwerk(verband, kennung);
        if (summe.empty() || !installiert || installiert->pruefsumme == summe)
            continue;
        Regelstandabweichung a;
        a.verband = verband;
        a.kennung = kennung;
        a.name = installiert->anzeigename.empty() ? kennung : installiert->anzeigename;
        a.installiert = installiert;
        a.einbettungFehler = wdsf ? v.regelwerk.wdsfEinbettungFehler : v.regelwerk.tsoEinbettungFehler;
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
    return (verband == Verband::WDSF ? "wdsf-" : "dtv-tso-") + kennung + ".json";
}

} // namespace tz
