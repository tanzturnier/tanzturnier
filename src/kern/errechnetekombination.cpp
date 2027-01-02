#include "kern/errechnetekombination.h"

#include "kern/auswertung.h"
#include "kern/doppelstart.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <map>
#include <set>

namespace tz {

namespace {

bool nachTso(const Turnier &t) { return verbandDesTurniers(t) == Verband::DTV; }

const Turnier *turnierMitId(const Veranstaltung &v, int id)
{
    for (const Turnier &t : v.turniere)
        if (t.id == id)
            return &t;
    return nullptr;
}

std::string wettbewerbsart(const Turnier &t) { return t.wettbewerbsart.empty() ? std::string("Einzel") : t.wettbewerbsart; }

std::string name(const Turnier &t)
{
    if (!t.titel.empty())
        return t.titel;
    const std::string art = artImNamen(t);
    std::string s;
    for (const std::string *x : {&t.startgruppe, &t.startklasse, &art})
        if (!x->empty())
            s += (s.empty() ? "" : " ") + *x;
    return s;
}

// Startgruppe in der Schreibweise der Regeldatei („Hgr. II“ → „Hauptgruppe II“).
std::string gruppe(const Regelwerk &rw, const Turnier &t)
{
    const Wettbewerbsart *w = rw.wettbewerbsart(wettbewerbsart(t));
    const std::string g = w ? startgruppeImRegelwerk(t.startgruppe, w->startgruppen) : std::string();
    return g.empty() ? t.startgruppe : g;
}

std::string fundstelle(const Regelwerk &rw, const std::string &schluessel, const std::string &vorgabe)
{
    const std::string f = rw.regeln.errechneteKombination.fundstelle(schluessel);
    return (rw.regeln.fundstellenPraefix.empty() ? std::string("TSO") : rw.regeln.fundstellenPraefix) + " "
           + (f.empty() ? vorgabe : f);
}

// Deutsche Meisterschaft, deren Kombination nach F I 4.2.2 errechnet wird.
bool nachTabelle(const Regelwerk &rw, const Turnier &t)
{
    if (wettbewerbsart(t) != "Einzel")
        return false;
    const auto &m = rw.regeln.errechneteKombination.meisterschaften;
    return std::any_of(m.begin(), m.end(), [&](const ErrechneteMeisterschaft &x) {
        return x.turnierform == t.turnierform && x.startgruppe == gruppe(rw, t)
               && (x.startklasse.empty() || x.startklasse == t.startklasse);
    });
}

bool gleicheKlasse(const Veranstaltung &v, const Turnier &a, const Turnier &b)
{
    return gruppe(regelnDesTurniers(v, a), a) == gruppe(regelnDesTurniers(v, b), b) && a.startklasse == b.startklasse;
}

// Neu gezählter Platz je Zeile unter den Zeilen, die in `beide` stehen. Wer im
// Turnier denselben Platz teilt, teilt ihn auch hier.
std::map<int, Platzbereich> bereinige(const std::vector<Kombinationsrang> &l, const std::set<int> &beide)
{
    std::map<int, Platzbereich> r;
    for (const Kombinationsrang &x : l) {
        if (!beide.count(x.schluessel))
            continue;
        int davor = 0, gleich = 0;
        for (const Kombinationsrang &y : l) {
            if (!beide.count(y.schluessel))
                continue;
            davor += y.platz.von < x.platz.von ? 1 : 0;
            gleich += y.platz.von == x.platz.von ? 1 : 0;
        }
        r[x.schluessel] = {davor + 1, davor + gleich};
    }
    return r;
}

// Endergebnis eines Turniers mit den Startern dahinter.
struct Quelle {
    const Turnier *turnier = nullptr; // das gewählte Turnier
    const Turnier *getanzt = nullptr; // mit den Runden (führendes, wenn gemeinsam getanzt)
    struct Teilnahme {
        int starterId = 0, nummer = 0;
        Platzbereich platz;
        bool disqualifiziert = false, gestartet = false;
    };
    std::vector<Teilnahme> alle; // Reihenfolge des Ergebnisses, dahinter ohne Start
};

// Nie auf der Fläche: in seiner ersten Runde vor dem ersten Tanz als nicht angetreten vermerkt.
bool nichtAngetreten(const Turnier &t, int nr)
{
    for (const Runde &r : t.runden)
        if (std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end())
            return std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) {
                return a.startnummer == nr && a.abTanz <= 0 && a.art == Ausfallart::NichtAngetreten;
            });
    return true;
}

