#include "zeitplan.h"
#include "kern/satz.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/engine.h"
#include "kern/rundenablauf.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/uebersicht.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <set>

namespace tz {

namespace {

using Sekunden = long long;
using Zeit = std::optional<Sekunden>;

Zeit lies(const std::string &iso)
{
    Sekunden s = 0;
    return zeitpunktInSekunden(iso, &s) ? Zeit(s) : std::nullopt;
}
// "HH:MM" an einem Tag; leer oder nicht lesbar = keine Vorgabe.
Zeit liesUhrzeit(const std::string &tag, const std::string &uhrzeit)
{
    return uhrzeit.empty() ? std::nullopt : lies(tag + "T" + uhrzeit);
}
std::string schreibe(const Zeit &z)
{
    if (!z)
        return {};
    const std::chrono::sys_seconds t{std::chrono::seconds(*z)};
    const auto tag = std::chrono::floor<std::chrono::days>(t);
    const std::chrono::year_month_day d(tag);
    const auto s = (t - tag).count();
    char puffer[48];
    std::snprintf(puffer, sizeof puffer, "%04d-%02u-%02uT%02d:%02d:%02d", static_cast<int>(d.year()),
                  static_cast<unsigned>(d.month()), static_cast<unsigned>(d.day()), static_cast<int>(s / 3600),
                  static_cast<int>(s / 60 % 60), static_cast<int>(s % 60));
    return puffer;
}

template <typename V>
auto *findeTurnier(V &v, int id)
{
    const auto it = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    return it == v.turniere.end() ? nullptr : &*it;
}

bool istRundenblock(const Zeitplanposition &p) { return p.art == Positionsart::Runde || p.art == Positionsart::Tanz; }
bool gleicheRunde(const Zeitplanposition &a, const Zeitplanposition &b)
{
    return istRundenblock(a) && istRundenblock(b) && a.turnierId == b.turnierId && a.runde == b.runde;
}

// Tag und Stelle einer Position.
struct Ort {
    std::size_t tag = 0, stelle = 0;
};
std::optional<Ort> ortDerPosition(const Zeitplan &z, int id)
{
    for (std::size_t i = 0; i < z.tage.size(); ++i)
        for (std::size_t j = 0; j < z.tage[i].positionen.size(); ++j)
            if (z.tage[i].positionen[j].id == id)
                return Ort{i, j};
    return std::nullopt;
}

// Was eine Position nach dem heutigen Stand der Turniere bedeutet.
struct Bedeutung {
    const Turnier *turnier = nullptr;
    const Planrunde *runde = nullptr; // nur Runde und Tanz
    bool ersteRunde = false;
    bool ohneRunde = false;
    int gruppen = 0;
    int dauer = 0;
    bool aufteilen = false;
};

// Rundenpläne der Turniere, je Turnier einmal gerechnet.
class Kontext
{
public:
    explicit Kontext(const Veranstaltung &v) : m_v(v) {}

    const std::vector<Planrunde> &runden(int turnierId)
    {
        const auto it = m_runden.find(turnierId);
        if (it != m_runden.end())
            return it->second;
        const Turnier *t = findeTurnier(m_v, turnierId);
        return m_runden[turnierId] = t ? planrunden(m_v, *t) : std::vector<Planrunde>{};
    }

    const Planrunde *runde(const Zeitplanposition &p)
    {
        for (const Planrunde &r : runden(p.turnierId))
            if (r.kennung == p.runde)
                return &r;
        return nullptr;
    }

    // Tänze: die der angelegten Runde, vorher die im Plan gewählten.
    static const std::vector<std::string> &taenze(const Zeitplanposition &p, const Planrunde &r)
    {
        return r.rundenIndex < 0 && !p.taenze.empty() ? p.taenze : r.taenze;
    }

    Bedeutung bedeutung(const Zeitplanposition &p)
    {
        Bedeutung b;
        if (p.art == Positionsart::FreierBlock) {
            b.dauer = std::max(0, p.dauer);
            return b;
        }
        b.turnier = findeTurnier(m_v, p.turnierId);
        if (!b.turnier || runden(p.turnierId).empty()) {
            b.ohneRunde = true;
            return b;
        }
        // Es zählt die Fläche, auf der die Position im Plan steht.
        const auto ort = ortDerPosition(m_v.zeitplan, p.id);
        const Zeitvorgaben vg = zeitvorgabenDesTurniers(m_v, *b.turnier,
                                                        ort ? m_v.zeitplan.tage[ort->tag].flaecheId : b.turnier->flaecheId);
        if (p.art == Positionsart::Siegerehrung) {
            b.dauer = p.dauer >= 0 ? p.dauer : vg.siegerehrung;
            return b;
        }
        b.runde = runde(p);
        const int anzahl = b.runde ? static_cast<int>(taenze(p, *b.runde).size()) : 0;
        if (!b.runde || (p.art == Positionsart::Tanz && (p.tanz < 0 || p.tanz >= anzahl))) {
            b.runde = nullptr;
            b.ohneRunde = true;
            return b;
        }
        b.ersteRunde = b.runde == &runden(p.turnierId).front();
        if (!b.runde->durchgaenge.empty() && !eigenerFaktor(b))
            setzeDurchgaenge(b, p, vg, anzahl);
        else
            setzeDauer(b, p, vg, anzahl);
        if (p.dauer >= 0)
            b.dauer = p.dauer;
        return b;
    }

private:
    // Gruppen: Auslosung, sonst von Hand, sonst aus den Paaren.
    int gruppen(const Bedeutung &b, const Zeitplanposition &p, int tanz) const
    {
        const Planrunde &r = *b.runde;
        if (!r.gruppenJeTanz.empty())
            return r.gruppenJeTanz[std::min(static_cast<std::size_t>(tanz), r.gruppenJeTanz.size() - 1)];
        if (p.gruppen > 0)
            return p.gruppen;
        if (p.paareJeGruppe > 0)
            return standardGruppenzahl(r.paare, p.paareJeGruppe);
        if (r.gruppengroesse > 0)
            return standardGruppenzahl(r.paare, r.gruppengroesse);
        const auto ort = ortDerPosition(m_v.zeitplan, p.id);
        return gruppenzahlDerRunde(m_v, *b.turnier, ort ? m_v.zeitplan.tage[ort->tag].flaecheId : b.turnier->flaecheId, r.paare, r.vorFinale, r.ajs);
    }

    // Hat das Turnier selbst einen Faktor für diesen Rundentyp?
    static bool eigenerFaktor(const Bedeutung &b)
    {
        const auto &eigene = b.turnier->zeitvorgaben;
        return phasentypDerArt(b.runde->art) == Phasentyp::Platzierung ? eigene.faktorEndrunde.has_value()
               : b.ersteRunde                                          ? eigene.faktorErsteRunde.has_value()
                                                                       : eigene.faktorZwischenrunde.has_value();
    }

    // Der Rundentyp geht vor: Endrunde und General Look behalten ihren
    // Faktor auch als erste Runde; der Zuschlag kommt in jedem Fall dazu.
    // Dauer der Musik aus der Regeldatei: Die Vorgaben rechnen mit 1:30 je Tanz; was die Phase mehr oder
    // weniger tanzt, kommt dazu. Eine Angabe am Turnier selbst gilt unverändert.
    static int faktor(const Bedeutung &b, const Zeitvorgaben &vg)
    {
        const Planrunde &r = *b.runde;
        return (r.tanzdauer > 0 && !eigenerFaktor(b) ? r.tanzdauer - 90 : 0)
               + (r.generalLook                                         ? vg.faktorGeneralLook
                  : phasentypDerArt(r.art) == Phasentyp::Platzierung ? vg.faktorEndrunde
                  : b.ersteRunde                                        ? vg.faktorErsteRunde
                                                                        : vg.faktorZwischenrunde);
    }

    // Durchgänge aus der Regeldatei: jeder dauert für sich, die in Gruppen so oft, wie es Gruppen gibt.
    void setzeDurchgaenge(Bedeutung &b, const Zeitplanposition &p, const Zeitvorgaben &vg, int anzahl) const
    {
        const Planrunde &r = *b.runde;
        const int luft = std::max(0, faktor(b, vg) - (r.tanzdauer > 0 ? r.tanzdauer : 90));
        int summe = 0;
        for (int i = 0; i < anzahl; ++i) {
            const int heats = gruppen(b, p, i);
            b.gruppen = std::max(b.gruppen, heats);
            if (p.art == Positionsart::Tanz && i != p.tanz)
                continue;
            for (const Phase::Durchgang &x : r.durchgaenge)
                summe += (x.starter > 0 ? (r.einzelvortrag ? r.paare : heats) : 1) * (x.dauer + luft);
        }
        b.dauer = (summe + 59) / 60 * 60 + (p.art != Positionsart::Tanz || p.tanz == 0 ? zuschlag(b, vg) : 0);
    }

    static int zuschlag(const Bedeutung &b, const Zeitvorgaben &vg) { return b.ersteRunde ? vg.zuschlagVorstellung : 0; }

    void setzeDauer(Bedeutung &b, const Zeitplanposition &p, const Zeitvorgaben &vg, int anzahl) const
    {
        if (p.art == Positionsart::Tanz) {
            b.gruppen = gruppen(b, p, p.tanz);
            b.dauer = tanzdauer(b.gruppen, faktor(b, vg), p.tanz == 0 ? zuschlag(b, vg) : 0);
            return;
        }
        int summe = 0; // die Auslosung kann je Tanz verschieden viele Gruppen haben
        for (int i = 0; i < anzahl; ++i) {
            const int heats = gruppen(b, p, i);
            summe += heats;
            b.gruppen = std::max(b.gruppen, heats);
        }
        b.dauer = rundendauer(1, summe, faktor(b, vg), zuschlag(b, vg));
        if (hatSektionswechsel(taenze(p, *b.runde)))
            b.dauer += vg.umziehpause;
        b.aufteilen = anzahl > 1 && vg.aufteilenAbGruppen > 0 && b.gruppen >= vg.aufteilenAbGruppen;
    }