Quelle quelle(const Veranstaltung &v, const Turnier &t)
{
    Quelle q;
    q.turnier = &t;
    const Turnier *f = fuehrendesTurnier(v, t);
    q.getanzt = f ? f : &t;
    const Turnier &g = *q.getanzt;
    const Gesamtergebnis e = gesamtergebnisImTurnier(g, regelnDesTurniers(v, g));
    // Gemeinsam getanzt (F I 7.1.10): der Platz im eigenen Turnier.
    const std::vector<Teilergebnis> teile = teilergebnisse(v, g, e);
    const Teilergebnis *teil = teilergebnisVon(teile, t.id);
    std::set<int> drin;
    for (const Ergebniszeile &z : e.zeilen) {
        const Meldung *m = findeMeldung(g, z.startnummer);
        if (!m || ursprungDerMeldung(g, *m) != t.id)
            continue;
        Quelle::Teilnahme x{m->starterId, z.startnummer, z.platz, z.status == Ergebnisstatus::Disqualifiziert,
                            !nichtAngetreten(g, z.startnummer)};
        if (teil)
            for (const Teilzeile &tz : teil->zeilen)
                if (tz.startnummer == z.startnummer)
                    x.platz = tz.turnier;
        drin.insert(z.startnummer);
        q.alle.push_back(x);
    }
    for (const Meldung &m : g.meldungen)
        if (ursprungDerMeldung(g, m) == t.id && !drin.count(m.startnummer))
            q.alle.push_back({m.starterId, m.startnummer, {}, false, false});
    return q;
}

// Dasselbe Paar: gleicher Eintrag der Starterliste, sonst gleiche Paar-ID, gleiche Kennung der WDSF oder
// dieselben beiden Personen nach DTV-ID (doppelter Eintrag aus zwei Einlesevorgängen).
bool selbesPaar(const Starter &a, const Starter &b)
{
    if (a.id == b.id)
        return true;
    if (a.art != b.art)
        return false;
    if (!a.paarId.empty() && !b.paarId.empty())
        return a.paarId == b.paarId;
    if (!a.wdsfKennung.empty() && a.wdsfKennung == b.wdsfKennung)
        return true;
    return !a.partner.dtvId.empty() && a.partner.dtvId == b.partner.dtvId && a.partnerin.dtvId == b.partnerin.dtvId
           && (a.art != StarterArt::Paar || !a.partnerin.dtvId.empty());
}

std::string turnierhindernis(const Veranstaltung &v, const Turnier &t)
{
    const Turnier *f = fuehrendesTurnier(v, t);
    const Turnier &g = f ? *f : t;
    if (turnierstand(t).zustand == Turnierzustand::Ausgefallen || turnierstand(g).zustand == Turnierzustand::Ausgefallen)
        return satz("„%1“ ist ausgefallen.", name(t));
    if (turnierstand(g).zustand != Turnierzustand::Abgeschlossen)
        return satz("„%1“ ist noch nicht abgeschlossen.", name(t));
    if (!endergebnisSteht(g))
        return satz("„%1“ hat kein auswertbares Endergebnis.", name(t));
    return {};
}

} // namespace

std::vector<Kombinationsplatz> rechneKombination(const std::vector<Kombinationsrang> &standard,
                                                 const std::vector<Kombinationsrang> &latein)
{
    std::map<int, Platzbereich> imLatein;
    for (const Kombinationsrang &x : latein)
        if (!x.platz.ohnePlatz())
            imLatein.emplace(x.schluessel, x.platz);
    std::set<int> beide;
    std::vector<Kombinationsplatz> l;
    for (const Kombinationsrang &x : standard)
        if (const auto y = imLatein.find(x.schluessel);
            !x.platz.ohnePlatz() && y != imLatein.end() && beide.insert(x.schluessel).second) {
            Kombinationsplatz k;
            k.schluessel = x.schluessel;
            k.platzStandard = x.platz;
            k.platzLatein = y->second;
            l.push_back(k);
        }
    const std::map<int, Platzbereich> std_ = bereinige(standard, beide), lat = bereinige(latein, beide);
    for (Kombinationsplatz &k : l) {
        k.bereinigtStandard = std_.at(k.schluessel);
        k.bereinigtLatein = lat.at(k.schluessel);
        k.doppelteSumme = k.bereinigtStandard.von + k.bereinigtStandard.bis + k.bereinigtLatein.von + k.bereinigtLatein.bis;
    }
    std::stable_sort(l.begin(), l.end(),
                     [](const Kombinationsplatz &a, const Kombinationsplatz &b) { return a.doppelteSumme < b.doppelteSumme; });
    for (std::size_t i = 0; i < l.size();) {
        std::size_t j = i + 1;
        while (j < l.size() && l[j].doppelteSumme == l[i].doppelteSumme)
            ++j;
        for (std::size_t x = i; x < j; ++x)
            l[x].platz = {static_cast<int>(i) + 1, static_cast<int>(j)};
        i = j;
    }
    return l;
}

std::vector<Kombinationsvorschlag> kombinationsvorschlaege(const Veranstaltung &v)
{
    struct Eintrag {
        Kombinationsvorschlag k;
        bool selberTag;
    };
    std::vector<Eintrag> l;
    const auto geeignet = [](const Turnier &t, const char *art) {
        return t.turnierart == art && nachTso(t) && turnierstand(t).zustand != Turnierzustand::Ausgefallen;
    };
    for (const Turnier &a : v.turniere) {
        if (!geeignet(a, "Standard"))
            continue;
        for (const Turnier &b : v.turniere) {
            if (!geeignet(b, "Latein") || wettbewerbsart(a) != wettbewerbsart(b) || a.turnierform != b.turnierform
                || !gleicheKlasse(v, a, b))
                continue;
            if (std::any_of(v.errechneteKombinationen.begin(), v.errechneteKombinationen.end(),
                            [&](const ErrechneteKombination &k) { return k.standardId == a.id && k.lateinId == b.id; }))
                continue;
            l.push_back({{a.id, b.id, nachTabelle(regelnDesTurniers(v, a), a)}, a.datum == b.datum});
        }
    }
    std::stable_sort(l.begin(), l.end(), [](const Eintrag &x, const Eintrag &y) {
        if (x.k.meisterschaft != y.k.meisterschaft)
            return x.k.meisterschaft;
        return x.selberTag && !y.selberTag;
    });
    std::vector<Kombinationsvorschlag> r;
    for (const Eintrag &x : l)
        r.push_back(x.k);
    return r;
}

const ErrechneteKombination *findeErrechneteKombination(const Veranstaltung &v, int id)
{
    for (const ErrechneteKombination &k : v.errechneteKombinationen)
        if (k.id == id)
            return &k;
    return nullptr;
}

std::string kombinationstitel(const Veranstaltung &v, const ErrechneteKombination &k)
{
    if (!k.titel.empty())
        return k.titel;
    const Turnier *t = turnierMitId(v, k.standardId);
    if (!t)
        t = turnierMitId(v, k.lateinId);
    if (!t)
        return "Kombination";
    std::string s = t->startgruppe;
    if (!t->startklasse.empty())
        s += (s.empty() ? "" : " ") + t->startklasse;
    s += s.empty() ? "Kombination" : " Kombination";
    return t->turnierform.empty() ? s : s + " (" + t->turnierform + ")";
}