    const Veranstaltung &m_v;
    std::map<int, std::vector<Planrunde>> m_runden;
};

// Ort der Ist-Zeit: Runde und Siegerehrung am Turnier, freie Blöcke an der
// Position. `anlegen`: Platz für die Runde schaffen.
Istzeit *istzeit(Veranstaltung &v, int positionId, bool anlegen)
{
    Zeitplanposition *p = findePosition(v.zeitplan, positionId);
    if (!p)
        return nullptr;
    if (p->art == Positionsart::FreierBlock)
        return &p->ist;
    Turnier *t = findeTurnier(v, p->turnierId);
    if (!t)
        return nullptr;
    if (p->art == Positionsart::Siegerehrung)
        return &t->siegerehrungIst;
    Kontext k(v);
    const Bedeutung b = k.bedeutung(*p);
    if (!b.runde || b.runde->rundenIndex < 0)
        return nullptr;
    auto &liste = t->runden[static_cast<std::size_t>(b.runde->rundenIndex)].istzeiten;
    const std::size_t i = p->art == Positionsart::Tanz ? static_cast<std::size_t>(p->tanz) : 0;
    if (i >= liste.size()) {
        if (!anlegen)
            return nullptr;
        liste.resize(i + 1);
    }
    return &liste[i];
}

bool rundeGestartet(const Turnier &t, const Planrunde &r)
{
    if (r.rundenIndex < 0)
        return false;
    const auto &l = t.runden[static_cast<std::size_t>(r.rundenIndex)].istzeiten;
    return std::any_of(l.begin(), l.end(), [](const Istzeit &i) { return !i.start.empty(); });
}

constexpr const char *kUmziehpause = "Umziehpause";

} // namespace

// --- Runden eines Turniers ---------------------------------------------------

Zeitvorgaben zeitvorgabenDesTurniers(const Veranstaltung &v, const Turnier &t)
{
    return zeitvorgabenDesTurniers(v, t, t.flaecheId);
}

Zeitvorgaben zeitvorgabenDesTurniers(const Veranstaltung &v, const Turnier &t, int flaecheId)
{
    Zeitvorgaben z = v.zeitplan.vorgaben;
    if (const Flaeche *f = findeFlaeche(v, flaecheId); f && f->maxPaare > 0)
        z.paareJeGruppe = f->maxPaare;
    const ZeitvorgabenTurnier &a = t.zeitvorgaben;
    z.faktorErsteRunde = a.faktorErsteRunde.value_or(z.faktorErsteRunde);
    z.faktorZwischenrunde = a.faktorZwischenrunde.value_or(z.faktorZwischenrunde);
    z.faktorEndrunde = a.faktorEndrunde.value_or(z.faktorEndrunde);
    z.faktorGeneralLook = a.faktorGeneralLook.value_or(z.faktorGeneralLook);
    z.paareJeGruppe = a.paareJeGruppe.value_or(z.paareJeGruppe);
    z.zuschlagVorstellung = a.zuschlagVorstellung.value_or(z.zuschlagVorstellung);
    z.siegerehrung = a.siegerehrung.value_or(z.siegerehrung);
    z.aufteilenAbGruppen = a.aufteilenAbGruppen.value_or(z.aufteilenAbGruppen);
    z.umziehpause = a.umziehpause.value_or(z.umziehpause);
    return z;
}

bool rechnetMitErwarteten(const Turnier &t)
{
    if (t.erwartetePaare < 2 || !t.runden.empty())
        return false;
    // Einzelne frühe Meldungen werfen den Plan nicht um; ab dem Check-in zählt, wer da ist.
    const auto gemeldet = static_cast<int>(t.meldungen.size());
    return gemeldet < 2 ? t.ablauf.schritt <= Ablaufschritt::Checkin : gemeldet < t.erwartetePaare && t.ablauf.schritt < Ablaufschritt::Checkin;
}

namespace {
const Heatregel *heatregelFuer(const Regelwerk &regeln, const Turnier &t)
{
    return regeln.verband == "WDSF" ? regeln.regeln.runden.heatregel(nachWdsfPlan(t, regeln) ? "" : t.wettbewerbsart, t.turnierform) : nullptr;
}
int hoechstensJeHeat(const Heatregel &h, const Flaeche *f, int paare, bool vorFinale, bool ajs)
{
    int je = vorFinale && h.hoechstensHalbfinale > 0 ? h.hoechstensHalbfinale : paare <= 48 && h.hoechstensAb48 > 0 ? h.hoechstensAb48 : h.hoechstens;
    if (je <= 0)
        je = std::max(1, paare);
    if (f && f->laenge > 0 && f->breite > 0 && h.quadratmeterJePaar > 0)
        je = std::min(je, std::max(1, static_cast<int>(f->laenge * f->breite / h.quadratmeterJePaar)));
    // Absolute Wertung (Chairperson's Handbook 4.2): höchstens sechs, nur nach einem Gleichstand sieben, damit es bei
    // zwei Heats im Halbfinale und vier im Viertelfinale bleibt (R2-WC-3).
    if (ajs)
        je = std::min(je, (vorFinale && paare > 12 && paare <= 14) || (!vorFinale && paare > 24 && paare <= 28) ? 7 : 6);
    return je;
}
std::vector<Planrunde> planrundenOhneHeats(const Veranstaltung &v, const Turnier &t);
} // namespace

int gruppenzahlDerRunde(const Veranstaltung &v, const Turnier &t, int flaecheId, int paare, bool vorFinale, bool ajs)
{
    const int je = zeitvorgabenDesTurniers(v, t, flaecheId).paareJeGruppe;
    const Heatregel *h = t.zeitvorgaben.paareJeGruppe ? nullptr : heatregelFuer(regelnDesTurniers(v, t), t);
    if (!h)
        return standardGruppenzahl(paare, je);
    const int n = standardGruppenzahl(paare, std::min(je, hoechstensJeHeat(*h, findeFlaeche(v, flaecheId), paare, vorFinale, ajs)));
    return vorFinale ? std::clamp(h->halbfinale, n, std::max(n, paare)) : n;
}

static std::string heathinweis(const Heatregel &h, const Flaeche *f, const Planrunde &r, int gruppen)
{
    const auto fundstelle = [&](const char *sonst) { return h.fundstelle.empty() ? std::string(sonst) : h.fundstelle; };
    if (r.vorFinale && gruppen < h.halbfinale) {
        if (!h.halbfinaleEinHeatErlaubt)
            return satz("Das Halbfinale wird bei dieser Turnierform in mindestens %1 Heats getanzt (%2).", h.halbfinale, fundstelle("Rules E.8.1.4"));
        if (h.einHeatAbQuadratmeter > 0 && !(f && f->laenge * f->breite >= h.einHeatAbQuadratmeter))
            return satz("Ein Halbfinale in einem Heat ist bei dieser Turnierform erst ab %1 m² Fläche erlaubt (%2).", h.einHeatAbQuadratmeter, fundstelle("Rules B.3.5"));
    }
    const int je = hoechstensJeHeat(h, f, r.paare, r.vorFinale, r.ajs);
    const int groesste = (r.paare + gruppen - 1) / gruppen;
    if (groesste <= je)
        return {};
    if (r.ajs && groesste <= hoechstensJeHeat(h, f, r.paare, r.vorFinale, false))
        return satz("Bei absoluter Wertung tanzen höchstens %1 Paare je Heat (Chairperson's Handbook 4.2).", je);
    return satz("Bei dieser Turnierform, Rundengröße und Fläche tanzen höchstens %1 je Heat (%2).", je, fundstelle("Rules B.3.5"));
}

std::string heathinweis(const Veranstaltung &v, const Turnier &t, int rundenIndex, int gruppen)
{
    const Heatregel *h = heatregelFuer(regelnDesTurniers(v, t), t);
    if (!h || gruppen < 1)
        return {};
    for (const Planrunde &r : planrunden(v, t)) {
        if (r.rundenIndex != rundenIndex || phasentypDerArt(r.art) != Phasentyp::Auswahl || r.generalLook || r.einzelvortrag)
            continue;
        if (std::string s = heathinweis(*h, findeFlaeche(v, t.flaecheId), r, gruppen); !s.empty())
            return s;
    }
    return {};
}

std::vector<Planrunde> planrunden(const Veranstaltung &v, const Turnier &t)
{
    std::vector<Planrunde> liste = planrundenOhneHeats(v, t);
    for (std::size_t i = 0; i < liste.size(); ++i) {
        Planrunde &r = liste[i];
        r.vorFinale = phasentypDerArt(r.art) == Phasentyp::Auswahl && !r.generalLook && i + 1 < liste.size() && liste[i + 1].kennung == "endrunde";
        // Noch nicht angelegt: wie ajsRundentypImTurnier, die erste Runde nur als Halbfinale bis zwölf Paare.
        r.ajs = r.rundenIndex >= 0 ? istAjsRunde(t.runden[static_cast<std::size_t>(r.rundenIndex)])
                                   : phasentypDerArt(r.art) == Phasentyp::Auswahl && !r.generalLook && (i > 0 || (r.vorFinale && r.paare <= 12))
                                         && ajsVorgesehen(regelnDesTurniers(v, t), t, r.paare, false).vorgesehen;
        r.gruppen = r.einzelvortrag ? r.paare
                   : r.gruppengroesse > 0 ? standardGruppenzahl(r.paare, r.gruppengroesse)
                   : phasentypDerArt(r.art) == Phasentyp::Platzierung ? standardGruppenzahl(r.paare, zeitvorgabenDesTurniers(v, t, t.flaecheId).paareJeGruppe) // Heatregeln gelten vor dem Finale
                                                                      : gruppenzahlDerRunde(v, t, t.flaecheId, r.paare, r.vorFinale, r.ajs);
    }
    return liste;
}

namespace {
// Größer ist das kleinste Feld mit Runden in keinem Regelwerk; begrenzt die Suche.
constexpr int kGroesstesVorlaeufigesFeld = 12;
// Kommen noch Meldungen? Vor dem Check-in immer, auch nach Abmeldungen; während des Check-ins
// nur, wenn es nie ein Feld gab. Danach zählt, wer da ist.
bool wartetAufMeldungen(const Turnier &t)
{
    return t.runden.empty() && (t.ablauf.schritt < Ablaufschritt::Checkin || (t.ablauf.schritt == Ablaufschritt::Checkin && t.meldungen.size() < 2));
}

// Die Runden eines Turniers: erst die angelegten, dann der Rest aus dem Rundenplan.
class Rundenplaner
{
public:
    Rundenplaner(const Turnier &t, const Regelwerk &regeln) : m_t(t), m_regeln(regeln), m_bezug(ablaufDesTurniers(t, regeln, false)) {}

    std::vector<Planrunde> plane()
    {
        for (int i = 0; i < static_cast<int>(m_t.runden.size()); ++i)
            fuegeAn(angelegteRunde(i));
        if (!platzierungErreicht(m_t)) {
            const std::vector<GeplanteRunde> plan = restplan();
            for (const GeplanteRunde &g : plan)
                fuegeAn(geplanteRunde(g, &g == &plan.back()));
        }
        return std::move(m_liste);
    }

private:
    void fuegeAn(Planrunde r)
    {
        const std::string grund = r.kennung;
        for (int n = 2; std::any_of(m_liste.begin(), m_liste.end(), [&](const Planrunde &x) { return x.kennung == r.kennung; }); ++n)
            r.kennung = grund + "-" + std::to_string(n);
        m_liste.push_back(std::move(r));
    }

    std::string kennungDerAuswahlrunde()
    {
        return m_auswahlrunden++ == 0 ? std::string("vorrunde") : "zwischenrunde-" + std::to_string(++m_zwischenrunden);
    }

    const Phase *phase(const std::string &id) const { return m_bezug.ablauf && !m_bezug.implizit ? m_bezug.ablauf->phase(id) : nullptr; }