int legeErrechneteKombinationAn(Veranstaltung &v, int standardId, int lateinId, std::string *fehler)
{
    const auto nein = [fehler](std::string grund) {
        if (fehler)
            *fehler = std::move(grund);
        return 0;
    };
    const Turnier *a = turnierMitId(v, standardId), *b = turnierMitId(v, lateinId);
    if (!a || !b)
        return nein(satz("Bitte ein Standard- und ein Lateinturnier wählen."));
    if (a->turnierart != "Standard" || b->turnierart != "Latein")
        return nein(satz("Die errechnete Kombination braucht ein Standard- und ein Lateinturnier."));
    if (wettbewerbsart(*a) != wettbewerbsart(*b))
        return nein(satz("Die beiden Turniere haben verschiedene Wettbewerbsarten."));
    for (const ErrechneteKombination &k : v.errechneteKombinationen)
        if (k.standardId == standardId && k.lateinId == lateinId)
            return nein(satz("Diese Kombination gibt es schon: „%1“.", kombinationstitel(v, k)));
    ErrechneteKombination k;
    k.id = naechsteId(v.errechneteKombinationen);
    k.standardId = standardId;
    k.lateinId = lateinId;
    v.errechneteKombinationen.push_back(k);
    return k.id;
}

void entferneErrechneteKombination(Veranstaltung &v, int id)
{
    std::erase_if(v.errechneteKombinationen, [id](const ErrechneteKombination &k) { return k.id == id; });
}

void raeumeErrechneteKombinationen(Veranstaltung &v)
{
    std::erase_if(v.errechneteKombinationen, [&v](const ErrechneteKombination &k) {
        return !turnierMitId(v, k.standardId) || !turnierMitId(v, k.lateinId);
    });
}