    void setzePhasenangaben(Planrunde &r, const std::string &id) const
    {
        const Phase *ph = phase(id);
        if (!ph)
            return;
        r.tanzdauer = ph->tanzdauerBis;
        std::copy_if(ph->durchgaenge.begin(), ph->durchgaenge.end(), std::back_inserter(r.durchgaenge), [](const Phase::Durchgang &d) { return !d.kann; });
        r.gruppengroesse = ph->gruppengroesse();
    }

    // Angelegte Runde mit ihren tatsächlichen Werten.
    Planrunde angelegteRunde(int i)
    {
        const Runde &r = m_t.runden[static_cast<std::size_t>(i)];
        const std::string id = phaseDerRunde(m_t, i);
        Planrunde p;
        p.art = r.art;
        p.generalLook = istGeneralLook(r);
        p.paare = static_cast<int>(r.startnummern.size());
        p.taenze = effektiveTaenze(m_t, r);
        p.rundenIndex = i;
        p.einzelvortrag = r.einzelvortrag;
        setzePhasenangaben(p, id);
        ++m_getanzt[id];
        for (const auto &tanz : hatSolotaenze(m_t, r) ? Auslosung{} : r.auslosung.gruppen) // Auftritte im Solotanz sind keine Gruppen
            p.gruppenJeTanz.push_back(static_cast<int>(tanz.size()));
        if (istDuellfinale(r) && p.gruppenJeTanz.empty())
            p.gruppenJeTanz.assign(p.taenze.size(), 3); // steht schon vor dem Losen fest
        if (istPlatzierungsrunde(r)) {
            const bool weiterePhase = r.plaetze.ab > 1 || !r.plaetze.anschliessendAn.empty();
            p.kennung = weiterePhase ? id : "endrunde";
        } else {
            p.kennung = istHoffnungsrunde(m_t, i) ? std::string("hoffnungsrunde") : kennungDerAuswahlrunde();
        }
        return p;
    }

    Planrunde geplanteRunde(const GeplanteRunde &g, bool letzte)
    {
        Planrunde p;
        p.art = g.art;
        p.generalLook = g.generalLook;
        p.paare = g.paare;
        p.erwartet = rechnetMitErwarteten(m_t);
        p.vorlaeufig = m_vorlaeufig;
        p.taenze = m_t.taenze;
        setzePhasenangaben(p, g.phase);
        if (const Phase *ph = phase(g.phase))
            if (auto eigene = taenzeDerPhase(m_t, *ph, m_getanzt[g.phase]++); !eigene.empty())
                p.taenze = std::move(eigene);
        p.einzelvortrag = g.einzelvortrag;
        const bool weiterePhase = !letzte && !g.phase.empty(); // Kleines Finale vor dem Großen
        if (phasentypDerArt(g.art) == Phasentyp::Platzierung)
            p.kennung = weiterePhase ? g.phase : std::string("endrunde");
        else
            p.kennung = kennungDerAuswahlrunde();
        return p;
    }

    std::vector<GeplanteRunde> planMit(int paare) const // so viele namenlose Meldungen, nur für diese Rechnung
    {
        Turnier probe = m_t;
        probe.meldungen.assign(static_cast<std::size_t>(paare), Meldung{});
        for (std::size_t i = 0; i < probe.meldungen.size(); ++i)
            probe.meldungen[i].startnummer = static_cast<int>(i) + 1;
        return rundenplanDesTurniers(probe, false, m_regeln);
    }

    std::vector<GeplanteRunde> ganzerPlan()
    {
        if (rechnetMitErwarteten(m_t))
            return planMit(m_t.erwartetePaare);
        const bool nurAnwesende = m_t.runden.empty() && m_t.ablauf.schritt > Ablaufschritt::Checkin
                                  && static_cast<int>(nummernErsteRunde(m_t, true).size()) >= mindestpaareAmTurniertag(m_t, m_regeln);
        std::vector<GeplanteRunde> plan = rundenplanDesTurniers(m_t, nurAnwesende, m_regeln);
        // Noch (fast) niemand gemeldet: das kleinste Feld, für das es Runden gibt.
        if (plan.empty() && wartetAufMeldungen(m_t)) {
            const auto startend = static_cast<int>(std::count_if(m_t.meldungen.begin(), m_t.meldungen.end(), startet));
            for (int n = startend + 1; n <= kGroesstesVorlaeufigesFeld && plan.empty(); ++n)
                plan = planMit(n);
            m_vorlaeufig = !plan.empty();
        }
        return plan;
    }

    std::vector<GeplanteRunde> restplan()
    {
        std::vector<GeplanteRunde> plan = ganzerPlan();
        const GeplanteRunde letzteGeplante = plan.empty() ? GeplanteRunde{Rundenart::Endrunde, m_regeln.regeln.runden.endrundePaare} : plan.back();
        plan.erase(plan.begin(), plan.begin() + std::min(plan.size(), static_cast<std::size_t>(m_auswahlrunden)));
        if (!m_t.runden.empty() && !hatEigenenRundenplan(m_t, m_regeln))
            setzeSchnittEin(plan);
        passeRestplanAn(m_t, plan, letzteGeplante, m_regeln);
        return plan;
    }

    // Ein schon gewählter Schnitt geht dem Plan vor: er bestimmt Paarzahl
    // und Art der nächsten Runde. Ohne Plan (Kreuzvorgabe von Hand) die Vorgabe.
    void setzeSchnittEin(std::vector<GeplanteRunde> &plan) const
    {
        const int ri = static_cast<int>(m_t.runden.size()) - 1;
        const Runde &letzte = m_t.runden.back();
        const int schnitt = letzte.schnitt > 0 ? letzte.schnitt : plan.empty() ? zielDerRunde(letzte) : 0;
        if (schnitt <= 0)
            return;
        GeplanteRunde naechste;
        naechste.art = zielFuerSchnitt(m_t, ri, schnitt, m_regeln);
        naechste.paare = schnitt + static_cast<int>(sternchenInFolgerunde(m_t, ri, m_regeln).size()
                                                    + wdsfGesetzteInFolgerunde(m_t, ri, m_regeln).size());
        if (phasentypDerArt(naechste.art) == Phasentyp::Platzierung) {
            plan = {naechste};
            return;
        }
        if (plan.empty())
            plan.push_back({Rundenart::Endrunde, m_regeln.regeln.runden.endrundePaare});
        if (phasentypDerArt(plan.front().art) == Phasentyp::Platzierung)
            plan.insert(plan.begin(), naechste);
        else
            plan.front() = naechste;
    }

    const Turnier &m_t;
    const Regelwerk &m_regeln;
    const Ablaufbezug m_bezug;
    std::vector<Planrunde> m_liste;
    std::map<std::string, int> m_getanzt; // Runden je Phase, für Tänze im Wechsel
    int m_zwischenrunden = 0, m_auswahlrunden = 0;
    bool m_vorlaeufig = false;
};

std::vector<Planrunde> planrundenOhneHeats(const Veranstaltung &v, const Turnier &t)
{
    if (t.ablauf.zustand == Ablaufzustand::Ausgefallen || fuehrendesTurnier(v, t))
        return {};
    return Rundenplaner(t, regelnDesTurniers(v, t)).plane();
}

} // namespace

std::string planrundenName(const std::string &kennung, bool generalLook)
{
    if (generalLook)
        return "General Look";
    if (kennung == "vorrunde")
        return "Vorrunde";
    if (kennung == "hoffnungsrunde")
        return "Hoffnungsrunde";
    if (kennung == "endrunde")
        return "Endrunde";
    const std::string zr = "zwischenrunde-";
    if (kennung.starts_with(zr))
        return satz("%1. Zwischenrunde", kennung.substr(zr.size()));
    // Weitere Platzierungsphase: „kleines-finale“ → „Kleines Finale“.
    std::string name = kennung;
    bool anfang = true;
    for (char &c : name) {
        if (c == '-')
            c = ' ';
        else if (anfang && c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
        anfang = c == ' ';
    }
    return name;
}

std::string planrundenName(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool generalLook)
{
    if (generalLook || !kennung.starts_with("zwischenrunde-") || verbandDesTurniers(t) != Verband::WDSF) // nur WDSF
        return planrundenName(kennung, generalLook);
    const auto runden = planrunden(v, t);
    const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.kennung == kennung; });
    if (r == runden.end())
        return planrundenName(kennung);
    if (r->rundenIndex >= 0)
        return rundenName(t, r->rundenIndex);
    int danach = 0; // weitere Zwischenrunden bis zur Endrunde
    for (auto x = r + 1; x != runden.end() && phasentypDerArt(x->art) != Phasentyp::Platzierung; ++x)
        danach += x->kennung.starts_with("zwischenrunde-");
    return danach == 0 ? "Halbfinale" : danach == 1 ? "Viertelfinale" : planrundenName(kennung);
}

std::vector<Rundenstation> rundenstationen(const Veranstaltung &v, const Turnier &t)
{
    std::vector<Rundenstation> liste;
    if (t.runden.empty())
        return liste;
    for (const Planrunde &p : planrunden(v, t))
        liste.push_back({p.kennung, p.generalLook, p.paare, p.rundenIndex});
    const int angelegt = static_cast<int>(t.runden.size());
    if (liste.empty()) // ausgefallen oder in einem anderen Turnier geführt: kein Plan
        for (int i = 0; i < angelegt; ++i)
            liste.push_back({{}, false, static_cast<int>(t.runden[static_cast<std::size_t>(i)].startnummern.size()), i});

    const Turnierzustand turnier = anzeigestand(v, t).zustand;
    // Ohne geführten Ablauf (ältere Dateien) ist die letzte angelegte Runde die laufende.
    const bool gefuehrt = t.ablauf.zustand == Ablaufzustand::Laeuft && t.ablauf.runde >= 0;
    const int aktuell = gefuehrt ? t.ablauf.runde : angelegt - 1;
    for (int i = 0; i < static_cast<int>(liste.size()); ++i) {
        Rundenstation &s = liste[static_cast<std::size_t>(i)];
        const bool beendet = s.rundenIndex >= 0 && !t.runden[static_cast<std::size_t>(s.rundenIndex)].beendet.empty();
        if (turnier == Turnierzustand::Ausgefallen)
            s.zustand = beendet ? Turnierzustand::Abgeschlossen : Turnierzustand::Ausgefallen;
        else if (turnier == Turnierzustand::Abgeschlossen)
            s.zustand = s.rundenIndex >= 0 ? Turnierzustand::Abgeschlossen : Turnierzustand::NichtBegonnen;
        else if (i == aktuell)
            s.zustand = Turnierzustand::Laeuft;
        else if (i < aktuell || beendet) // beendet hinter der laufenden: Rückkehr zur Korrektur
            s.zustand = Turnierzustand::Abgeschlossen;
    }
    return liste;
}

bool istLateintanz(const std::string &t)
{
    static const std::set<std::string> namen{"Samba", "Cha-Cha-Cha", "Cha Cha Cha", "Rumba", "Paso Doble", "Jive", "SB", "SA", "CC", "RB", "RU", "PD", "JV", "JI"};
    return namen.contains(t);
}
bool hatSektionswechsel(const std::vector<std::string> &l)
{
    return std::any_of(l.begin(), l.end(), istLateintanz) && !std::all_of(l.begin(), l.end(), istLateintanz);
}

Rundenpause pauseZwischen(const Veranstaltung &v, const Turnier &t, const Planrunde &vorher, const Planrunde &naechste)
{
    GeplanteRunde g;
    g.generalLook = vorher.generalLook;
    const Pausenvorgabe p = pausenvorgabe(t, g, regelnDesTurniers(v, t), naechste.art);
    return {p.minuten, p.pflicht};
}

// --- Berechnung ----------------------------------------------------------------

int rundendauer(int taenze, int gruppen, int faktor, int zuschlag)
{
    return (taenze * gruppen * faktor + 59) / 60 * 60 + zuschlag;
}

int tanzdauer(int gruppen, int faktor, int zuschlag) { return gruppen * faktor + zuschlag; }

const Planzeit *Zeitplanrechnung::zeit(int id) const
{
    const auto it = std::find_if(zeiten.begin(), zeiten.end(), [id](const Planzeit &z) { return z.positionId == id; });
    return it == zeiten.end() ? nullptr : &*it;
}

namespace {

class Planrechnung
{
public:
    explicit Planrechnung(const Veranstaltung &v) : m_v(v), m_k(v) {}

    Zeitplanrechnung rechne()
    {
        for (const Zeitplantag &tag : m_v.zeitplan.tage) {
            Zeit uhr = liesUhrzeit(tag.tag, tag.beginn);
            for (const Zeitplanposition &p : tag.positionen) {
                const Bedeutung b = m_k.bedeutung(p);
                Planzeit z = angaben(p, b);
                if (uhr) {
                    // Eine entfallene Runde hält den Plan auch mit „nicht vor“ nicht auf.
                    if (const Zeit nv = liesUhrzeit(tag.tag, p.nichtVor); nv && !b.ohneRunde)
                        uhr = std::max(*uhr, *nv);
                    const Sekunden start = *uhr;
                    uhr = start + b.dauer;
                    z.start = schreibe(start);
                    z.ende = schreibe(uhr);
                    if (b.runde)
                        merke(p, start, *uhr);
                }
                m_e.zeiten.push_back(std::move(z));
            }
        }
        for (int id : m_turniere)
            pruefePausen(*findeTurnier(m_v, id));
        return std::move(m_e);
    }

private:
    // Zeitraum einer eingeplanten Runde (aufgeteilt: über alle Tanzblöcke).
    struct Raum {
        Sekunden start = 0, ende = 0;
        int ersteId = 0, letzteId = 0;
    };

    static Planzeit angaben(const Zeitplanposition &p, const Bedeutung &b)
    {
        Planzeit z;
        z.positionId = p.id;
        z.gruppen = b.gruppen;
        if (b.runde) {
            z.paare = b.runde->paare;
            z.erwartet = b.runde->erwartet;
            z.vorlaeufig = b.runde->vorlaeufig;
            z.generalLook = b.runde->generalLook;
            z.taenze = Kontext::taenze(p, *b.runde);
            if (p.art == Positionsart::Tanz)
                z.taenze = {z.taenze[static_cast<std::size_t>(p.tanz)]};
        }
        z.dauer = b.dauer;
        z.ohneRunde = b.ohneRunde;
        z.aufteilungVorgeschlagen = b.aufteilen;
        return z;
    }

    void merke(const Zeitplanposition &p, Sekunden start, Sekunden ende)
    {
        m_turniere.insert(p.turnierId);
        const auto [it, neu] = m_raeume.try_emplace({p.turnierId, p.runde}, Raum{start, ende, p.id, p.id});
        if (neu)
            return;
        Raum &r = it->second;
        if (start < r.start) {
            r.start = start;
            r.ersteId = p.id;
        }
        if (ende >= r.ende) {
            r.ende = ende;
            r.letzteId = p.id;
        }
    }

    void pruefePausen(const Turnier &t)
    {
        const Planrunde *vorher = nullptr;
        for (const Planrunde &r : m_k.runden(t.id)) {
            const auto jetzt = m_raeume.find({t.id, r.kennung});
            if (jetzt == m_raeume.end())
                continue; // nicht eingeplant
            if (vorher) {
                const Raum &a = m_raeume.at({t.id, vorher->kennung});
                const Rundenpause soll = pauseZwischen(m_v, t, *vorher, r);
                const Sekunden pause = jetzt->second.start - a.ende;
                if (pause < soll.minuten * 60)
                    m_e.warnungen.push_back({jetzt->second.ersteId, a.letzteId,
                                             static_cast<int>(pause >= 0 ? pause / 60 : -((59 - pause) / 60)), soll.minuten,
                                             soll.pflicht});
            }
            vorher = &r;
        }
    }

    const Veranstaltung &m_v;
    Kontext m_k;
    std::map<std::pair<int, std::string>, Raum> m_raeume;
    std::set<int> m_turniere;
    Zeitplanrechnung m_e;
};

} // namespace

Zeitplanrechnung berechneZeitplan(const Veranstaltung &v)
{
    return Planrechnung(v).rechne();
}