namespace {

// Öffentliche Fassung: Plätze aus allen, Gesperrte weglassen
Kombinationsergebnis ohneGesperrte(const Veranstaltung &v, const ErrechneteKombination &k)
{
    Kombinationsergebnis r = errechneteKombination(*v.voll, k);
    const Turnier *a = turnierMitId(v, k.standardId), *b = turnierMitId(v, k.lateinId);
    const auto fehlt = [&](const Turnier *t, int nr) {
        const Turnier *f = t ? fuehrendesTurnier(v, *t) : nullptr;
        return !t || !starterMitNummer(v, f ? *f : *t, nr);
    };
    const auto weg = [&](const auto &z) { return !findeStarter(v, z.starterId) || fehlt(a, z.nummerStandard) || fehlt(b, z.nummerLatein); };
    std::erase_if(r.zeilen, weg);
    std::erase_if(r.ohnePlatz, weg);
    return r;
}

// Hinweise, wenn die Turniere nicht zur Regel der TSO passen
std::vector<std::string> regelhinweise(const Veranstaltung &v, const Turnier &a, const Turnier &b, const Regelwerk &rw, const std::string &fundstelleTso)
{
    std::vector<std::string> l;
    if (!nachTso(a) || !nachTso(b)) {
        const bool taf = verbandDesTurniers(a) == Verband::TAF || verbandDesTurniers(b) == Verband::TAF;
        l.push_back(taf ? satz("Mindestens ein Turnier läuft nach TAF-Regeln; die errechnete Kombination ist eine Regel der TSO (%1).", fundstelleTso)
                                 : satz("Mindestens ein Turnier läuft nach WDSF-Regeln; die errechnete Kombination ist eine Regel der TSO (%1).",
                                        fundstelleTso));
    }
    if (!gleicheKlasse(v, a, b))
        l.push_back(satz("Startgruppe oder Startklasse der beiden Turniere sind verschieden. Für die Basic Kombination der "
                                  "C-Klasse (Anhang 8) müsste zuvor das Ergebnis der D-Klasse angehängt werden; das rechnet das "
                                  "Programm nicht."));
    else if (a.turnierform == "DM" && wettbewerbsart(a) == "Einzel" && rw.regeln.errechneteKombination.vorhanden
             && !nachTabelle(rw, a))
        l.push_back(satz("Für diese Deutsche Meisterschaft sieht die TSO keine errechnete Kombination vor (%1).",
                                  fundstelle(rw, "meisterschaften", "F I 4.2.2")));
    return l;
}

bool gewertet(const Quelle::Teilnahme &x) { return x.gestartet && !x.disqualifiziert && !x.platz.ohnePlatz(); }

// Warum es für das Paar in diesem Turnier keinen Platz gibt
std::string ohnePlatzGrund(const Quelle &q, const Quelle::Teilnahme &x)
{
    return !x.gestartet        ? satz("in „%1“ nicht gestartet", name(*q.turnier))
           : x.disqualifiziert ? satz("in „%1“ disqualifiziert", name(*q.turnier))
                               : satz("in „%1“ ohne Platz", name(*q.turnier));
}

const Quelle::Teilnahme *selbesPaarIn(const Veranstaltung &v, const Quelle &q, const Quelle::Teilnahme &x)
{
    const Starter *sa = findeStarter(v, x.starterId);
    const auto y = std::find_if(q.alle.begin(), q.alle.end(), [&](const Quelle::Teilnahme &t) {
        const Starter *sb = findeStarter(v, t.starterId);
        return x.starterId == t.starterId || (sa && sb && selbesPaar(*sa, *sb));
    });
    return y == q.alle.end() ? nullptr : &*y;
}

void rechne(const Veranstaltung &v, const Quelle &qs, const Quelle &ql, Kombinationsergebnis &r)
{
    std::vector<Kombinationsrang> std_, lat;
    std::map<int, Kombinationszeile> zeilen;
    for (const Quelle::Teilnahme &x : qs.alle) {
        const Quelle::Teilnahme *y = selbesPaarIn(v, ql, x);
        if (!y)
            continue;
        if (gewertet(x) && gewertet(*y)) {
            std_.push_back({x.starterId, x.platz});
            lat.push_back({x.starterId, y->platz});
            zeilen[x.starterId] = {x.starterId, x.nummer, y->nummer, {}};
            continue;
        }
        KombinationOhnePlatz o{x.starterId, x.nummer, y->nummer, {}};
        if (!gewertet(x))
            o.gruende.push_back(ohnePlatzGrund(qs, x));
        if (!gewertet(*y))
            o.gruende.push_back(ohnePlatzGrund(ql, *y));
        r.ohnePlatz.push_back(o);
    }
    for (const Kombinationsplatz &p : rechneKombination(std_, lat)) {
        Kombinationszeile z = zeilen.at(p.schluessel);
        z.p = p;
        r.mitMittelwert = r.mitMittelwert || p.bereinigtStandard.geteilt() || p.bereinigtLatein.geteilt();
        r.zeilen.push_back(z);
    }
}

} // namespace

Kombinationsergebnis errechneteKombination(const Veranstaltung &v, const ErrechneteKombination &k)
{
    if (v.voll)
        return ohneGesperrte(v, k);
    Kombinationsergebnis r;
    const Turnier *a = turnierMitId(v, k.standardId), *b = turnierMitId(v, k.lateinId);
    r.fundstelle = "TSO F I 6.8.3.2";
    if (!a || !b) {
        r.hindernis = satz("Eines der beiden Turniere gibt es nicht mehr.");
        return r;
    }
    const Regelwerk &rw = regelnDesTurniers(v, *a);
    if (nachTso(*a))
        r.fundstelle = fundstelle(rw, "ergebnis", "F I 6.8.3.2");
    r.hinweise = regelhinweise(v, *a, *b, rw, r.fundstelle);
    for (const Turnier *t : {a, b})
        if (r.hindernis = turnierhindernis(v, *t); !r.hindernis.empty())
            return r;

    rechne(v, quelle(v, *a), quelle(v, *b), r);
    if (r.zeilen.empty())
        r.hindernis = satz("Kein Paar ist in beiden Turnieren gestartet und platziert.");
    return r;
}

} // namespace tz