int gruppenvorschlag(const Veranstaltung &v, const Turnier &t, int rundenIndex)
{
    int flaeche = t.flaecheId, jeGruppe = 0, gruppengroesse = 0;
    bool vorFinale = false, ajs = false;
    for (const Planrunde &r : planrunden(v, t)) {
        if (r.rundenIndex != rundenIndex)
            continue;
        vorFinale = r.vorFinale;
        ajs = r.ajs;
        gruppengroesse = r.gruppengroesse;
        for (const Zeitplantag &tag : v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                if (istRundenblock(p) && p.turnierId == t.id && p.runde == r.kennung && jeGruppe == 0) {
                    if (p.gruppen > 0)
                        return std::clamp(p.gruppen, 1, std::max(1, r.paare));
                    flaeche = tag.flaecheId;
                    jeGruppe = p.paareJeGruppe;
                }
    }
    const int paare = rundenIndex >= 0 && rundenIndex < static_cast<int>(t.runden.size())
                          ? static_cast<int>(t.runden[static_cast<std::size_t>(rundenIndex)].startnummern.size())
                          : 0;
    if (jeGruppe == 0)
        jeGruppe = gruppengroesse;
    return jeGruppe > 0 ? standardGruppenzahl(paare, jeGruppe) : gruppenzahlDerRunde(v, t, flaeche, paare, vorFinale, ajs);
}

// --- Planen ----------------------------------------------------------------------

const Zeitplanposition *findePosition(const Zeitplan &z, int id)
{
    const auto o = ortDerPosition(z, id);
    return o ? &z.tage[o->tag].positionen[o->stelle] : nullptr;
}
Zeitplanposition *findePosition(Zeitplan &z, int id)
{
    return const_cast<Zeitplanposition *>(findePosition(static_cast<const Zeitplan &>(z), id));
}

Zeitplantag &zeitplantag(Zeitplan &z, const std::string &tag, int flaecheId)
{
    for (Zeitplantag &t : z.tage)
        if (t.tag == tag && t.flaecheId == flaecheId)
            return t;
    z.tage.push_back({tag, flaecheId, {}, {}});
    return z.tage.back();
}

int naechstePositionId(const Zeitplan &z)
{
    int n = 1;
    for (const Zeitplantag &t : z.tage)
        n = std::max(n, naechsteId(t.positionen));
    return n;
}

std::vector<Zeitplanposition> positionenDesTurniers(const Veranstaltung &v, int turnierId)
{
    const Turnier *t = findeTurnier(v, turnierId);
    if (!t)
        return {};
    auto eingeplant = [&](Positionsart art, const std::string &runde) {
        for (const Zeitplantag &tag : v.zeitplan.tage)
            for (const Zeitplanposition &p : tag.positionen)
                if (p.turnierId == turnierId && p.runde == runde
                    && (art == Positionsart::Siegerehrung ? p.art == art : istRundenblock(p)))
                    return true;
        return false;
    };
    std::vector<Zeitplanposition> liste;
    const auto runden = planrunden(v, *t);
    for (const Planrunde &r : runden) {
        if (eingeplant(Positionsart::Runde, r.kennung))
            continue;
        Zeitplanposition p;
        p.turnierId = turnierId;
        p.runde = r.kennung;
        liste.push_back(std::move(p));
    }
    if (!runden.empty() && !eingeplant(Positionsart::Siegerehrung, {})) {
        Zeitplanposition p;
        p.art = Positionsart::Siegerehrung;
        p.turnierId = turnierId;
        liste.push_back(std::move(p));
    }
    return liste;
}

bool planeTurnierEin(Veranstaltung &v, int turnierId, const std::string &tag, int flaecheId)
{
    const Turnier *t = findeTurnier(v, turnierId);
    if (!t)
        return false;
    for (const Zeitplantag &z : v.zeitplan.tage)
        for (const Zeitplanposition &p : z.positionen)
            if (p.turnierId == turnierId)
                return false;
    auto neue = positionenDesTurniers(v, turnierId);
    if (neue.empty())
        return false;
    const auto runden = planrunden(v, *t);
    int id = naechstePositionId(v.zeitplan);
    Zeitplantag &z = zeitplantag(v.zeitplan, tag, flaecheId);
    if (!t->uhrzeit.empty() && (t->datum.empty() || t->datum == tag)) {
        if (z.positionen.empty() && z.beginn.empty())
            z.beginn = t->uhrzeit;
        else
            neue.front().nichtVor = t->uhrzeit;
    }
    for (std::size_t i = 0; i < neue.size(); ++i) {
        if (i > 0 && i < runden.size()) {
            if (const Rundenpause pv = pauseZwischen(v, *t, runden[i - 1], runden[i]); pv.minuten > 0) {
                Zeitplanposition pause;
                pause.id = id++;
                pause.art = Positionsart::FreierBlock;
                pause.titel = "Pause";
                pause.dauer = pv.minuten * 60;
                pause.startetVonSelbst = pause.endetVonSelbst = true;
                z.positionen.push_back(std::move(pause));
            }
        }
        neue[i].id = id++;
        z.positionen.push_back(std::move(neue[i]));
    }
    return true;
}

bool teileJeTanz(Veranstaltung &v, int positionId)
{
    const auto ort = ortDerPosition(v.zeitplan, positionId);
    if (!ort)
        return false;
    auto &liste = v.zeitplan.tage[ort->tag].positionen;
    const Zeitplanposition ganz = liste[ort->stelle];
    if (ganz.art != Positionsart::Runde)
        return false;
    Kontext k(v);
    const Bedeutung b = k.bedeutung(ganz);
    const int n = b.runde ? static_cast<int>(Kontext::taenze(ganz, *b.runde).size()) : 0;
    if (n < 2 || rundeGestartet(*b.turnier, *b.runde))
        return false;
    std::vector<Zeitplanposition> teile;
    int id = naechstePositionId(v.zeitplan);
    const std::vector<std::string> taenze = Kontext::taenze(ganz, *b.runde);
    const int umziehen = hatSektionswechsel(taenze)
                             ? zeitvorgabenDesTurniers(v, *b.turnier, v.zeitplan.tage[ort->tag].flaecheId).umziehpause : 0;
    // Eine übersteuerte Dauer enthält die Umziehpause.
    const int verteilen = ganz.dauer > umziehen ? ganz.dauer - umziehen : ganz.dauer;
    bool umgezogen = umziehen <= 0;
    for (int i = 0; i < n; ++i) {
        if (i > 0 && !umgezogen
            && istLateintanz(taenze[static_cast<std::size_t>(i)]) != istLateintanz(taenze[static_cast<std::size_t>(i - 1)])) {
            Zeitplanposition pause;
            pause.id = id++;
            pause.art = Positionsart::FreierBlock;
            pause.titel = kUmziehpause;
            pause.dauer = umziehen;
            pause.startetVonSelbst = pause.endetVonSelbst = true;
            teile.push_back(std::move(pause));
            umgezogen = true;
        }
        Zeitplanposition p = ganz;
        p.art = Positionsart::Tanz;
        p.tanz = i;
        if (i > 0) { // „nicht vor“ und veröffentlichter Beginn gelten für den ersten Tanz
            p.id = id++;
            p.nichtVor.clear();
            p.veroeffentlicht.clear();
        }
        if (ganz.dauer >= 0)
            p.dauer = verteilen / n + (i < verteilen % n ? 1 : 0);
        teile.push_back(std::move(p));
    }
    const auto stelle = liste.erase(liste.begin() + static_cast<std::ptrdiff_t>(ort->stelle));
    liste.insert(stelle, teile.begin(), teile.end());
    return true;
}

// Die Umziehpause zwischen den Tänzen steckt wieder in der Dauer der Runde. Liefert ihre Dauer.
static int entferneUmziehpausen(Zeitplantag &tag, const Zeitplanposition &muster)
{
    std::vector<Zeitplanposition> &l = tag.positionen;
    const auto tanz = [&](const Zeitplanposition &p) { return p.art == Positionsart::Tanz && gleicheRunde(p, muster); };
    const auto von = std::find_if(l.begin(), l.end(), tanz);
    if (von == l.end())
        return 0;
    const auto bis = std::find_if(l.rbegin(), l.rend(), tanz).base();
    int summe = 0;
    const auto rest = std::remove_if(von, bis, [&](const Zeitplanposition &p) {
        const bool pause = p.art == Positionsart::FreierBlock && p.titel == kUmziehpause && p.nichtVor.empty();
        if (pause)
            summe += std::max(0, p.dauer);
        return pause;
    });
    l.erase(rest, bis);
    return summe;
}

bool fasseTaenzeZusammen(Veranstaltung &v, int positionId)
{
    const Zeitplanposition *gewaehlt = findePosition(v.zeitplan, positionId);
    if (!gewaehlt || gewaehlt->art != Positionsart::Tanz)
        return false;
    const Zeitplanposition muster = *gewaehlt;
    Kontext k(v);
    if (const Planrunde *r = k.runde(muster); r && rundeGestartet(*findeTurnier(v, muster.turnierId), *r))
        return false;
    // An die Stelle des ersten Tanzblocks; die übrigen fallen weg.
    Zeitplanposition *erste = nullptr;
    int summe = 0;
    bool alleVonHand = true;
    for (Zeitplantag &tag : v.zeitplan.tage)
        for (Zeitplanposition &p : tag.positionen)
            if (p.art == Positionsart::Tanz && gleicheRunde(p, muster)) {
                alleVonHand = alleVonHand && p.dauer >= 0;
                summe += std::max(0, p.dauer);
                if (!erste || p.tanz < erste->tanz)
                    erste = &p;
            }
    const int ersteId = erste->id;
    for (Zeitplantag &tag : v.zeitplan.tage)
        summe += entferneUmziehpausen(tag, muster);
    erste = findePosition(v.zeitplan, ersteId);
    erste->art = Positionsart::Runde;
    erste->tanz = -1;
    erste->dauer = alleVonHand ? summe : -1;
    for (Zeitplantag &tag : v.zeitplan.tage)
        std::erase_if(tag.positionen,
                      [&](const Zeitplanposition &p) { return p.art == Positionsart::Tanz && gleicheRunde(p, muster); });
    return true;
}

// Fehlt die Runde oder einer ihrer Tänze im Plan? `nach`: letzte Position davor, danach die letzte dieser Runde.
static void pruefeRunde(const Zeitplan &plan, int turnierId, const Planrunde &r, int &nach, std::vector<Planabweichung> &liste)
{
    using Art = Planabweichung::Art;
    const Zeitplanposition *ganz = nullptr;
    std::map<int, const Zeitplanposition *> taenze;
    for (const Zeitplantag &tag : plan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            if (!istRundenblock(p) || p.turnierId != turnierId || p.runde != r.kennung)
                continue;
            if (p.art == Positionsart::Runde)
                ganz = &p;
            else
                taenze[p.tanz] = &p;
        }
    if (ganz) {
        nach = ganz->id;
        return;
    }
    if (taenze.empty()) {
        liste.push_back({Art::Fehlt, turnierId, r.kennung, -1, 0, nach});
        return;
    }
    const int n = static_cast<int>(Kontext::taenze(*taenze.begin()->second, r).size());
    for (int i = 0; i < n; ++i) {
        if (const auto it = taenze.find(i); it != taenze.end())
            nach = it->second->id;
        else
            liste.push_back({Art::Fehlt, turnierId, r.kennung, i, 0, nach});
    }
}

std::vector<Planabweichung> pruefeZeitplan(const Veranstaltung &v)
{
    using Art = Planabweichung::Art;
    std::vector<Planabweichung> liste;
    Kontext k(v);
    std::vector<int> turniere; // eingeplante, in der Reihenfolge des Plans
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            if (p.art == Positionsart::FreierBlock)
                continue;
            if (std::find(turniere.begin(), turniere.end(), p.turnierId) == turniere.end())
                turniere.push_back(p.turnierId);
            if (k.bedeutung(p).ohneRunde)
                liste.push_back({Art::Entfallen, p.turnierId, p.runde, p.tanz, p.id, 0});
        }
    for (int id : turniere) {
        int nach = 0; // letzte Position der Runde davor
        for (const Planrunde &r : k.runden(id))
            pruefeRunde(v.zeitplan, id, r, nach, liste);
    }
    return liste;
}

bool uebernimmAbweichung(Veranstaltung &v, const Planabweichung &a)
{
    const auto offen = pruefeZeitplan(v);
    if (std::find(offen.begin(), offen.end(), a) == offen.end())
        return false;
    if (a.art == Planabweichung::Art::Entfallen) {
        const Ort o = *ortDerPosition(v.zeitplan, a.positionId);
        auto &l = v.zeitplan.tage[o.tag].positionen;
        l.erase(l.begin() + static_cast<std::ptrdiff_t>(o.stelle));
        return true;
    }
    Zeitplanposition neu;
    neu.id = naechstePositionId(v.zeitplan);
    neu.turnierId = a.turnierId;
    neu.runde = a.runde;
    std::optional<Ort> ort; // dorthin einfügen
    if (a.nachPositionId != 0) {
        ort = ortDerPosition(v.zeitplan, a.nachPositionId);
        ++ort->stelle;
    }
    for (std::size_t i = 0; i < v.zeitplan.tage.size(); ++i) {
        const auto &l = v.zeitplan.tage[i].positionen;
        for (std::size_t j = 0; j < l.size(); ++j) {
            if (l[j].turnierId != a.turnierId || l[j].art == Positionsart::FreierBlock)
                continue;
            if (!ort)
                ort = Ort{i, j}; // vor die erste des Turniers
            if (a.tanz >= 0 && l[j].art == Positionsart::Tanz && l[j].runde == a.runde) {
                neu.taenze = l[j].taenze; // wie die anderen Tänze der Runde
                neu.gruppen = l[j].gruppen;
                neu.paareJeGruppe = l[j].paareJeGruppe;
            }
        }
    }
    if (a.tanz >= 0) {
        neu.art = Positionsart::Tanz;
        neu.tanz = a.tanz;
    }
    auto &l = v.zeitplan.tage[ort->tag].positionen;
    l.insert(l.begin() + static_cast<std::ptrdiff_t>(ort->stelle), std::move(neu));
    return true;
}

bool istFest(const Veranstaltung &v, int positionId)
{
    if (const Istzeit *i = istzeitDerPosition(v, positionId); i && (!i->start.empty() || !i->ende.empty()))
        return true;
    const Zeitplanposition *p = findePosition(v.zeitplan, positionId);
    if (!p || !istRundenblock(*p))
        return false;
    const Turnier *t = findeTurnier(v, p->turnierId);
    Kontext k(v);
    const Planrunde *r = t ? k.runde(*p) : nullptr;
    return r && r->rundenIndex >= 0 && !t->runden[static_cast<std::size_t>(r->rundenIndex)].beendet.empty();
}

std::vector<int> positionenMitPausen(const Zeitplan &z, int turnierId)
{
    std::vector<int> ids;
    for (const Zeitplantag &tag : z.tage) {
        std::vector<int> frei; // seit der letzten Position des Turniers
        bool offen = false;
        for (const Zeitplanposition &p : tag.positionen) {
            if (p.art == Positionsart::FreierBlock) {
                if (offen)
                    frei.push_back(p.id);
                continue;
            }
            offen = p.turnierId == turnierId;
            if (offen) {
                ids.insert(ids.end(), frei.begin(), frei.end());
                ids.push_back(p.id);
            }
            frei.clear();
        }
    }
    return ids;
}

namespace {

// Stelle vor `vorId`; -1, wenn es sie nicht gibt oder dahinter eine feste Position stünde.
std::ptrdiff_t einfuegestelle(const Veranstaltung &v, const std::vector<Zeitplanposition> &l, int vorId)
{
    auto it = l.end();
    if (vorId != 0) {
        it = std::find_if(l.begin(), l.end(), [vorId](const Zeitplanposition &p) { return p.id == vorId; });
        if (it == l.end())
            return -1;
    }
    if (std::any_of(it, l.end(), [&](const Zeitplanposition &p) { return istFest(v, p.id); }))
        return -1;
    return it - l.begin();
}

} // namespace

bool verschiebePositionen(Veranstaltung &v, const std::vector<int> &ids, const std::string &tag, int flaecheId, int vorId)
{
    std::set<int> satz(ids.begin(), ids.end());
    if (satz.empty() || std::any_of(satz.begin(), satz.end(), [&](int id) {
            return !findePosition(v.zeitplan, id) || istFest(v, id);
        }))
        return false;
    // Ziel innerhalb der Auswahl: die nächste nicht verschobene Position dahinter.
    if (satz.contains(vorId)) {
        const Ort o = *ortDerPosition(v.zeitplan, vorId);
        const auto &l = v.zeitplan.tage[o.tag].positionen;
        std::size_t j = o.stelle;
        while (j < l.size() && satz.contains(l[j].id))
            ++j;
        vorId = j < l.size() ? l[j].id : 0;
    }
    Zeitplan neu = v.zeitplan;
    std::vector<Zeitplanposition> bewegt;
    for (Zeitplantag &t : neu.tage)
        for (const Zeitplanposition &p : t.positionen)
            if (satz.contains(p.id))
                bewegt.push_back(p);
    for (Zeitplantag &t : neu.tage)
        std::erase_if(t.positionen, [&](const Zeitplanposition &p) { return satz.contains(p.id); });
    auto &ziel = zeitplantag(neu, tag, flaecheId).positionen;
    const auto stelle = einfuegestelle(v, ziel, vorId);
    if (stelle < 0)
        return false;
    ziel.insert(ziel.begin() + stelle, bewegt.begin(), bewegt.end());
    v.zeitplan = std::move(neu);
    return true;
}

int fuegePositionEin(Veranstaltung &v, Zeitplanposition p, const std::string &tag, int flaecheId, int vorId)
{
    Zeitplan neu = v.zeitplan;
    p.id = naechstePositionId(neu);
    auto &ziel = zeitplantag(neu, tag, flaecheId).positionen;
    const auto stelle = einfuegestelle(v, ziel, vorId);
    if (stelle < 0)
        return 0;
    const int id = p.id;
    ziel.insert(ziel.begin() + stelle, std::move(p));
    v.zeitplan = std::move(neu);
    return id;
}

int entfernePositionen(Veranstaltung &v, const std::vector<int> &ids)
{
    std::set<int> satz;
    for (int id : ids)
        if (findePosition(v.zeitplan, id) && !istFest(v, id))
            satz.insert(id);
    for (Zeitplantag &t : v.zeitplan.tage)
        std::erase_if(t.positionen, [&](const Zeitplanposition &p) { return satz.contains(p.id); });
    return static_cast<int>(satz.size());
}

namespace {

class Folgepruefung
{
public:
    explicit Folgepruefung(const Veranstaltung &v) : m_v(v), m_e(berechneZeitplan(v)) {}

    std::vector<Planverstoss> pruefe()
    {
        for (const Zeitplantag &tag : m_v.zeitplan.tage)
            for (std::size_t j = 0; j < tag.positionen.size(); ++j)
                nimm(tag, j);
        for (int id : m_turniere)
            pruefeTurnier(id);
        return std::move(m_liste);
    }

private:
    struct Lage {
        const Zeitplantag *tag = nullptr;
        std::size_t stelle = 0;
        const Planzeit *zeit = nullptr;
    };

    static bool frueher(const Lage &a, const Lage &b) // a beginnt vor b
    {
        if (a.tag == b.tag)
            return a.stelle < b.stelle;
        if (a.tag->tag != b.tag->tag)
            return a.tag->tag < b.tag->tag;
        return a.zeit->start < b.zeit->start;
    }

    void nimm(const Zeitplantag &tag, std::size_t stelle)
    {
        const Zeitplanposition &p = tag.positionen[stelle];
        const Planzeit *z = m_e.zeit(p.id);
        if (p.art == Positionsart::FreierBlock || z->ohneRunde)
            return;
        if (std::find(m_turniere.begin(), m_turniere.end(), p.turnierId) == m_turniere.end())
            m_turniere.push_back(p.turnierId);
        const Lage l{&tag, stelle, z};
        const auto [it, neu] = m_lagen.try_emplace({p.turnierId, p.runde}, l, l);
        if (neu)
            return;
        if (frueher(l, it->second.first))
            it->second.first = l;
        if (frueher(it->second.second, l))
            it->second.second = l;
    }

    void pruefeTurnier(int id)
    {
        std::vector<std::string> folge;
        for (const Planrunde &r : planrunden(m_v, *findeTurnier(m_v, id)))
            folge.push_back(r.kennung);
        folge.push_back({}); // Siegerehrung
        const Lage *vorher = nullptr;
        for (const std::string &runde : folge) {
            const auto it = m_lagen.find({id, runde});
            if (it == m_lagen.end())
                continue;
            if (vorher)
                vergleiche(id, runde, *vorher, it->second.first);
            vorher = &it->second.second;
        }
    }

    void vergleiche(int id, const std::string &runde, const Lage &vorher, const Lage &a)
    {
        using Art = Planverstoss::Art;
        // Andere Fläche am selben Tag: erst nach dem Ende der Runde davor.
        const bool andereFlaeche = a.tag != vorher.tag && a.tag->tag == vorher.tag->tag && !a.zeit->start.empty() && !vorher.zeit->ende.empty();
        if (frueher(a, vorher) || (andereFlaeche && a.zeit->start < vorher.zeit->ende)) {
            m_liste.push_back({Art::Reihenfolge, id, runde, a.zeit->positionId, vorher.zeit->positionId, 0, 0});
            return;
        }
        const auto w = std::find_if(m_e.warnungen.begin(), m_e.warnungen.end(), [&](const Pausenwarnung &x) {
            return x.positionId == a.zeit->positionId && x.pflicht;
        });
        if (w != m_e.warnungen.end())
            m_liste.push_back({Art::Pause, id, runde, w->positionId, w->vorherigeId, w->istMinuten, w->sollMinuten});
    }

    const Veranstaltung &m_v;
    const Zeitplanrechnung m_e;
    std::map<std::pair<int, std::string>, std::pair<Lage, Lage>> m_lagen; // je Runde bzw. Siegerehrung: erster und letzter Block
    std::vector<int> m_turniere;
    std::vector<Planverstoss> m_liste;
};

} // namespace

std::vector<Planverstoss> planverstoesse(const Veranstaltung &v)
{
    return Folgepruefung(v).pruefe();
}

std::optional<Planverstoss> neuerVerstoss(const Veranstaltung &vorher, const Veranstaltung &nachher)
{
    const auto alt = planverstoesse(vorher);
    for (const Planverstoss &n : planverstoesse(nachher))
        if (std::none_of(alt.begin(), alt.end(), [&](const Planverstoss &a) {
                return a.turnierId == n.turnierId && a.runde == n.runde && a.art >= n.art;
            }))
            return n;
    return std::nullopt;
}

namespace {

struct Besetzung {
    const Zeitplantag *tag;
    const Planzeit *zeit;
    int turnierId;
    std::vector<int> wr, starter; // sortiert
};

// Wer in der Runde tanzt; ohne angelegte Runde, wer nach heutigem Stand kommt.
bool tanzt(const Meldung &m, const Runde *runde)
{
    if (runde)
        return std::find(runde->startnummern.begin(), runde->startnummern.end(), m.startnummer) != runde->startnummern.end();
    return m.status != Meldestatus::Abgemeldet && m.anwesenheit != Anwesenheit::FehltEntschuldigt && m.anwesenheit != Anwesenheit::FehltUnentschuldigt;
}

std::vector<Besetzung> besetzungen(const Veranstaltung &v, const Zeitplanrechnung &e)
{
    Kontext k(v);
    std::vector<Besetzung> bloecke;
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            const Planzeit *z = e.zeit(p.id);
            const Planrunde *r = istRundenblock(p) ? k.runde(p) : nullptr;
            if (!r || z->ohneRunde || z->start.empty() || z->dauer <= 0)
                continue;
            const Turnier &t = *findeTurnier(v, p.turnierId);
            const Runde *runde = r->rundenIndex >= 0 ? &t.runden[static_cast<std::size_t>(r->rundenIndex)] : nullptr;
            Besetzung b{&tag, z, t.id, runde ? effektiveWertungsrichter(t, *runde) : t.wertungsrichterIds, {}};
            for (const Meldung &m : t.meldungen)
                if (tanzt(m, runde))
                    b.starter.push_back(m.starterId);
            std::sort(b.wr.begin(), b.wr.end());
            std::sort(b.starter.begin(), b.starter.end());
            bloecke.push_back(std::move(b));
        }
    return bloecke;
}

} // namespace

std::vector<Planueberschneidung> pruefeUeberschneidungen(const Veranstaltung &v)
{
    const Zeitplanrechnung e = berechneZeitplan(v);
    const std::vector<Besetzung> bloecke = besetzungen(v, e);
    std::vector<Planueberschneidung> liste;
    for (std::size_t i = 0; i < bloecke.size(); ++i)
        for (std::size_t j = i + 1; j < bloecke.size(); ++j) {
            const Besetzung &a = bloecke[i], &b = bloecke[j];
            if (a.tag == b.tag || a.turnierId == b.turnierId || a.zeit->start >= b.zeit->ende || b.zeit->start >= a.zeit->ende)
                continue;
            Planueberschneidung u{a.zeit->positionId, b.zeit->positionId, {}, {}};
            std::set_intersection(a.wr.begin(), a.wr.end(), b.wr.begin(), b.wr.end(), std::back_inserter(u.wertungsrichterIds));
            std::set_intersection(a.starter.begin(), a.starter.end(), b.starter.begin(), b.starter.end(),
                                  std::back_inserter(u.starterIds));
            if (!u.wertungsrichterIds.empty() || !u.starterIds.empty())
                liste.push_back(std::move(u));
        }
    return liste;
}

bool abweichendVomVeroeffentlichten(const Veranstaltung &v)
{
    const Zeitplanrechnung e = berechneZeitplan(v);
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen)
            if (p.veroeffentlicht != e.zeit(p.id)->start)
                return true;
    return false;
}

void veroeffentlicheZeitplan(Veranstaltung &v, const std::string &jetzt)
{
    const Zeitplanrechnung e = berechneZeitplan(v);
    for (Zeitplantag &tag : v.zeitplan.tage)
        for (Zeitplanposition &p : tag.positionen)
            p.veroeffentlicht = e.zeit(p.id)->start;
    v.zeitplan.veroeffentlichtUm = jetzt;
}

void entferneTurnierAusZeitplan(Veranstaltung &v, int turnierId)
{
    for (Zeitplantag &tag : v.zeitplan.tage)
        std::erase_if(tag.positionen, [turnierId](const Zeitplanposition &p) {
            return p.art != Positionsart::FreierBlock && p.turnierId == turnierId;
        });
}

void entferneFlaecheAusZeitplan(Veranstaltung &v, int flaecheId)
{
    auto &tage = v.zeitplan.tage;
    for (std::size_t i = 0; i < tage.size();) {
        if (flaecheId == 0 || tage[i].flaecheId != flaecheId) {
            ++i;
            continue;
        }
        // „Ohne Fläche“; gibt es den Plan dafür am selben Tag schon, dort anhängen.
        const auto ziel = std::find_if(tage.begin(), tage.end(),
                                       [&](const Zeitplantag &t) { return t.flaecheId == 0 && t.tag == tage[i].tag; });
        if (ziel == tage.end()) {
            tage[i].flaecheId = 0;
            ++i;
            continue;
        }
        auto &quelle = tage[i].positionen;
        ziel->positionen.insert(ziel->positionen.end(), quelle.begin(), quelle.end());
        tage.erase(tage.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

// --- Turniertag --------------------------------------------------------------------

const Istzeit *istzeitDerPosition(const Veranstaltung &v, int positionId)
{
    return istzeit(const_cast<Veranstaltung &>(v), positionId, false); // ohne `anlegen` nur lesend
}

bool startePosition(Veranstaltung &v, int positionId, const std::string &jetzt, bool geschaetzt)
{
    if (!lies(jetzt))
        return false;
    Istzeit *i = istzeit(v, positionId, true);
    if (!i || !i->start.empty())
        return false;
    *i = {jetzt, {}, geschaetzt};
    return true;
}

bool beendePosition(Veranstaltung &v, int positionId, const std::string &jetzt)
{
    Istzeit *i = istzeit(v, positionId, false);
    if (!lies(jetzt) || !i || i->start.empty() || !i->ende.empty())
        return false;
    i->ende = jetzt;
    return true;
}

bool nimmStartZurueck(Veranstaltung &v, int positionId)
{
    Istzeit *i = istzeit(v, positionId, false);
    if (!i || i->start.empty())
        return false;
    *i = {};
    return true;
}

// Letztes Signal eines Blocks: Start, Ende oder das Ende seiner Runde.
static Zeit letztesSignal(const Veranstaltung &v, Kontext &k, const Zeitplanposition &q)
{
    const Istzeit *ist = istzeitDerPosition(v, q.id);
    const Zeit signal = ist ? lies(ist->ende.empty() ? ist->start : ist->ende) : Zeit();
    if (!istRundenblock(q))
        return signal;
    const Bedeutung x = k.bedeutung(q);
    if (!x.turnier || !x.runde || x.runde->rundenIndex < 0)
        return signal;
    const Zeit ende = lies(x.turnier->runden[static_cast<std::size_t>(x.runde->rundenIndex)].beendet);
    return ende && (!signal || *ende > *signal) ? ende : signal;
}

// Eine vergangene Pause schöbe alles dahinter auf jetzt (R2-MT-5). Annahme: Überholt ist sie zwei Stunden nach ihrem
// geplanten Ende; lief davor noch ein Block, zählt dessen letztes Signal, damit ein verspäteter Tag nicht hängen bleibt.
static std::string hindernisDesFreienBlocks(const Veranstaltung &v, const Zeitplantag &tag, std::size_t stelle, Sekunden uhr)
{
    constexpr Sekunden kUeberholt = 2 * 3600;
    const Zeitplanrechnung plan = berechneZeitplan(v);
    const Planzeit *z = plan.zeit(tag.positionen[stelle].id);
    Zeit zuletzt = z ? lies(z->ende) : Zeit();
    Kontext k(v);
    for (std::size_t i = 0; i < tag.positionen.size(); ++i) {
        const Zeit signal = letztesSignal(v, k, tag.positionen[i]);
        if (signal && i > stelle)
            return satz("Ein späterer Block hat schon begonnen.");
        if (signal && i < stelle && (!zuletzt || *signal > *zuletzt))
            zuletzt = signal;
    }
    return zuletzt && uhr > *zuletzt + kUeberholt ? satz("Die geplante Zeit des Blocks ist längst vorbei.") : std::string();
}

std::string startHindernis(const Veranstaltung &v, int positionId, const std::string &jetzt)
{
    const auto ort = ortDerPosition(v.zeitplan, positionId);
    const Zeit uhr = lies(jetzt);
    if (!ort || !uhr)
        return satz("Der Block steht nicht im Zeitplan.");
    const Zeitplantag &tag = v.zeitplan.tage[ort->tag];
    const Zeitplanposition &p = tag.positionen[ort->stelle];
    const Zeit mitternacht = lies(tag.tag + "T00:00");
    if (!mitternacht || *uhr < *mitternacht || *uhr >= *mitternacht + 30 * 3600)
        return satz("Der Block ist für einen anderen Tag geplant.");
    if (const Istzeit *i = istzeitDerPosition(v, positionId); i && !i->start.empty())
        return i->ende.empty() ? satz("Der Block hat schon begonnen.") : satz("Der Block ist schon beendet.");
    if (p.art == Positionsart::FreierBlock)
        return hindernisDesFreienBlocks(v, tag, ort->stelle, *uhr);
    Kontext k(v);
    const Bedeutung b = k.bedeutung(p);
    if (b.ohneRunde)
        return satz("Die Runde entfällt nach heutigem Stand.");
    if (b.turnier->ablauf.zustand == Ablaufzustand::Abgeschlossen)
        return satz("Das Turnier ist schon abgeschlossen.");
    if (p.art == Positionsart::Siegerehrung)
        return {};
    if (b.runde->rundenIndex < 0)
        return satz("Die Runde ist noch nicht angelegt.");
    const std::size_t ri = static_cast<std::size_t>(b.runde->rundenIndex);
    if (!b.turnier->runden[ri].beendet.empty() || ri + 1 < b.turnier->runden.size())
        return satz("Die Runde ist schon beendet.");
    return {};
}

static int positionDerSiegerehrung(const Zeitplan &plan, int turnierId)
{
    for (const Zeitplantag &tag : plan.tage)
        for (const Zeitplanposition &p : tag.positionen)
            if (p.turnierId == turnierId && p.art == Positionsart::Siegerehrung)
                return p.id;
    return 0;
}

int positionDerRunde(const Veranstaltung &v, int turnierId, int rundenIndex, int tanz)
{
    const Turnier *t = findeTurnier(v, turnierId);
    if (!t)
        return 0;
    if (rundenIndex < 0)
        return positionDerSiegerehrung(v.zeitplan, turnierId);
    const auto runden = planrunden(v, *t);
    const auto r = std::find_if(runden.begin(), runden.end(), [&](const Planrunde &x) { return x.rundenIndex == rundenIndex; });
    if (r == runden.end())
        return 0;
    const Zeitplanposition *erster = nullptr; // Tanzblock mit dem kleinsten Tanz
    for (const Zeitplantag &tag : v.zeitplan.tage)
        for (const Zeitplanposition &p : tag.positionen) {
            if (p.turnierId != turnierId || !istRundenblock(p) || p.runde != r->kennung)
                continue;
            if (p.art == Positionsart::Runde || p.tanz == tanz)
                return p.id;
            if (tanz < 0 && (!erster || p.tanz < erster->tanz))
                erster = &p;
        }
    return erster ? erster->id : 0;
}

bool meldeRundenstart(Veranstaltung &v, int turnierId, int rundenIndex, int tanz, const std::string &jetzt)
{
    const int id = positionDerRunde(v, turnierId, rundenIndex, tanz);
    return id != 0 && startHindernis(v, id, jetzt).empty() && startePosition(v, id, jetzt);
}

const Prognosezeit *Zeitplanprognose::zeit(int id) const
{
    const auto it = std::find_if(zeiten.begin(), zeiten.end(), [id](const Prognosezeit &z) { return z.positionId == id; });
    return it == zeiten.end() ? nullptr : &*it;
}

namespace {

// Prognose einer Fläche an einem Tag.
class Flaechenprognose
{
    using Stand = Prognosezeit::Stand;
    struct Block {
        const Zeitplanposition *p = nullptr;
        Bedeutung b;
        Zeit plan;       // veröffentlichter, sonst geplanter Beginn
        Zeit start, ende;
        Zeit signalEnde; // gemeldetes Ende (Knopf, Rundenende, Turnierende)
        bool geschaetzt = false; // Beginn aus dem Rundenende gerechnet
        bool nurKette = false; // Tanz ohne eigenes Signal: beginnt nach dem Tanz davor
        bool offen = true;     // kommt noch
        bool laeuft = false;
    };

public:
    Flaechenprognose(const Veranstaltung &v, const Zeitplantag &tag, const Zeitplanrechnung &plan, Kontext &k,
                     const std::string &jetzt)
        : m_tag(tag)
    {
        for (const Zeitplanposition &p : tag.positionen) {
            Block b;
            b.p = &p;
            b.b = k.bedeutung(p);
            b.plan = lies(p.veroeffentlicht);
            if (!b.plan)
                b.plan = lies(plan.zeit(p.id)->start);
            liesIstzeit(v, b);
            m_bloecke.push_back(std::move(b));
        }
        schaetzeBeginne();
        // `jetzt` zählt am Tag selbst, nach Mitternacht nur, wenn etwas lief.
        // An anderen Tagen sagt die Uhr nichts über den Plan.
        const Zeit uhr = lies(jetzt), mitternacht = lies(tag.tag + "T00:00");
        const bool begonnen = std::any_of(m_bloecke.begin(), m_bloecke.end(),
                                          [](const Block &b) { return b.start || b.signalEnde; });
        if (uhr && mitternacht && *uhr >= *mitternacht && *uhr < *mitternacht + (begonnen ? 2 : 1) * 86400)
            m_jetzt = uhr;
    }

    void rechne(Zeitplanprognose &e)
    {
        const int laufend = spieleIstzeitenNach();
        Zeit uhr = freiAb(laufend);
        for (Block &b : m_bloecke) {
            if (!b.offen || !uhr || !liesUhrzeit(m_tag.tag, m_tag.beginn))
                continue;
            if (!b.b.ohneRunde) {
                uhr = spaetere(uhr, liesUhrzeit(m_tag.tag, b.p->nichtVor));
                if (b.b.ersteRunde && b.p->tanz <= 0) // Turnierbeginn nie vor der veröffentlichten Zeit
                    uhr = spaetere(uhr, lies(b.p->veroeffentlicht));
            }
            b.start = uhr;
            b.ende = uhr = *uhr + dauer(b, *uhr);
        }
        for (const Block &b : m_bloecke)
            e.zeiten.push_back({b.p->id, b.laeuft ? Stand::Laeuft : b.offen ? Stand::Kommt : Stand::Beendet,
                                schreibe(b.start), schreibe(b.ende), b.geschaetzt});
        e.flaechen.push_back(verspaetung(laufend));
    }

private:
    static Zeit spaetere(const Zeit &a, const Zeit &b) { return a && b ? Zeit(std::max(*a, *b)) : a ? a : b; }

    // Ab wann die Fläche frei ist; setzt das Ende des laufenden Blocks.
    Zeit freiAb(int laufend)
    {
        if (laufend >= 0) {
            Block &b = m_bloecke[static_cast<std::size_t>(laufend)];
            b.ende = spaetere(*b.start + dauer(b, *b.start), m_jetzt);
        }
        Zeit uhr = m_jetzt;
        for (const Block &b : m_bloecke)
            uhr = spaetere(uhr, b.ende);
        // Vor dem ersten Block gilt der Beginn des Tages, danach nicht mehr:
        // ein früher Start darf das Folgende vorziehen.
        if (std::none_of(m_bloecke.begin(), m_bloecke.end(), [](const Block &b) { return b.ende.has_value(); }))
            uhr = spaetere(uhr, liesUhrzeit(m_tag.tag, m_tag.beginn));
        return uhr;
    }

    static void liesIstzeit(const Veranstaltung &v, Block &b)
    {
        const Istzeit *i = istzeitDerPosition(v, b.p->id);
        if (i) {
            b.start = lies(i->start);
            b.geschaetzt = b.start && i->geschaetzt;
            b.signalEnde = b.start ? lies(i->ende) : std::nullopt;
        }
        const Turnier *t = b.b.turnier;
        if (!t)
            return;
        const bool abgeschlossen = t->ablauf.zustand == Ablaufzustand::Abgeschlossen;
        if (b.p->art == Positionsart::Siegerehrung) {
            b.offen = !abgeschlossen;
        } else if (b.b.runde && b.b.runde->rundenIndex >= 0) {
            const std::size_t ri = static_cast<std::size_t>(b.b.runde->rundenIndex);
            const Zeit rundenende = lies(t->runden[ri].beendet);
            const bool gestartet = rundeGestartet(*t, *b.b.runde);
            // Rundenende ohne Startsignal: das Ende ist bekannt, der Beginn nicht.
            // Bei aufgeteilten Runden gilt es für die Tänze, die der Lauf erreicht.
            if (rundenende && !b.signalEnde && (b.start || !gestartet || b.p->art == Positionsart::Tanz)) {
                b.signalEnde = rundenende;
                b.nurKette = !b.start && gestartet;
            }
            b.offen = !(abgeschlossen || rundenende || ri + 1 < t->runden.size());
        }
        // Vorbei, aber ohne gemeldetes Ende: Turnierende, sonst die geplante Dauer.
        if (!b.offen && b.start && !b.signalEnde) {
            b.signalEnde = abgeschlossen ? lies(t->ablauf.ende) : std::nullopt;
            if (!b.signalEnde)
                b.signalEnde = *b.start + b.b.dauer;
        }
        if (b.start && b.signalEnde)
            b.signalEnde = std::max(*b.start, *b.signalEnde);
    }

    // Beendete Runden ohne Startsignal (Papier, Knopf vergessen): Beginn so weit
    // vor dem Rundenende, wie die Runde geplant war, aber nicht vor dem Ende des
    // Blocks davor auf der Fläche oder der Runde davor im Turnier.
    void schaetzeBeginne()
    {
        for (Block &b : m_bloecke) {
            if (b.start || !b.signalEnde || b.nurKette || !b.b.runde)
                continue;
            const Sekunden ende = *b.signalEnde;
            Sekunden summe = b.b.dauer;
            for (Block &x : m_bloecke) // aufgeteilt: ab dem ersten Tanz, die übrigen folgen von selbst
                if (&x != &b && gleicheRunde(*x.p, *b.p)) {
                    summe += x.b.dauer;
                    x.nurKette = true;
                }
            b.start = fruehestens(b, ende - summe, ende);
            b.geschaetzt = true;
        }
    }

    // `start`, aber nicht vor dem Ende des Blocks oder der Runde davor.
    Sekunden fruehestens(const Block &b, Sekunden start, Sekunden ende) const
    {
        for (const Block &x : m_bloecke) {
            if (&x == &b || gleicheRunde(*x.p, *b.p))
                continue;
            if (x.signalEnde && *x.signalEnde <= ende)
                start = std::max(start, *x.signalEnde);
            else if (x.start && *x.start <= ende)
                start = std::max(start, *x.start + x.b.dauer < ende ? *x.start + x.b.dauer : *x.start);
        }
        const int ri = b.b.runde->rundenIndex;
        if (ri > 0)
            if (const Zeit davor = lies(b.b.turnier->runden[static_cast<std::size_t>(ri - 1)].beendet); davor && *davor <= ende)
                start = std::max(start, *davor);
        return start;
    }

    // Freie Blöcke holen Verspätung auf, höchstens bis zur Mindestdauer.
    static Sekunden dauer(const Block &b, Sekunden start)
    {
        const Sekunden d = b.b.dauer;
        if (b.p->art != Positionsart::FreierBlock || b.p->mindestdauer < 0 || !b.plan)
            return d;
        const Sekunden kleinste = std::min<Sekunden>(b.p->mindestdauer, d);
        return std::clamp(d - std::max<Sekunden>(0, start - *b.plan), kleinste, d);
    }

    // Folgt `b` auf den Tanzblock `a` derselben Runde?
    static bool naechsterTanz(const Block &a, const Block &b)
    {
        return a.p->art == Positionsart::Tanz && b.p->art == Positionsart::Tanz && gleicheRunde(*a.p, *b.p)
               && b.p->tanz > a.p->tanz && !b.b.ohneRunde;
    }

    // Ab Block `i` (mit Start oder gemeldetem Ende) bis `grenze`: beendet Blöcke,
    // die von selbst enden, und startet die, die von selbst folgen. Liefert den
    // Block, der zur Grenze noch läuft, oder -1.
    int laufe(std::size_t i, Sekunden grenze)
    {
        for (;; ++i) {
            Block &b = m_bloecke[i];
            Block *folgt = i + 1 < m_bloecke.size() ? &m_bloecke[i + 1] : nullptr;
            const bool tanzFolgt = folgt && naechsterTanz(b, *folgt);
            Zeit ende = b.signalEnde;
            if (b.start && (tanzFolgt || (b.p->art == Positionsart::FreierBlock && b.p->endetVonSelbst))) {
                const Sekunden vonSelbst = *b.start + dauer(b, *b.start);
                ende = ende ? std::min(*ende, vonSelbst) : vonSelbst;
            }
            if (!ende || *ende > grenze)
                return static_cast<int>(i);
            b.ende = ende;
            b.offen = false;
            if (!folgt || folgt->start || !(tanzFolgt || (folgt->p->art == Positionsart::FreierBlock && folgt->p->startetVonSelbst)))
                return -1;
            Sekunden start = *ende;
            if (const Zeit nv = liesUhrzeit(m_tag.tag, folgt->p->nichtVor))
                start = std::max(start, *nv);
            if (start > grenze)
                return -1;
            folgt->start = start;
            folgt->geschaetzt = b.geschaetzt && tanzFolgt;
        }
    }

    struct Signal {
        Sekunden zeit;
        std::size_t block;
    };

    std::vector<Signal> signaleInFolge() const
    {
        std::vector<Signal> signale;
        for (std::size_t i = 0; i < m_bloecke.size(); ++i) {
            const Block &b = m_bloecke[i];
            if (b.start || (b.signalEnde && !b.nurKette))
                signale.push_back({b.start ? *b.start : *b.signalEnde, i});
        }
        std::stable_sort(signale.begin(), signale.end(), [](const Signal &a, const Signal &b) { return a.zeit < b.zeit; });
        return signale;
    }

    // Tänze, die der Lauf ab Block `i` bis zum nächsten Start (Block `n`) nicht erreicht hat, sind
    // trotzdem vorbei: die Runde war schneller als geplant.
    void beendeUebrigeTaenze(std::size_t i, std::size_t n, Sekunden grenze)
    {
        if (!m_bloecke[i].start)
            return;
        for (std::size_t j = i + 1; j < m_bloecke.size(); ++j) {
            Block &b = m_bloecke[j];
            if (b.start || !naechsterTanz(m_bloecke[i], b))
                continue;
            if (gleicheRunde(*m_bloecke[n].p, *b.p) && m_bloecke[n].p->tanz < b.p->tanz)
                continue; // kommt nach dem neu gestarteten Tanz
            b.start = b.ende = grenze;
            b.offen = false;
        }
    }

    // Spielt die Signale der Reihe nach ab. Der Start eines Blocks beendet den
    // laufenden. Liefert den laufenden Block oder -1.
    int spieleIstzeitenNach()
    {
        const std::vector<Signal> signale = signaleInFolge();
        int laufend = -1;
        std::size_t hinterster = 0;
        for (std::size_t s = 0; s < signale.size(); ++s) {
            const bool letztes = s + 1 == signale.size();
            const Sekunden grenze = !letztes ? signale[s + 1].zeit
                                    : m_jetzt ? std::max(*m_jetzt, signale[s].zeit) : signale[s].zeit;
            const std::size_t i = signale[s].block;
            hinterster = std::max(hinterster, i);
            laufend = laufe(i, grenze);
            if (letztes)
                break;
            if (laufend >= 0) {
                Block &b = m_bloecke[static_cast<std::size_t>(laufend)];
                b.ende = grenze;
                b.offen = false;
                laufend = -1;
            }
            beendeUebrigeTaenze(i, signale[s + 1].block, grenze);
        }
        if (laufend >= 0) {
            m_bloecke[static_cast<std::size_t>(laufend)].laeuft = true;
            m_bloecke[static_cast<std::size_t>(laufend)].offen = false;
        }
        // Freie Blöcke vor dem zuletzt gestarteten wurden übersprungen. Eine
        // Siegerehrung ohne Startsignal ebenso: meist wurde nur der Knopf
        // vergessen. Offene Runden dagegen stehen wirklich noch aus.
        if (!signale.empty())
            for (std::size_t i = 0; i < hinterster; ++i)
                if (m_bloecke[i].p->art == Positionsart::FreierBlock || m_bloecke[i].p->art == Positionsart::Siegerehrung)
                    m_bloecke[i].offen = false;
        return laufend;
    }

    Flaechenverspaetung verspaetung(int laufend) const
    {
        Flaechenverspaetung f;
        f.flaecheId = m_tag.flaecheId;
        if (!m_jetzt)
            return f;
        auto setze = [&f](const Block &b, Sekunden dazu) {
            const Zeit soll = lies(b.p->veroeffentlicht);
            if (!soll || !b.start || b.b.ohneRunde)
                return false;
            f.bekannt = true;
            f.minuten = static_cast<int>((*b.start - *soll + dazu) / 60);
            f.positionId = b.p->id;
            return true;
        };
        if (laufend >= 0) {
            const Block &b = m_bloecke[static_cast<std::size_t>(laufend)];
            const Sekunden ueber = std::max<Sekunden>(0, *m_jetzt - (*b.start + dauer(b, *b.start)));
            f.ueberzogen = static_cast<int>(ueber / 60);
            if (setze(b, ueber))
                return f;
        }
        // Im Beginn des nächsten Blocks steckt die Überziehung schon.
        for (const Block &b : m_bloecke)
            if (b.offen && setze(b, 0))
                break;
        return f;
    }

    const Zeitplantag &m_tag;
    std::vector<Block> m_bloecke;
    Zeit m_jetzt;
};

} // namespace

Zeitplanprognose berechnePrognose(const Veranstaltung &v, const std::string &tag, const std::string &jetzt)
{
    Zeitplanprognose e;
    const Zeitplanrechnung plan = berechneZeitplan(v);
    Kontext k(v);
    for (const Zeitplantag &t : v.zeitplan.tage)
        if (t.tag == tag)
            Flaechenprognose(v, t, plan, k, jetzt).rechne(e);
    return e;
}

} // namespace tz
