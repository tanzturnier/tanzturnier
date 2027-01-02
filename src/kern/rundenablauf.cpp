#include "rundenablauf.h"
#include "kern/satz.h"

#include "kern/ajs.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/begriffe.h"
#include "kern/engine.h"
#include "kern/formation.h"

#include "kern/qualifikation.h"
#include "kern/regelfassung.h"
#include "kern/sonderfaelle.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <set>

namespace tz {

namespace {

// Kreuzvorgabetabelle TSO F I 6.5.4.6 aus dem Regelwerk: Paare in der ersten
// Runde → Kreuze der ersten Runde und der folgenden Zwischenrunde (0 = danach
// Endrunde).
const Rundenzeile *zeileFuer(int paare, const Regelwerk &regeln)
{
    for (const auto &z : regeln.regeln.runden.tabelle)
        if (paare >= z.von && paare <= z.bis)
            return &z;
    return nullptr;
}

} // namespace

namespace {

std::string klein(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}
// Paare, dazu Solo, Synchro Duo und Trio der WDSF: Runden nach Rules E.8
// (Solo Rules I.11, Synchro Rules 14.1).
bool wieEinzel(const Turnier &t)
{
    const auto art = klein(t.wettbewerbsart);
    return art.empty() || art == "einzel" || art == "soloweiblich" || art == "solomaennlich" || art.starts_with("synchro duo ")
           || art.starts_with("synchro trio ");
}
bool standardOderLatein(const Turnier &t)
{
    const auto art = klein(t.turnierart);
    return art.empty() || art == "standard" || art == "latein" || art == "latin" || art == "smooth";
}

} // namespace

bool istWdsfOpenPaarturnier(const Turnier &t)
{
    const auto open = [&](const std::string &text) {
        const auto form = klein(wdsfGrundform(text));
        return form == "wdsf open" || form == "wdsf international open" || form == "wdsf int. open";
    };
    return (open(t.turnierform) || open(t.zulassung)) && wieEinzel(t) && standardOderLatein(t)
           && !istTenDance(t);
}

bool istTenDance(const Turnier &t)
{
    const auto art = klein(t.turnierart);
    return art == "kombination" || art == "ten dance" || art == "ten-dance" || t.taenze.size() == 10;
}

bool nachWdsfPlan(const Turnier &t, const Regelwerk &regeln)
{
    if (regeln.verband != "WDSF" || hatEigenenRundenplan(t, regeln)) // nur WDSF
        return false;
    return istWdsfOpenPaarturnier(t)
           || (!regeln.regeln.runden.wdsfTabelle.empty() && wieEinzel(t) && (standardOderLatein(t) || istTenDance(t)));
}

bool istWdsfMeisterschaftOderCup(const Turnier &t)
{
    const std::string f = wdsfGrundform(t.turnierform);
    return f == "WDSF WM" || f == "WDSF KM" || f == "WDSF SubKM" || f == "WDSF World Cup" || f == "WDSF Continental Cup";
}

std::string wdsfGrundform(const std::string &form)
{
    static const std::map<std::string, std::string> formen{
        {"WDSF Open WM", "WDSF WM"},
        {"WDSF Open KM", "WDSF KM"},
        {"WDSF Open Rising Stars", "WDSF Open"},
        {"WDSF PD WM", "WDSF WM"},
        {"WDSF PD KM", "WDSF KM"},
        {"WDSF PD World Cup", "WDSF World Cup"},
        {"WDSF PD Continental Cup", "WDSF Continental Cup"},
        {"WDSF PD Super Grand Prix", "WDSF Super Grand Prix"},
        {"WDSF PD World Open", "WDSF World Open"},
        {"WDSF PD Open", "WDSF Open"},
        {"WDSF PD Open Rising Star", "WDSF Open"},
        {"WDSF PD International Invitational", "WDSF International Invitational"},
        {"WDSF PD Open World Championship Master Class", "WDSF WM"},
        {"WDSF PD Open World Cup Master Class", "WDSF World Cup"},
        {"WDSF PD Open Master Class", "WDSF Open"},
    };
    // „WDSF Open WM Skating“: dieselbe Form mit Kreuzen und Plätzen (Stage, Hip Hop, Disco).
    static const std::string skating = " Skating";
    if (form.ends_with(skating))
        return wdsfGrundform(form.substr(0, form.size() - skating.size()));
    const auto it = formen.find(form);
    return it == formen.end() ? form : it->second;
}

std::string turnierformHinweis(const Regelwerk &regeln, const Wettbewerbsart &w, const std::string &form)
{
    if (form.empty() || w.turnierform(form))
        return {};
    if (w.turnierform(wdsfGrundform(form))
        || std::any_of(regeln.wettbewerbsarten.begin(), regeln.wettbewerbsarten.end(), [&](const Wettbewerbsart &x) { return x.turnierform(form); }))
        return satz("Für die Turnierform „%1“ nennt das Regelwerk bei dieser Wettbewerbsart keine Zahl der Wertungsrichter; sie ist nicht geprüft.", form);
    return satz("Die Turnierform „%1“ kennt das Regelwerk nicht; die Zahl der Wertungsrichter ist nicht geprüft.", form);
}

std::vector<int> wdsfGesetztePaare(const Turnier &t, bool nurAnwesende)
{
    std::vector<int> nummern;
    for (const Meldung &m : t.meldungen)
        if (m.gesetztFuerRunde == 2 && startet(m) && (!nurAnwesende || m.anwesenheit == Anwesenheit::Anwesend))
            nummern.push_back(m.startnummer);
    std::sort(nummern.begin(), nummern.end());
    nummern.erase(std::unique(nummern.begin(), nummern.end()), nummern.end());
    return nummern;
}

bool wdsfMitFreilosen(const Turnier &t, const Regelwerk &regeln)
{
    return nachWdsfPlan(t, regeln) && !(istWdsfOpenPaarturnier(t) && regeln.regeln.runden.wdsfOpen.empty());
}

std::vector<int> wdsfGesetzteInFolgerunde(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (ri != 0 || t.runden.empty() || !wdsfMitFreilosen(t, regeln))
        return {};
    const auto &erste = t.runden.front().startnummern;
    const bool ohneCheckin = std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        return m.anwesenheit == Anwesenheit::Offen && std::find(erste.begin(), erste.end(), m.startnummer) != erste.end();
    });
    auto gesetzt = wdsfGesetztePaare(t, !ohneCheckin);
    std::erase_if(gesetzt, [&](int nr) { return std::find(erste.begin(), erste.end(), nr) != erste.end(); });
    return gesetzt;
}

std::string uneingecheckteGesetzte(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const bool freilose = wdsfMitFreilosen(t, regeln);
    std::vector<int> nummern = ri < 0 && !freilose ? sternchenpaare(t, regeln, true, true)
                               : !freilose         ? sternchenpaareFuerRunde(t, ri + 2, regeln)
                               : ri <= 0           ? wdsfGesetztePaare(t, false)
                                                   : std::vector<int>();
    if (ri < 0) { // vor der ersten Runde: nur, wenn der Check-in begonnen hat
        if (std::none_of(t.meldungen.begin(), t.meldungen.end(), [](const Meldung &m) { return m.anwesenheit == Anwesenheit::Anwesend; }))
            return {};
    } else {
        const auto dabei = freilose ? wdsfGesetzteInFolgerunde(t, ri, regeln) : sternchenInFolgerunde(t, ri, regeln);
        std::erase_if(nummern, [&](int nr) {
            return std::find(dabei.begin(), dabei.end(), nr) != dabei.end()
                   || std::any_of(t.runden.begin(), t.runden.begin() + std::min<std::ptrdiff_t>(ri + 1, std::ssize(t.runden)), [nr](const Runde &r) {
                          return std::find(r.startnummern.begin(), r.startnummern.end(), nr) != r.startnummern.end();
                      });
        });
    }
    std::string liste;
    for (int nr : nummern)
        if (std::any_of(t.meldungen.begin(), t.meldungen.end(), [nr](const Meldung &m) { return m.startnummer == nr && startet(m) && m.anwesenheit == Anwesenheit::Offen; }))
            liste += (liste.empty() ? "" : ", ") + std::to_string(nr);
    if (liste.empty())
        return {};
    return freilose ? satz("Noch nicht eingecheckte Paare mit Freilos (%1) vor dem Anlegen der zweiten Runde einchecken; sonst fehlen sie dort.", liste)
                    : satz("Noch nicht eingecheckte Sternchenpaare (%1) vor dem Anlegen ihrer Zwischenrunde einchecken; sonst fehlen sie dort.", liste);
}

namespace {

std::vector<GeplanteRunde> folgeAusZielen(int paare, int gesetzte, const std::vector<int> &ziele)
{
    const int kreuze = ziele.front() - gesetzte;
    if (kreuze < 2)
        return {};
    std::vector<GeplanteRunde> plan{{Rundenart::Vorrunde, paare - gesetzte, kreuze}};
    for (std::size_t i = 0; i + 1 < ziele.size(); ++i)
        plan.push_back({Rundenart::Zwischenrunde, ziele[i], ziele[i + 1]});
    plan.push_back({Rundenart::Endrunde, ziele.back()});
    return plan;
}
const WdsfOpenRundenzeile *zeileMit(const std::vector<WdsfOpenRundenzeile> &l, int paare)
{
    const auto it = std::find_if(l.begin(), l.end(), [&](const WdsfOpenRundenzeile &z) { return paare >= z.von && paare <= z.bis; });
    return it == l.end() ? nullptr : &*it;
}
// Ist für eine Runde dieses Turniers AJS vorgesehen oder schon gewählt? „using AJS“ (E.8.1.2) meint das Turnier, nicht
// die einzelne Runde (Entscheidung des Nutzers 2026-12-30). `felder`: Paare der Runden bis zum Finale.
bool irgendwoAjs(const Regelwerk &regeln, const Turnier &t, const std::vector<int> &felder)
{
    if (std::any_of(t.runden.begin(), t.runden.end(), istAjsRunde))
        return true;
    for (std::size_t i = 0; i < felder.size(); ++i)
        if (ajsVorgesehen(regeln, t, felder[i], i + 1 == felder.size()).vorgesehen)
            return true;
    return false;
}
std::vector<GeplanteRunde> folgeAusTabelle(const std::vector<WdsfOpenRundenzeile> &tabelle, int paare, int gesetzte,
                                           const Regelwerk &regeln, const Turnier *tenDance)
{
    const auto &rr = regeln.regeln.runden;
    if (regeln.fehlt || tabelle.empty() || paare < rr.mindestpaare || gesetzte < 0)
        return {};
    if (paare <= rr.endrundePaare)
        return gesetzte == 0 ? std::vector<GeplanteRunde>{{Rundenart::Endrunde, paare}} : std::vector<GeplanteRunde>{};
    const WdsfOpenRundenzeile *z = zeileMit(tabelle, paare);
    if (!z)
        return {};
    std::vector<int> ziele = z->zielgroessen;
    // Ten Dance: höchstens erste Runde, Viertelfinale, Halbfinale, Finale
    // (E.8.1.1). Es bleiben die letzten drei Ziele. Unter die Hälfte darf schon die
    // erste Runde kürzen, wenn irgendeine Runde des Turniers mit AJS gewertet wird,
    // sonst erst das Viertelfinale (E.8.1.2).
    if (tenDance && ziele.size() > 3) {
        ziele.erase(ziele.begin(), ziele.end() - 3);
        std::vector<int> felder = ziele;
        felder.insert(felder.begin(), paare);
        if (!irgendwoAjs(regeln, *tenDance, felder))
            ziele.front() = std::max(ziele.front(), (paare + 1) / 2);
    }
    return folgeAusZielen(paare, gesetzte, ziele);
}

} // namespace

std::vector<GeplanteRunde> wdsfOpenRundenfolge(int paare, int gesetzte, const Regelwerk &regeln)
{
    return folgeAusTabelle(regeln.regeln.runden.wdsfOpen, paare, gesetzte, regeln, nullptr);
}

std::vector<GeplanteRunde> wdsfRundenfolge(const Turnier &t, int paare, int gesetzte, const Regelwerk &regeln)
{
    if (!nachWdsfPlan(t, regeln))
        return {};
    if (istWdsfOpenPaarturnier(t))
        return wdsfOpenRundenfolge(paare, gesetzte, regeln);
    return folgeAusTabelle(regeln.regeln.runden.wdsfTabelle, paare, gesetzte, regeln, istTenDance(t) ? &t : nullptr);
}

bool wdsfPlanIstVorschlag(const Turnier &t, int paare, const Regelwerk &regeln)
{
    if (!nachWdsfPlan(t, regeln))
        return false;
    const auto &rr = regeln.regeln.runden;
    const WdsfOpenRundenzeile *z = zeileMit(istWdsfOpenPaarturnier(t) ? rr.wdsfOpen : rr.wdsfTabelle, paare);
    return z && z->vorschlag;
}

int wdsfHoechstensGesetzt(const Turnier &t, int paare, const Regelwerk &regeln)
{
    if (!nachWdsfPlan(t, regeln))
        return -1;
    // Auch Open und International Open: Management 2 verweist auf die Tabelle der Grand Slams, nur ohne Redance (R2-WR-2).
    const WdsfOpenRundenzeile *z = zeileMit(regeln.regeln.runden.wdsfTabelle, paare);
    return z ? z->sterne : -1;
}

bool hatEigenenRundenplan(const Turnier &t, const Regelwerk &regeln)
{
    if (regeln.ablaeufe.implizit || regeln.ablaeufe.ablaeufe.empty())
        return false;
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    return b.ablauf && !b.implizit
           && std::none_of(b.ablauf->phasen.begin(), b.ablauf->phasen.end(), [](const Phase &p) {
                  return p.typ == Phasentyp::Auswahl && !(p.auswahl && (p.auswahl->kennung == kPunkteschnitt || p.auswahl->kennung == kAufsteiger))
                         && (p.kreuzvorgabe.art.empty() || p.kreuzvorgabe.art == "tabelle");
              });
}

namespace {

// Spielt den Ablauf mit den Vorgaben der Phasen durch.
class Ablaufvorschau
{
public:
    Ablaufvorschau(const Turnier &t, const Ablaufdefinition &ablauf, int starter) : m_t(t), m_ablauf(ablauf), m_feld(starter), m_gewaehlt(starter)
    {
        m_lage.starter = starter;
        m_lage.turnierform = t.turnierform;
    }

    std::vector<GeplanteRunde> plane()
    {
        Engineschritt s = ersterSchritt(m_ablauf, m_lage);
        if (s.art == Schrittart::Entscheidung && !s.optionen.empty()) { // Regelfall ist die erste Option (JMC)
            m_lage.option = s.optionen.front();
            s = ersterSchritt(m_ablauf, m_lage);
            m_lage.option.clear();
        }
        for (int i = 0; i < 12 && s.art == Schrittart::Phase; ++i) { // 12: Schutz vor einem Kreis im Ablauf
            const Phase *auswahl = planeStufe(s);
            if (!auswahl || !waehle(*auswahl))
                break;
            s = naechsterSchritt(m_ablauf, auswahl->id, m_lage);
        }
        return std::move(m_plan);
    }

private:
    // Plant die Runden eines Schritts; die Auswahlphase, nach der es weitergeht, sonst nichts.
    const Phase *planeStufe(const Engineschritt &s)
    {
        std::vector<GeplanteRunde> stufe;
        std::vector<int> platzVon;
        const Phase *auswahl = nullptr;
        for (const Schrittziel &z : s.ziele) {
            const Phase *p = m_ablauf.phase(z.phase);
            if (!p)
                return nullptr;
            if (z.typ == Phasentyp::Auswahl)
                auswahl = p;
            // Hintere Plätze zuerst (Kleines vor Großem Finale), wie beim Anlegen.
            const auto stelle = std::find_if(platzVon.begin(), platzVon.end(), [&](int v) { return v < z.platzVon; });
            stufe.insert(stufe.begin() + (stelle - platzVon.begin()), runde(z, *p));
            platzVon.insert(stelle, z.platzVon);
        }
        m_plan.insert(m_plan.end(), stufe.begin(), stufe.end());
        if (!auswahl || stufe.size() != 1)
            return nullptr;
        m_feld = stufe.front().paare;
        m_gewaehlt = stufe.front().kreuze;
        return auswahl;
    }

    GeplanteRunde runde(const Schrittziel &z, const Phase &p) const
    {
        GeplanteRunde g;
        g.art = rundenartDesTyps(z.typ, m_plan.empty());
        g.paare = z.feld == "uebrige" ? m_feld - m_gewaehlt : z.feld == "gewaehlte" ? m_gewaehlt : m_feld;
        g.name = p.name;
        g.phase = p.id;
        g.einzelvortrag = p.startfolge && (p.startfolge->kennung == kFolgeJeRunde || p.startfolge->kennung == kFolgeAufAb);
        if (z.typ == Phasentyp::Auswahl)
            g.kreuze = hatSchnitt(p, kPunkteschnitt) ? punkteschnittVorschlag(p, g.paare) : kreuzvorgabeDerPhase(p, g.paare, m_t.turnierform);
        return g;
    }

    static bool hatSchnitt(const Phase &p, const std::string &kennung) { return p.auswahl && p.auswahl->kennung == kennung; }

    // Wie viele nach der Auswahlphase weiterkommen; falsch: hier endet die Vorschau.
    bool waehle(const Phase &p)
    {
        const bool mitZielzahl = hatSchnitt(p, kZielzahl);
        if (mitZielzahl)
            m_gewaehlt = zielzahlBei(p, m_feld);
        const bool alleBis = mitZielzahl ? m_gewaehlt == m_feld : m_feld <= alleWeiterBis(p); // JMC: bis 7 Starter kommen alle weiter
        if (alleBis)
            m_gewaehlt = m_feld;
        const bool alle = alleBis || hatSchnitt(p, kPunkteschnitt); // dürfen alle weiter
        if (m_gewaehlt <= 0 || m_gewaehlt > m_feld || (m_gewaehlt == m_feld && !alle))
            return false;
        m_lage.starter = m_feld;
        m_lage.gewaehlt = m_gewaehlt;
        m_lage.uebrige = m_feld - m_gewaehlt;
        m_lage.wertung = p.wertung; // Vorschau mit der Vorgabe der Phase
        if (hatSchnitt(p, kKreuzschnitt) || hatSchnitt(p, kRundenstaerke))
            m_lage.ausgang = kreuzschnittZurEndrunde(p, m_gewaehlt) ? "endrunde" : "zwischenrunde";
        const auto g = std::find_if(m_lage.getanzt.begin(), m_lage.getanzt.end(), [&](const auto &x) { return x.first == p.id; });
        if (g == m_lage.getanzt.end())
            m_lage.getanzt.push_back({p.id, 1});
        else
            ++g->second;
        return true;
    }

    const Turnier &m_t;
    const Ablaufdefinition &m_ablauf;
    int m_feld, m_gewaehlt;
    Graphlage m_lage;
    std::vector<GeplanteRunde> m_plan;
};

} // namespace

std::vector<GeplanteRunde> ablaufvorschau(const Turnier &t, int starter, const Regelwerk &regeln)
{
    const Ablaufbezug b = ablaufDesTurniers(t, regeln, false);
    if (!b.ablauf || b.implizit || starter < regeln.regeln.runden.mindestpaareTurniertag)
        return {};
    return Ablaufvorschau(t, *b.ablauf, starter).plane();
}

std::vector<GeplanteRunde> rundenplanDesTurniers(const Turnier &t, bool nurAnwesende, const Regelwerk &regeln)
{
    const int paare = t.runden.empty()
        ? static_cast<int>(std::count_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
              return startet(m) && (!nurAnwesende || m.anwesenheit == Anwesenheit::Anwesend);
          }))
        : static_cast<int>(t.runden.front().startnummern.size());
    if (hatEigenenRundenplan(t, regeln))
        return ablaufvorschau(t, paare, regeln);
    if (!nachWdsfPlan(t, regeln) && sternchenWirksam(t, regeln, nurAnwesende)) {
        // Sternchen (F I 4.2.4, 6.5.4.6/6.5.4.7): Tabelle nach allen Paaren im
        // Turnier; die erste Runde ohne alle Gesetzten, jede Kreuzvorgabe minus
        // die für die folgende Runde Gesetzten.
        auto plan = schlageRundenfolgeVor(sternchenPaareImTurnier(t, nurAnwesende), true, regeln, t.turnierart);
        if (!plan.empty())
            plan.front().paare -= static_cast<int>(sternchenpaare(t, regeln, nurAnwesende).size());
        for (std::size_t i = 0; i < plan.size(); ++i)
            plan[i].kreuze = plan[i].kreuze == 0 ? 0 : kreuzvorgabeOhneGesetzte(plan[i].kreuze,
                static_cast<int>(sternchenpaareFuerRunde(t, static_cast<int>(i) + 2, regeln, nurAnwesende).size()));
        return plan;
    }
    if (!nachWdsfPlan(t, regeln))
        return schlageRundenfolgeVor(paare, true, regeln, t.turnierart);
    // Bis zur zweiten Runde zählen die Freilose auch ohne Check-in, wie in legeErsteRundeAn.
    const auto alle = wdsfGesetztePaare(t, false);
    if (t.runden.empty()) {
        const auto da = wdsfGesetztePaare(t, nurAnwesende);
        return wdsfRundenfolge(t, paare + static_cast<int>(alle.size() - da.size()), static_cast<int>(alle.size()), regeln);
    }
    const auto &erste = t.runden.front().startnummern;
    const int gesetzt = static_cast<int>(t.runden.size() == 1 && wdsfMitFreilosen(t, regeln)
                                             ? std::count_if(alle.begin(), alle.end(), [&](int nr) { return std::find(erste.begin(), erste.end(), nr) == erste.end(); })
                                             : std::ssize(wdsfGesetzteInFolgerunde(t, 0, regeln)));
    return wdsfRundenfolge(t, paare + gesetzt, gesetzt, regeln);
}

int kreuzvorgabeErsteRunde(int paare, const Regelwerk &regeln)
{
    const Rundenzeile *z = zeileFuer(paare, regeln);
    return z ? z->ersteRunde : 0;
}

int groessteTabellenzahl(const Regelwerk &regeln)
{
    int g = 0;
    for (const Rundenzeile &z : regeln.regeln.runden.tabelle)
        if (!z.annahme)
            g = std::max(g, z.bis);
    return g;
}

std::vector<std::string> rundenfolgeHinweise(const Turnier &t, int paare, const Regelwerk &regeln)
{
    std::vector<std::string> h;
    if (hatEigenenRundenplan(t, regeln) || nachWdsfPlan(t, regeln))
        return h;
    const std::string praefix = regeln.regeln.fundstellenPraefix + " ";
    const Rundenzeile *zeile = zeileFuer(paare, regeln);
    if (zeile && zeile->annahme) {
        std::string folge;
        for (const GeplanteRunde &r : schlageRundenfolgeVor(paare, false, regeln, t.turnierart))
            folge += (folge.empty() ? "" : ", ") + std::to_string(r.paare);
        h.push_back(satz("Bei %1 Paaren plant das Programm %2. Die TSO nennt diese Folge nicht (F I 6.5.4.6); bitte vor dem Start mit dem "
                         "DTV-Sportwart klären (F I 6.5.2).",
                         paare, folge));
    } else if (const int g = groessteTabellenzahl(regeln); !zeile && g > 0 && paare > g)
        h.push_back(satz("Für mehr als %1 Paare nennt die TSO keine Kreuzvorgabe (F I 6.5.4.6). Das Programm schlägt je Runde die Hälfte "
                         "der Paare vor, aufgerundet; bitte vor dem Start mit dem DTV-Sportwart klären (F I 6.5.2).",
                         g));
    if (const auto *g = regeln.regeln.runden.rundengrenze(t.turnierart)) {
        const auto ohne = schlageRundenfolgeVor(paare, false, regeln);
        if (static_cast<int>(ohne.size()) > g->runden)
            h.push_back(satz("%1: höchstens %2 Runden (%3). Bei %4 Paaren verlangt die TSO zugleich mehr Zwischenrunden (F I 6.5.1.1). Das "
                             "Programm plant %2 Runden; bitte vor dem Start mit dem DTV-Sportwart klären (F I 6.5.2).",
                             t.turnierart, g->runden, praefix + g->fundstelle, paare));
    }
    return h;
}

// Die Hälfte von `n`, mit Fortsetzung „teiler“ der kleinste bevorzugte Teiler (z. B. 6-12-24-48), der die
// Hälfteregel 6.5.4.1 erfüllt. Vorschlag, keine TSO-Vorgabe; der Turnierleiter entscheidet.
static int naechsteGroesse(int n, const Rundenregeln &rr)
{
    if (rr.fortsetzung == "teiler")
        for (int t : rr.teiler)
            if (t < n && 2 * t >= n)
                return t;
    return n / 2;
}

// Zielgrößen: die Tabelle nennt die ersten zwei Schritte; danach nach dem
// Fortsetzungsverfahren der Regeldatei. Das ist eine Ableitung; sie ergibt
// die Zahl der Zwischenrunden aus 6.5.1.1.
static std::vector<int> rundengroessen(int paare, const Rundenzeile &z, const Rundenregeln &rr)
{
    std::vector<int> groessen{paare, z.ersteRunde};
    if (z.zweiteRunde > 0)
        groessen.push_back(z.zweiteRunde);
    while (groessen.back() > rr.endrundePaare)
        groessen.push_back(naechsteGroesse(groessen.back(), rr));
    return groessen;
}

std::vector<GeplanteRunde> schlageRundenfolgeVor(int paare, bool mitGeneralLook, const Regelwerk &regeln, const std::string &turnierart)
{
    std::vector<GeplanteRunde> folge;
    const Rundenregeln &rr = regeln.regeln.runden;
    // 6.5.1.1: mindestens zwei Paare. Ohne Rundentabelle (Regelwerk fehlt oder
    // für dieses Regelwerk nicht umgesetzt) kein Vorschlag.
    if (paare < rr.mindestpaare || rr.tabelle.empty())
        return folge;
    const int endrunde = rr.endrundePaare;
    // 6.5.4.6: bis 6 Paare General Look ohne Kreuze (oder gleich die Endrunde),
    // danach Endrunde mit allen Paaren (6.5.4.4).
    if (paare <= endrunde) {
        if (mitGeneralLook && rr.generalLook)
            folge.push_back({Rundenart::Vorrunde, paare, 0, true});
        folge.push_back({Rundenart::Endrunde, paare, 0, false});
        return folge;
    }
    const Rundenzeile *z = zeileFuer(paare, regeln);
    if (!z)
        return folge; // Tabelle endet (TSO: bei 192 Paaren); nicht extrapolieren.

    std::vector<int> groessen = rundengroessen(paare, *z, rr);
    // 6.5.1.2: Kombination höchstens vier Runden. Die Schritte der Tabelle bleiben, danach
    // folgt die Endrunde: Nach der zweiten Zwischenrunde gilt die Hälfte-Regel nicht (6.5.4.1).
    if (const auto *g = rr.rundengrenze(turnierart); g && static_cast<int>(groessen.size()) > g->runden)
        groessen.erase(groessen.begin() + g->runden - 1, groessen.end() - 1);

    for (std::size_t i = 0; i < groessen.size(); ++i) {
        GeplanteRunde r;
        r.paare = groessen[i];
        r.art = i == 0 ? Rundenart::Vorrunde
                : i + 1 == groessen.size() ? Rundenart::Endrunde
                                           : Rundenart::Zwischenrunde;
        // 6.7.3: je Tanz so viele Kreuze, wie Paare weiterkommen sollen.
        r.kreuze = i + 1 < groessen.size() ? groessen[i + 1] : 0;
        folge.push_back(r);
    }
    return folge;
}

NaechsteRunde bestimmeNaechsteRunde(const Vorrundenergebnis &e, int teiler, const Rundenlage &lage,
                                    const Regelwerk &regeln)
{
    // 6.7.3/6.5.4.4 aus der Regeldatei (runden.endrundePaare, runden.gleichstand).
    const int endrunde = regeln.regeln.runden.endrundePaare;
    const Endrundengleichstand &g = regeln.regeln.runden.gleichstand;
    NaechsteRunde x;
    x.moeglicheSchnitte = e.moeglicheSchnitte;
    const int n = static_cast<int>(e.reihenfolge.size()) - e.abwesend;
    if (n <= 0 || e.moeglicheSchnitte.empty())
        return x; // nichts zu entscheiden

    const int t = std::clamp(teiler, 1, n);
    // 6.5.4.3: bei Platzgleichheit auf dem Teiler kommen alle gleichstehenden
    // Paare weiter → kleinster möglicher Schnitt, der den Teiler erreicht.
    // (Nicht Vorrundenergebnis::vorschlag: der kann unter dem Teiler liegen.)
    int schnitt = n;
    for (int k : e.moeglicheSchnitte)
        if (k >= t) {
            schnitt = k;
            break;
        }
    x.platzgleichheitAmTeiler = schnitt > t;

    int anzahl = schnitt;
    if (teiler > endrunde || lage.gesetzteSteigenEin) {
        x.entscheidung = Entscheidung::Zwischenrunde;
    } else if (schnitt <= endrunde) {
        x.entscheidung = Entscheidung::Endrunde;
    } else if (schnitt == endrunde + 1
               && ((g.erweiterungNachZwischenrunde && lage.getanzteZwischenrunden >= 1)
                   || lage.paareDerVorrunde <= g.erweiterungBeiVorrundeHoechstens)) {
        // 6.5.4.4: Gleichheit bis Platz 7 nach mindestens einer Zwischenrunde
        // oder nach einer Vorrunde mit höchstens 12 Paaren → Endrunde mit 7.
        x.entscheidung = Entscheidung::Endrunde;
    } else if (g.groesstmoeglicheNachZwischenrunden > 0
               && lage.getanzteZwischenrunden >= g.groesstmoeglicheNachZwischenrunden) {
        // 6.5.4.4: Gleichheit bis Platz 8 oder weiter nach der zweiten
        // Zwischenrunde → größtmögliche Endrunde, höchstens 6 Paare. Eine Endrunde
        // braucht mindestens zwei (6.5.1.1), sonst entscheidet die Turnierleitung.
        int bester = 0;
        for (int k : e.moeglicheSchnitte)
            if (k <= endrunde)
                bester = k;
        if (bester >= regeln.regeln.runden.mindestpaare) {
            anzahl = bester;
            x.entscheidung = Entscheidung::Endrunde;
        } else {
            x.entscheidung = Entscheidung::Turnierleitung;
        }
    } else if (lage.getanzteZwischenrunden == 0
               && std::find(g.zwischenrundeBeiVorrunde.begin(), g.zwischenrundeBeiVorrunde.end(), lage.paareDerVorrunde)
                      != g.zwischenrundeBeiVorrunde.end()) {
        // 6.5.4.4: Vorrunde mit 11 oder 12 Paaren, Gleichheit bis Platz 8
        // oder weiter → Zwischenrunde.
        x.entscheidung = Entscheidung::Zwischenrunde;
    } else {
        // Gleichheit bis Platz 8 oder weiter in anderen Lagen (z. B. nach der
        // ersten Zwischenrunde): von 6.5.4.4 nicht ausdrücklich geregelt.
        x.entscheidung = Entscheidung::Turnierleitung;
    }

    x.starter.assign(e.reihenfolge.begin(), e.reihenfolge.begin() + anzahl);
    return x;
}

int letzteKreuzrunde(const Turnier &t)
{
    for (int i = static_cast<int>(t.runden.size()) - 1; i >= 0; --i)
        if (istAuswahlrunde(t.runden[static_cast<std::size_t>(i)]))
            return i;
    return -1;
}

int paareOhneNachgerueckte(const Runde &r)
{
    return static_cast<int>(std::count_if(r.startnummern.begin(), r.startnummern.end(), [&r](int nr) {
        return std::none_of(r.nachgerueckt.begin(), r.nachgerueckt.end(), [nr](const Nachruecker &n) { return n.startnummer == nr; });
    }));
}

std::vector<int> disqualifizierteBis(const Turnier &t, int ri)
{
    std::vector<int> d;
    for (int i = 0; i <= ri && i < static_cast<int>(t.runden.size()); ++i) {
        const Runde &r = t.runden[static_cast<std::size_t>(i)];
        for (const Rundenausfall &a : r.ausfaelle)
            if (a.art == Ausfallart::Disqualifikation)
                d.push_back(a.startnummer);
        for (const Schrittvermerk &x : r.schrittvermerke)
            if (x.disqualifikation)
                d.push_back(x.startnummer);
        for (const Trickvermerk &x : r.trickvermerke)
            if (x.disqualifikation)
                d.push_back(x.startnummer);
    }
    std::sort(d.begin(), d.end());
    d.erase(std::unique(d.begin(), d.end()), d.end());
    return d;
}

Vorrundenergebnis vorrundenergebnis(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> summen = wertungskreuze(t, r), dq = disqualifizierteBis(t, ri);
    std::vector<int> index, kreuze, raus, abwesend;
    for (int i = 0; i < static_cast<int>(summen.size()); ++i) {
        if (std::binary_search(dq.begin(), dq.end(), r.startnummern[static_cast<std::size_t>(i)])) {
            raus.push_back(i);
            continue;
        }
        if (feldDurchAusfall(r, 0, i)) {
            abwesend.push_back(i);
            continue;
        }
        index.push_back(i);
        kreuze.push_back(summen[static_cast<std::size_t>(i)]);
    }
    Vorrundenergebnis e = ergebnisAusKreuzsummen(kreuze, zielDerRunde(r));
    e.kreuze = summen;
    for (int &i : e.reihenfolge)
        i = index[static_cast<std::size_t>(i)];
    e.reihenfolge.insert(e.reihenfolge.end(), abwesend.begin(), abwesend.end());
    e.abwesend = static_cast<int>(abwesend.size());
    e.ausgeschlossen = std::move(raus);
    return e;
}

Kreuzauswertung werteKreuzrunde(const Turnier &t, int ri, const Regelwerk &regeln)
{
    Kreuzauswertung a;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return a;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    a.teiler = zielDerRunde(r);
    a.lage.paareDerVorrunde = gestarteteDerRunde(t.runden.front());
    for (int i = 0; i <= ri; ++i)
        if (const Runde &x = t.runden[static_cast<std::size_t>(i)]; x.art == Rundenart::Zwischenrunde && x.direktWeiter.empty())
            ++a.lage.getanzteZwischenrunden;
    a.lage.gesetzteSteigenEin = sternchenWirksam(t, regeln) && !sternchenpaareFuerRunde(t, ri + 2, regeln).empty();
    a.ergebnis = vorrundenergebnis(t, ri);
    if (const Phase *p = zielzahlphase(t, ri, regeln))
        a.naechste = zielzahlschnitte(t, ri, *p, regeln).basis;
    else
        a.naechste = bestimmeNaechsteRunde(a.ergebnis, r.zuQualifizieren, a.lage, regeln);
    return a;
}

std::vector<int> qualifizierte(const Turnier &t, int ri, const Regelwerk &regeln)
{
    std::vector<int> nummern;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return nummern;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const auto auswertung = werteKreuzrunde(t, ri, regeln);
    if (istWdsfOpenPaarturnier(t) && regeln.verband == "WDSF"
        && auswertung.naechste.entscheidung == Entscheidung::Turnierleitung && r.schnitt == 0)
        return nummern; // Finale erst nach Entscheidung der Chairperson
    const int schnitt = r.schnitt >= 2 && istWdsfOpenPaarturnier(t) && regeln.verband == "WDSF"
        ? r.schnitt : static_cast<int>(auswertung.naechste.starter.size());
    for (int i = 0; i < schnitt && i < static_cast<int>(auswertung.ergebnis.reihenfolge.size()); ++i) {
        const int s = auswertung.ergebnis.reihenfolge[static_cast<std::size_t>(i)];
        if (s >= 0 && s < static_cast<int>(r.startnummern.size()))
            nummern.push_back(r.startnummern[static_cast<std::size_t>(s)]);
    }
    const auto gesetzte = wdsfGesetzteInFolgerunde(t, ri, regeln);
    nummern.insert(nummern.end(), gesetzte.begin(), gesetzte.end());
    const auto sterne = sternchenInFolgerunde(t, ri, regeln); // F I 4.2.4, 4.4.4
    nummern.insert(nummern.end(), sterne.begin(), sterne.end());
    std::sort(nummern.begin(), nummern.end());
    return nummern;
}

bool nieGestartet(const Turnier &t, int nr)
{
    const auto r = std::find_if(t.runden.begin(), t.runden.end(), [nr](const Runde &x) {
        return std::find(x.startnummern.begin(), x.startnummern.end(), nr) != x.startnummern.end();
    });
    if (r == t.runden.end()) {
        // Gemeldet, aber in keiner Runde: nicht aufgenommen oder beim Anlegen gesperrt. Freilose und Sternchen kommen noch.
        const auto m = std::find_if(t.meldungen.begin(), t.meldungen.end(), [nr](const Meldung &x) { return x.startnummer == nr; });
        return !t.runden.empty() && m != t.meldungen.end() && t.runden.size() >= static_cast<std::size_t>(std::max(1, m->gesetztFuerRunde));
    }
    // Aufgabe oder Verletzung ab dem ersten Tanz ist ein Abbruch: Die Fläche war betreten, der Start erfolgt.
    if (std::any_of(r, t.runden.end(), [&](const Runde &x) {
            return std::find(x.startnummern.begin(), x.startnummern.end(), nr) != x.startnummern.end()
                   && std::none_of(x.ausfaelle.begin(), x.ausfaelle.end(), [&](const Rundenausfall &a) {
                          return a.startnummer == nr && a.abTanz <= 0 && a.art == Ausfallart::NichtAngetreten;
                      });
        }))
        return false;
    const std::vector<int> dq = disqualifizierteBis(t, static_cast<int>(t.runden.size()) - 1);
    return !std::binary_search(dq.begin(), dq.end(), nr);
}

bool fehltTrotzCheckin(const Turnier &t, const Meldung &m, bool *entschuldigt)
{
    if (m.anwesenheit != Anwesenheit::Anwesend || m.status == Meldestatus::Abgemeldet || !nieGestartet(t, m.startnummer))
        return false;
    if (entschuldigt) {
        *entschuldigt = true;
        for (const Runde &r : t.runden)
            for (const Rundenausfall &a : r.ausfaelle)
                if (a.startnummer == m.startnummer && a.art == Ausfallart::NichtAngetreten)
                    *entschuldigt = a.entschuldigt; // jeder andere Grund entschuldigt
    }
    return true;
}

std::vector<int> anwesendOhneRunde(const Turnier &t)
{
    std::vector<int> l;
    for (const Meldung &m : t.meldungen)
        if (fehltTrotzCheckin(t, m) && std::none_of(t.runden.begin(), t.runden.end(), [&](const Runde &r) {
                return std::find(r.startnummern.begin(), r.startnummern.end(), m.startnummer) != r.startnummern.end();
            }))
            l.push_back(m.startnummer);
    std::sort(l.begin(), l.end());
    return l;
}

int gestartetePaare(const Turnier &t, const Runde &r)
{
    return static_cast<int>(std::count_if(r.startnummern.begin(), r.startnummern.end(), [&](int nr) { return !nieGestartet(t, nr); }));
}

int gestarteteDerRunde(const Runde &r)
{
    return static_cast<int>(std::count_if(r.startnummern.begin(), r.startnummern.end(), [&](int nr) {
        return std::none_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) {
            return a.startnummer == nr && a.abTanz <= 0 && a.art == Ausfallart::NichtAngetreten;
        });
    }));
}

static int erfassteKreuze(const Runde &r, std::size_t i)
{
    if (r.eingabeart == Eingabeart::Kreuzsumme)
        return i < r.kreuzsummen.size() ? r.kreuzsummen[i] : -1;
    int n = 0;
    for (const auto &tanz : r.wertungen)
        if (i < tanz.size())
            n += static_cast<int>(std::count_if(tanz[i].begin(), tanz[i].end(), [](int k) { return k != 0; }));
    return n;
}

std::vector<int> ohneJedesKreuz(const Runde &r)
{
    std::vector<int> l;
    if (erfassungsart(r) != Erfassungsart::Kreuze || !kreuzeLiegenVor(r))
        return l;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        const int nr = r.startnummern[i];
        const auto gilt = [nr](const auto &x) { return x.startnummer == nr; };
        if (erfassteKreuze(r, i) == 0 && std::none_of(r.ausfaelle.begin(), r.ausfaelle.end(), gilt)
            && std::none_of(r.schrittvermerke.begin(), r.schrittvermerke.end(), gilt) // mit Verwarnung: hat getanzt
            && std::none_of(r.trickvermerke.begin(), r.trickvermerke.end(), gilt))
            l.push_back(nr);
    }
    return l;
}

bool nachtragAenderbar(const Runde &r, int nr)
{
    if (std::any_of(r.nachgerueckt.begin(), r.nachgerueckt.end(), [nr](const Nachruecker &x) { return x.fuer == nr; })
        || std::any_of(r.schrittvermerke.begin(), r.schrittvermerke.end(), [nr](const Schrittvermerk &x) { return x.startnummer == nr && x.disqualifikation; })
        || std::any_of(r.trickvermerke.begin(), r.trickvermerke.end(), [nr](const Trickvermerk &x) { return x.startnummer == nr && x.disqualifikation; }))
        return false;
    return std::none_of(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &a) {
        return a.startnummer == nr && (a.art != Ausfallart::NichtAngetreten || a.abTanz > 0 || !a.gruppen.empty());
    });
}

std::vector<int> trageNichtAngetreteneNach(Turnier &t, int ri, const std::vector<int> &nicht, bool entschuldigt)
{
    std::vector<int> geaendert;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]))
        return geaendert;
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    bool kreuze = false;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        const int nr = r.startnummern[i];
        if (!nachtragAenderbar(r, nr))
            continue;
        const bool soll = std::find(nicht.begin(), nicht.end(), nr) != nicht.end();
        const auto a = std::find_if(r.ausfaelle.begin(), r.ausfaelle.end(), [nr](const Rundenausfall &x) { return x.startnummer == nr; });
        if (soll == (a != r.ausfaelle.end()))
            continue; // ein vorhandener Vermerk behält sein „entschuldigt“
        if (soll)
            r.ausfaelle.push_back({nr, 0, Ausfallart::NichtAngetreten, entschuldigt, {}, {}});
        else
            r.ausfaelle.erase(a);
        kreuze |= erfassteKreuze(r, i) > 0;
        geaendert.push_back(nr);
    }
    if (kreuze) {
        r.schnitt = 0; // die Reihenfolge ist eine andere: neu vorschlagen
        r.schnittBegruendung.clear();
    }
    return geaendert;
}

namespace {

// Die Ausgeschiedenen einer Auswahlrunde mit ihren Plätzen.
class Ausgeschiedene
{
public:
    Ausgeschiedene(const Turnier &t, int ri)
        : m_t(t), m_ri(ri), m_spaeter(nummernSpaetererRunden(t, ri)), m_dqMitPlatz(verbandDesTurniers(t) == Verband::WDSF),
          m_platzBleibtFrei(verbandDesTurniers(t) == Verband::DTV && annahmen().endrundeDisqualifiziertBleibtLetzter && !alteDqPlaetze(t)),
          m_redance(feinrangDerRunde(t, t.runden[static_cast<std::size_t>(ri)]))
    {
    }

    std::vector<AusgeschiedenesPaar> ermittle()
    {
        // Rangschlüssel aus dem Rechenbaustein der Runde (kern/verfahren.h): Kreuzsumme,
        // bei AJS Gesamtpunkte in Tausendsteln (Annahme AJS-A9); Richtung aus dem
        // Baustein (Schritt 3: Kreuzsumme und AJS höher ist besser).
        const Rundenergebnis ergebnis = werteRunde(m_t, m_t.runden[static_cast<std::size_t>(m_ri)]);
        m_richtung = ergebnis.richtung;
        sammle(ergebnis);
        std::sort(m_aus.begin(), m_aus.end(), [&](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) { return stehtVor(a, b); });
        setzePlaetze(static_cast<int>(m_spaeter.size()) - spaetereOhnePlatz() + 1);
        // Ohne Platz ans Ende, untereinander nach Startnummer.
        const auto hinten = std::stable_partition(m_aus.begin(), m_aus.end(), [](const AusgeschiedenesPaar &p) { return !p.disqualifiziert; });
        std::sort(hinten, m_aus.end(), [](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) { return a.startnummer < b.startnummer; });
        if (m_richtung == Rangrichtung::HoeherBesser && ergebnis.liegtVor)
            for (AusgeschiedenesPaar &p : m_aus)
                p.kreuze = std::max(0, p.kreuze); // der Schlüssel „ganz hinten“ ist keine Kreuzzahl
        return std::move(m_aus);
    }

private:
    void sammle(const Rundenergebnis &ergebnis)
    {
        const std::vector<int> dq = disqualifizierteBis(m_t, m_ri);
        const std::vector<int> &nummern = m_t.runden[static_cast<std::size_t>(m_ri)].startnummern;
        for (std::size_t i = 0; i < nummern.size(); ++i) {
            const int nr = nummern[i];
            const Rundenergebniszeile *z = i < ergebnis.starter.size() ? &ergebnis.starter[i] : nullptr;
            if (m_dqMitPlatz && z && z->letzter)
                m_letzte.insert(nr);
            if (std::binary_search(m_spaeter.begin(), m_spaeter.end(), nr) || nieGestartet(m_t, nr))
                continue; // wer nie startete, gehört nicht zum Starterfeld
            AusgeschiedenesPaar p;
            p.startnummer = nr;
            // Rückzug vor der Runde/DQ: hinten, wie im Gesamtergebnis (gesamtergebnisImTurnier).
            p.kreuze = z && !z->letzter ? z->rangschluessel : hintersterSchluessel(m_richtung);
            if (!ergebnis.liegtVor) {
                p.kreuze = -1;
                p.ohneKreuze = true;
            }
            p.disqualifiziert = std::binary_search(dq.begin(), dq.end(), nr);
            m_aus.push_back(p);
        }
    }

    int fein(const AusgeschiedenesPaar &p) const
    {
        const auto it = m_redance.find(p.startnummer);
        return it == m_redance.end() ? 0 : it->second;
    }

    bool gleichGut(const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) const { return a.kreuze == b.kreuze && fein(a) == fein(b); }

    bool stehtVor(const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) const
    {
        const bool gleich = gleichGut(a, b);
        // DTV: Der Platz eines Disqualifizierten bleibt frei, die dahinter behalten ihren (C 19.1), wie in setzeGesamtergebnis.
        if ((gleich || !m_platzBleibtFrei) && a.disqualifiziert != b.disqualifiziert)
            return b.disqualifiziert;
        if (gleich || (!m_platzBleibtFrei && a.disqualifiziert)) // untereinander gleich, gleich wie viele Kreuze
            return a.startnummer < b.startnummer;
        return a.kreuze != b.kreuze ? schluesselBesser(a.kreuze, b.kreuze, m_richtung) : fein(a) < fein(b);
    }

    // Wie viele, die weiterkamen, keinen Platz belegen.
    int spaetereOhnePlatz() const
    {
        int ohnePlatz = 0;
        // Rücken die Paare dahinter auf, belegt keinen Platz, wer später in einer Auswahlrunde disqualifiziert wurde.
        // In der TAF rückt nur auf, wer in derselben Runde hinter ihm steht (L.3.5): Deren letzter Platz bleibt frei, hier ändert sich nichts.
        if (!m_dqMitPlatz && !m_platzBleibtFrei && verbandDesTurniers(m_t) != Verband::TAF) {
            int letzteAuswahl = -1;
            for (int j = 0; j < static_cast<int>(m_t.runden.size()); ++j)
                if (!istPlatzierungsrunde(m_t.runden[static_cast<std::size_t>(j)]))
                    letzteAuswahl = j;
            for (int nr : disqualifizierteBis(m_t, letzteAuswahl))
                ohnePlatz += std::binary_search(m_spaeter.begin(), m_spaeter.end(), nr);
        }
        // Gesetzte Paare (Freilos), die zu ihrer ersten Runde nicht antraten, belegen ebenfalls keinen Platz.
        for (int nr : m_spaeter)
            ohnePlatz += nieGestartet(m_t, nr);
        return ohnePlatz;
    }

    // WDSF: Rückzug vor der Runde teilt den letzten Platz mit den Disqualifizierten (OP-5, wie setzeGesamtergebnis).
    bool amEnde(const AusgeschiedenesPaar &p) const { return m_dqMitPlatz && (p.disqualifiziert || m_letzte.count(p.startnummer)); }

    bool teilenPlatz(const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) const
    {
        return (amEnde(a) && amEnde(b)) || (a.disqualifiziert == b.disqualifiziert && (a.disqualifiziert || gleichGut(a, b)));
    }

    void setzePlaetze(int erster)
    {
        for (std::size_t i = 0; i < m_aus.size();) {
            std::size_t j = i;
            while (j < m_aus.size() && teilenPlatz(m_aus[i], m_aus[j]))
                ++j;
            for (std::size_t k = i; k < j; ++k) {
                if (m_aus[k].disqualifiziert && !m_dqMitPlatz)
                    continue; // ohne Platz
                m_aus[k].platzVon = erster + static_cast<int>(i);
                m_aus[k].platzBis = erster + static_cast<int>(j) - 1;
            }
            i = j;
        }
    }

    const Turnier &m_t;
    const int m_ri;
    const std::vector<int> m_spaeter;
    const bool m_dqMitPlatz; // WDSF: Disqualifizierte sind Letzte der Runde
    const bool m_platzBleibtFrei;
    const std::map<int, int> m_redance;
    Rangrichtung m_richtung = Rangrichtung::HoeherBesser;
    std::set<int> m_letzte;
    std::vector<AusgeschiedenesPaar> m_aus;
};

} // namespace

std::vector<AusgeschiedenesPaar> ausgeschiedenePaare(const Turnier &t, int ri)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return {};
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (t.voll && r.voll) {
        std::vector<AusgeschiedenesPaar> aus = ausgeschiedenePaare(*t.voll, ri);
        std::erase_if(aus, [&](const AusgeschiedenesPaar &p) { return std::find(r.startnummern.begin(), r.startnummern.end(), p.startnummer) == r.startnummern.end(); });
        return aus;
    }
    if (istPlatzierungsrunde(r))
        return {};
    return Ausgeschiedene(t, ri).ermittle();
}

std::vector<int> weitergekommene(const Turnier &t, int ri)
{
    std::vector<int> n;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return n;
    if (folgtHoffnungsrunde(t, ri))
        return feldDerGewaehlten(t, ri);
    if (folgtKleinesFinale(t, ri))
        return direktImGrossenFinale(t, ri);
    std::vector<int> spaeter;
    for (int j = ri + 1; j < static_cast<int>(t.runden.size()); ++j) {
        const Runde &r = t.runden[static_cast<std::size_t>(j)];
        if (feldquelle(t, j) == ri && r.feldAus.runde >= 0 && r.feldAus.liste == Feldliste::Uebrige)
            continue; // gespeist aus den Übrigen: dort platziert, nicht weitergekommen
        spaeter.insert(spaeter.end(), r.startnummern.begin(), r.startnummern.end());
    }
    for (int nr : t.runden[static_cast<std::size_t>(ri)].startnummern)
        if (std::find(spaeter.begin(), spaeter.end(), nr) != spaeter.end())
            n.push_back(nr);
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    return n;
}

int rundeDerGewaehlten(const Turnier &t, int ri)
{
    const int n = static_cast<int>(t.runden.size());
    if (ri < 0 || ri + 1 >= n)
        return -1;
    if (folgtHoffnungsrunde(t, ri))
        return ri + 2 < n ? ri + 2 : -1;
    for (int j = ri + 1; j < n && feldquelle(t, j) == ri; ++j) {
        const Feldherkunft &f = t.runden[static_cast<std::size_t>(j)].feldAus;
        if (f.runde < 0 || f.liste != Feldliste::Uebrige)
            return j;
    }
    return ri + 1;
}

std::vector<int> rundenDerUebrigen(const Turnier &t, int ri)
{
    if (folgtHoffnungsrunde(t, ri) || folgtKleinesFinale(t, ri))
        return {ri + 1};
    std::vector<int> n;
    for (int j = std::max(ri, -1) + 1; ri >= 0 && j < static_cast<int>(t.runden.size()); ++j)
        if (const Feldherkunft &f = t.runden[static_cast<std::size_t>(j)].feldAus;
            f.runde >= 0 && f.liste == Feldliste::Uebrige && feldquelle(t, j) == ri)
            n.push_back(j);
    return n;
}

std::vector<int> feldDerGewaehlten(const Turnier &t, int ri)
{
    const int folge = rundeDerGewaehlten(t, ri);
    if (folgtKleinesFinale(t, ri))
        return direktImGrossenFinale(t, ri);
    if (folgtHoffnungsrunde(t, ri)) {
        std::vector<int> n = direktQualifizierte(t, ri + 1);
        std::sort(n.begin(), n.end());
        return n;
    }
    if (folge < 0)
        return {};
    std::vector<int> n = t.runden[static_cast<std::size_t>(folge)].startnummern;
    const std::vector<int> &direkt = t.runden[static_cast<std::size_t>(ri)].direktWeiter;
    std::erase_if(n, [&](int nr) { return std::find(direkt.begin(), direkt.end(), nr) != direkt.end(); });
    return n;
}

std::string zielDerGewaehlten(const Turnier &t, int ri, bool dativ)
{
    const int folge = rundeDerGewaehlten(t, ri);
    return rundeMitArtikel(folge >= 0 ? rundenName(t, folge) : satz("nächste Runde"), dativ);
}

std::string rundeMitArtikel(const std::string &name, bool dativ)
{
    if (!name.ends_with("Finale") && !name.ends_with("finale")) // „Großes Finale“, „Halbfinale“
        return (dativ ? "der " : "die ") + name;
    const std::size_t endung = name.find("es ");
    return (dativ ? "dem " : "das ")
           + (endung == std::string::npos ? name : name.substr(0, endung) + (dativ ? "en " : "e ") + name.substr(endung + 3));
}

std::vector<int> nummernSpaetererRunden(const Turnier &t, int ri)
{
    std::vector<int> n;
    for (std::size_t j = static_cast<std::size_t>(std::max(ri + 1, 0)); j < t.runden.size(); ++j)
        n.insert(n.end(), t.runden[j].startnummern.begin(), t.runden[j].startnummern.end());
    // Während der Hoffnungsrunde: Die direkt Qualifizierten stehen noch in keiner Runde, sind aber weiter.
    const std::vector<int> direkt = direktQualifizierte(t, static_cast<int>(t.runden.size()) - 1);
    n.insert(n.end(), direkt.begin(), direkt.end());
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    return n;
}

bool folgtHoffnungsrunde(const Turnier &t, int ri)
{
    return ri >= 0 && ri + 1 < static_cast<int>(t.runden.size()) && !t.runden[static_cast<std::size_t>(ri) + 1].direktWeiter.empty();
}

bool folgtKleinesFinale(const Turnier &t, int ri)
{
    return ri >= 0 && ri + 2 < static_cast<int>(t.runden.size()) && t.runden[static_cast<std::size_t>(ri) + 1].siegerWeiter;
}

std::vector<int> direktImGrossenFinale(const Turnier &t, int ri)
{
    if (!folgtKleinesFinale(t, ri))
        return {};
    const std::vector<int> &klein = t.runden[static_cast<std::size_t>(ri) + 1].startnummern;
    std::vector<int> n = t.runden[static_cast<std::size_t>(ri) + 2].startnummern;
    std::erase_if(n, [&](int nr) { return std::find(klein.begin(), klein.end(), nr) != klein.end(); });
    std::sort(n.begin(), n.end());
    return n;
}

std::vector<int> siegerDesKleinenFinales(const Turnier &t, int ri)
{
    std::vector<int> n;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !t.runden[static_cast<std::size_t>(ri)].siegerWeiter)
        return n;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Rundenergebnis e = werteRunde(t, r);
    if (!e.auswertbar)
        return n;
    const std::vector<int> dq = disqualifizierteBis(t, ri);
    double bester = 0;
    for (std::size_t i = 0; i < e.starter.size() && i < r.startnummern.size(); ++i) {
        const double platz = e.starter[i].endplatz;
        if (platz <= 0 || std::binary_search(dq.begin(), dq.end(), r.startnummern[i]) || (bester > 0 && platz > bester))
            continue;
        if (bester == 0 || platz < bester)
            n.clear();
        bester = platz;
        n.push_back(r.startnummern[i]);
    }
    return n;
}

std::vector<int> direktQualifizierte(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    std::vector<int> n = t.runden[static_cast<std::size_t>(ri)].direktWeiter;
    if (n.empty())
        return n;
    const std::vector<int> dq = disqualifizierteBis(t, ri);
    std::erase_if(n, [&](int nr) { return std::binary_search(dq.begin(), dq.end(), nr); });
    // Ausfall in der Runde davor erst nach dem Anlegen vermerkt: Es tanzt nicht weiter.
    if (ri > 0)
        for (const Rundenausfall &a : t.runden[static_cast<std::size_t>(ri) - 1].ausfaelle)
            std::erase(n, a.startnummer);
    return n;
}

bool mehrAlsVerlangt(const Turnier &t, int ri)
{
    if (ri < 1 || ri >= static_cast<int>(t.runden.size()) || folgtHoffnungsrunde(t, ri - 1) || folgtKleinesFinale(t, ri - 1))
        return false; // das Feld der Hoffnungsrunde sind die Übrigen
    const Runde &vorher = t.runden[static_cast<std::size_t>(ri) - 1];
    if (!istAuswahlrunde(vorher) || zielDerRunde(vorher) <= 0)
        return false;
    const std::vector<int> &feld = t.runden[static_cast<std::size_t>(ri)].startnummern;
    const auto n = std::count_if(feld.begin(), feld.end(), [&](int nr) {
        return std::find(vorher.direktWeiter.begin(), vorher.direktWeiter.end(), nr) == vorher.direktWeiter.end();
    });
    return static_cast<int>(n) > zielDerRunde(vorher);
}

int verlangteStarter(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return 0;
    return zielDerRunde(t.runden[static_cast<std::size_t>(ri)]) + static_cast<int>(direktQualifizierte(t, ri).size());
}

int mindestschnitt(const Turnier &t, const Runde &r)
{
    if (r.direktWeiter.size() >= 2 && aktiveStarter(t, r).empty()) // Hoffnungsrunde ganz ausgefallen: Die direkt Qualifizierten tanzen allein weiter
        return 0;
    return r.direktWeiter.empty() && !r.begegnungen ? 2 : 1;
}

bool alteDqPlaetze(const Turnier &t)
{
    return t.dqAufruecken && t.ablauf.zustand == Ablaufzustand::Abgeschlossen;
}

std::vector<std::pair<int, std::vector<int>>> andersGezaehlte(const Veranstaltung &v)
{
    std::vector<std::pair<int, std::vector<int>>> l;
    for (const Turnier &t : v.turniere) {
        if (!v.alteZaehlung || turnierstand(t).zustand != Turnierzustand::Abgeschlossen)
            continue;
        std::vector<int> nummern;
        for (const Runde &r : t.runden)
            for (const Rundenausfall &a : r.ausfaelle)
                if (a.art == Ausfallart::NichtAngetreten && a.abTanz <= 0 && nieGestartet(t, a.startnummer)
                    && std::find(nummern.begin(), nummern.end(), a.startnummer) == nummern.end())
                    nummern.push_back(a.startnummer);
        if (!nummern.empty())
            l.emplace_back(t.id, std::move(nummern));
    }
    return l;
}

bool istHoffnungsrunde(const Turnier &t, int ri)
{
    if (ri >= 1 && folgtHoffnungsrunde(t, ri - 1))
        return true;
    if (ri < 1 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &vor = t.runden[static_cast<std::size_t>(ri) - 1];
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const Runde &nach = t.runden[static_cast<std::size_t>(ri) + 1];
    if (istPlatzierungsrunde(vor) || istPlatzierungsrunde(r) || r.startnummern.empty())
        return false;
    auto in = [](const std::vector<int> &l, int nr) { return std::find(l.begin(), l.end(), nr) != l.end(); };
    for (int nr : r.startnummern)
        if (!in(vor.startnummern, nr))
            return false; // nur Paare der Runde davor
    for (int nr : vor.startnummern)
        if (!in(r.startnummern, nr) && in(nach.startnummern, nr))
            return true; // Qualifizierte gehen an ihr vorbei
    return false;
}

bool folgerundeOhneBeste(const Turnier &t, int ri)
{
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    if (!istAuswahlrunde(r))
        return false;
    const std::vector<int> weiter = weitergekommene(t, ri); // aufsteigend
    const std::vector<int> summen = wertungskreuze(t, r), dq = disqualifizierteBis(t, ri);
    int besteWeiter = 0;
    for (std::size_t i = 0; i < summen.size(); ++i)
        if (std::binary_search(weiter.begin(), weiter.end(), r.startnummern[i]))
            besteWeiter = std::max(besteWeiter, summen[i]);
    int bessere = 0;
    for (std::size_t i = 0; i < summen.size(); ++i) {
        const int nr = r.startnummern[i];
        const bool ausfall = std::binary_search(dq.begin(), dq.end(), nr)
                             || std::any_of(r.ausfaelle.begin(), r.ausfaelle.end(),
                                            [nr](const Rundenausfall &a) { return a.startnummer == nr && a.abTanz == 0; });
        if (!ausfall && summen[i] > besteWeiter && !std::binary_search(weiter.begin(), weiter.end(), nr))
            ++bessere;
    }
    return bessere >= 2;
}

bool folgtFinaleNachVorgabe(const Runde &r)
{
    return istAuswahlrunde(r) && zielDerRunde(r) > 0 && ajsRundentyp(zielDerRunde(r), false) == "finale";
}

// WDSF-Name der Auswahlrunde `ri` (Rules E.8.1.1) oder leer. Steht die nächste Runde, entscheidet sie;
// sonst die Paarzahl wie bei der absoluten Wertung (ajsRundentyp, mit den Gleichständen nach HB 4.2).
// Die Zielgrößen der Rundentabellen (12 bzw. 16 bis 24) ergeben dasselbe.
static std::string wdsfRundenname(const Turnier &t, int ri)
{
    const int n = static_cast<int>(t.runden.size());
    int j = ri + 1;
    while (j < n && istHoffnungsrunde(t, j))
        ++j;
    if (j < n) {
        if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(j)]))
            return "Halbfinale";
        return wdsfRundenname(t, j) == "Halbfinale" ? "Viertelfinale" : "";
    }
    const std::size_t paare = t.runden[static_cast<std::size_t>(ri)].startnummern.size();
    return paare <= 14 || (paare <= 24 && folgtFinaleNachVorgabe(t.runden[static_cast<std::size_t>(ri)])) ? "Halbfinale" : paare <= 28 ? "Viertelfinale" : "";
}

std::string rundenName(const Turnier &t, int ri)
{
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return {};
    if (const std::string &b = t.runden[static_cast<std::size_t>(ri)].bezeichnung; !b.empty())
        return b; // vom Ablauf der Regeldatei („Großes Finale“)
    if (istPlatzierungsrunde(t.runden[static_cast<std::size_t>(ri)]))
        return "Endrunde";
    if (ri == 0)
        return "Vorrunde";
    if (istHoffnungsrunde(t, ri))
        return "Hoffnungsrunde";
    if (verbandDesTurniers(t) == Verband::WDSF)
        if (const std::string w = wdsfRundenname(t, ri); !w.empty())
            return w;
    int zwischen = 0;
    for (int j = 1; j <= ri; ++j)
        zwischen += istAuswahlrunde(t.runden[static_cast<std::size_t>(j)]) && !istHoffnungsrunde(t, j);
    return satz("%1. Zwischenrunde", zwischen);
}

std::string rundenNameEnglisch(const Turnier &t, int ri, const Regelwerk &regeln)
{
    const std::string de = rundenName(t, ri);
    const std::size_t naechste = static_cast<std::size_t>(ri) + 1;
    bool vorEndrunde = false;
    if (ri > 0 && naechste < t.runden.size()) {
        vorEndrunde = istPlatzierungsrunde(t.runden[naechste]);
    } else if (ri > 0 && naechste == t.runden.size() && !platzierungErreicht(t)) {
        // Nächste Runde noch nicht angelegt: Plan wie bei den Ausdrucken (druck, rundenEintraege).
        const auto plan = sternchenWirksam(t, regeln)
            ? rundenplanDesTurniers(t, false, regeln)
            : schlageRundenfolgeVor(static_cast<int>(t.runden.front().startnummern.size()), true, regeln, t.turnierart);
        vorEndrunde = naechste + 1 == plan.size(); // der Plan endet mit der Endrunde
    }
    return englischerRundenname(de, vorEndrunde);
}

bool kreuzeLiegenVor(const Runde &r)
{
    if (r.eingabeart == Eingabeart::Kreuzsumme)
        return std::any_of(r.kreuzsummen.begin(), r.kreuzsummen.end(), [](int k) { return k > 0; });
    for (const auto &tanz : r.wertungen)
        for (const auto &zeile : tanz)
            for (int w : zeile)
                if (w != 0)
                    return true;
    return false;
}

std::vector<std::vector<std::vector<int>>> effektiveKreuze(const Runde &r)
{
    Kreuzwertungen w = r.wertungen;
    for (const Rundenausfall &a : r.ausfaelle) {
        const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), a.startnummer);
        if (it != r.startnummern.end())
            trageAusfallInKreuzrundeEin(w, static_cast<int>(it - r.startnummern.begin()), a.abTanz);
    }
    return w;
}

std::vector<int> kreuzsummenDerRunde(const Runde &r)
{
    std::vector<int> summen(r.startnummern.size(), 0);
    if (r.eingabeart == Eingabeart::Kreuzsumme) {
        for (std::size_t i = 0; i < summen.size() && i < r.kreuzsummen.size(); ++i)
            summen[i] = std::max(0, r.kreuzsummen[i]);
        for (const Rundenausfall &a : r.ausfaelle) {
            const auto it = std::find(r.startnummern.begin(), r.startnummern.end(), a.startnummer);
            if (it != r.startnummern.end() && a.abTanz == 0)
                summen[static_cast<std::size_t>(it - r.startnummern.begin())] = 0;
        }
        return summen;
    }
    const Kreuzwertungen w = effektiveKreuze(r);
    for (const auto &tanz : w)
        for (std::size_t s = 0; s < tanz.size() && s < summen.size(); ++s)
            for (int k : tanz[s])
                summen[s] += k ? 1 : 0;
    return summen;
}

// Kreuze je Starter von `r` aus jeder mitzählenden Runde: erst die früheren, zuletzt die eigenen.
static std::vector<std::vector<int>> kreuzeJeRunde(const Turnier &t, const Runde &r)
{
    std::vector<std::vector<int>> l;
    for (int j : r.kreuzeAusRunden) {
        if (j < 0 || j >= static_cast<int>(t.runden.size()) || &t.runden[static_cast<std::size_t>(j)] == &r)
            continue;
        // Öffentliche Fassung: gerechnet wird mit der vollen Runde, sonst fehlten die Kreuze gesperrter Paare.
        const Runde &x = t.runden[static_cast<std::size_t>(j)], &frueher = x.voll ? *x.voll : x;
        const std::vector<int> summen = kreuzsummenDerRunde(frueher);
        std::vector<int> &dazu = l.emplace_back();
        for (int nr : r.startnummern) {
            const auto k = static_cast<std::size_t>(std::find(frueher.startnummern.begin(), frueher.startnummern.end(), nr) - frueher.startnummern.begin());
            dazu.push_back(k < summen.size() ? summen[k] : 0);
        }
    }
    l.push_back(kreuzsummenDerRunde(r));
    return l;
}

std::vector<int> wertungskreuze(const Turnier &t, const Runde &r)
{
    const auto je = kreuzeJeRunde(t, r);
    std::vector<int> summen = je.back();
    for (std::size_t j = 0; j + 1 < je.size(); ++j)
        for (std::size_t i = 0; i < summen.size() && i < je[j].size(); ++i)
            summen[i] += je[j][i];
    return summen;
}

std::string wertungskreuzeText(const Turnier &t, const Runde &r, int startnummer)
{
    const auto i = static_cast<std::size_t>(std::find(r.startnummern.begin(), r.startnummern.end(), startnummer) - r.startnummern.begin());
    const auto je = kreuzeJeRunde(t, r);
    int summe = 0;
    std::string teile;
    for (const auto &x : je) {
        const int k = i < x.size() ? x[i] : 0;
        summe += k;
        teile += (teile.empty() ? "" : " + ") + std::to_string(k);
    }
    return std::to_string(summe) + (je.size() > 1 ? " (" + teile + ")" : std::string());
}

int zielDerRunde(const Runde &r)
{
    const int n = static_cast<int>(r.startnummern.size());
    return r.zielzahl == 0 ? r.zuQualifizieren : r.zielzahl == kAlleWeiter ? n : std::min(r.zielzahl, n);
}

int standardGruppenzahl(int paare, int paareJeGruppe)
{
    const int je = std::max(1, paareJeGruppe);
    return std::max(1, (paare + je - 1) / je);
}

int kreuzvorgabeOhneGesetzte(int kreuzvorgabe, int gesetzte)
{
    return std::max(0, kreuzvorgabe - std::max(0, gesetzte));
}

std::string pruefeSternchen(const std::string &turnierform, int paare, int gesetzte, const Regelwerk &regeln)
{
    const Sternchenregeln &s = regeln.regeln.sternchen;
    if (gesetzte <= 0 || !s.vorhanden)
        return {};
    const bool betroffen = std::find(s.formen.begin(), s.formen.end(), turnierform) != s.formen.end();
    if (betroffen && paare < s.mindestpaare)
        return satz("Sternchen erst ab %1 Paaren (TSO F I 4.2.4.1/4.4.4.1); gemeldet sind %2 Paare.", s.mindestpaare, paare);
    return {};
}

// --- Sternchenpaare im Turnier ----------------------------------------------

namespace {

bool gesetzt(const Meldung &m)
{
    return startet(m) && m.gesetztFuerRunde >= 2;
}

bool sternchenFormGreift(const Turnier &t, const Regelwerk &regeln)
{
    const Sternchenregeln &s = regeln.regeln.sternchen;
    return !regeln.fehlt && s.vorhanden && std::find(s.formen.begin(), s.formen.end(), t.turnierform) != s.formen.end()
           && !istWdsfOpenPaarturnier(t);
}

} // namespace

const Sternchenregeln::Zeile *sternchenzeile(int paare, const Regelwerk &regeln)
{
    for (const auto &z : regeln.regeln.sternchen.tabelle)
        if (paare >= z.von && paare <= z.bis)
            return &z;
    return nullptr;
}

int sternchenPaareImTurnier(const Turnier &t, bool nurAnwesende, bool vorErsterRunde)
{
    int n = 0;
    if (t.runden.empty() || vorErsterRunde) {
        for (const Meldung &m : t.meldungen)
            n += startet(m) && (!nurAnwesende || m.anwesenheit == Anwesenheit::Anwesend || m.gesetztFuerRunde >= 2);
        return n;
    }
    const auto &erste = t.runden.front().startnummern;
    n = static_cast<int>(erste.size());
    for (const Meldung &m : t.meldungen)
        n += gesetzt(m) && std::find(erste.begin(), erste.end(), m.startnummer) == erste.end();
    return n;
}

bool sternchenWirksam(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende, bool vorErsterRunde)
{
    if (!sternchenFormGreift(t, regeln) || std::none_of(t.meldungen.begin(), t.meldungen.end(), gesetzt))
        return false;
    const int paare = sternchenPaareImTurnier(t, nurAnwesende, vorErsterRunde);
    if (paare >= regeln.regeln.sternchen.mindestpaare)
        return true;
    // STERN-2: Veröffentlichte Sterne gelten auch, wenn weniger starten – solange es ihre Zwischenrunde gibt.
    const auto plan = schlageRundenfolgeVor(paare, false, regeln, t.turnierart);
    const std::vector<int> *erste = t.runden.empty() || vorErsterRunde ? nullptr : &t.runden.front().startnummern;
    return std::all_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        if (!gesetzt(m))
            return true;
        const auto r = static_cast<std::size_t>(m.gesetztFuerRunde);
        return plan.size() >= r && plan[r - 1].art == Rundenart::Zwischenrunde
               // Nach der früheren Regel begonnen: Die Gesetzten tanzten schon die erste Runde.
               && !(erste && std::find(erste->begin(), erste->end(), m.startnummer) != erste->end());
    });
}

std::vector<int> sternchenpaare(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende, bool vorErsterRunde)
{
    std::vector<int> n;
    if (!sternchenWirksam(t, regeln, nurAnwesende, vorErsterRunde))
        return n;
    for (const Meldung &m : t.meldungen)
        if (gesetzt(m))
            n.push_back(m.startnummer);
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    return n;
}

std::vector<int> sternchenpaareFuerRunde(const Turnier &t, int runde, const Regelwerk &regeln, bool nurAnwesende,
                                         bool vorErsterRunde)
{
    std::vector<int> n;
    if (runde < 2)
        return n;
    for (int nr : sternchenpaare(t, regeln, nurAnwesende, vorErsterRunde))
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == nr && gesetzt(m) && m.gesetztFuerRunde == runde) {
                n.push_back(nr);
                break;
            }
    return n;
}

std::vector<int> sternchenInFolgerunde(const Turnier &t, int ri, const Regelwerk &regeln)
{
    std::vector<int> n;
    if (ri < 0 || ri >= static_cast<int>(t.runden.size()) || !sternchenWirksam(t, regeln))
        return n;
    const auto &erste = t.runden.front().startnummern;
    const bool ohneCheckin = std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        return m.anwesenheit == Anwesenheit::Offen && std::find(erste.begin(), erste.end(), m.startnummer) != erste.end();
    });
    const auto schonGetanzt = [&](int nr) {
        for (int i = 0; i <= ri; ++i) {
            const auto &l = t.runden[static_cast<std::size_t>(i)].startnummern;
            if (std::find(l.begin(), l.end(), nr) != l.end())
                return true;
        }
        return false;
    };
    for (int nr : sternchenpaareFuerRunde(t, ri + 2, regeln))
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == nr) {
                if ((ohneCheckin || m.anwesenheit == Anwesenheit::Anwesend) && !schonGetanzt(nr))
                    n.push_back(nr);
                break;
            }
    return n;
}

std::vector<int> offeneSternchenpaare(const Turnier &t, const Regelwerk &regeln, int bisRunde)
{
    std::vector<int> n;
    if (t.runden.empty())
        return n;
    const auto &erste = t.runden.front().startnummern;
    const bool ohneCheckin = std::any_of(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) {
        return m.anwesenheit == Anwesenheit::Offen && std::find(erste.begin(), erste.end(), m.startnummer) != erste.end();
    });
    std::vector<int> spaeter; // Startnummern der Runden 0 … bisRunde
    for (std::size_t i = 0; i < t.runden.size() && (bisRunde < 0 || static_cast<int>(i) <= bisRunde); ++i)
        spaeter.insert(spaeter.end(), t.runden[i].startnummern.begin(), t.runden[i].startnummern.end());
    std::sort(spaeter.begin(), spaeter.end());
    for (int nr : sternchenpaare(t, regeln))
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == nr) {
                if ((ohneCheckin || m.anwesenheit == Anwesenheit::Anwesend)
                    && !std::binary_search(spaeter.begin(), spaeter.end(), nr))
                    n.push_back(nr);
                break;
            }
    return n;
}

std::string sternchenSperreErsteRunde(const Turnier &t, const Regelwerk &regeln, bool nurAnwesende)
{
    if (!sternchenWirksam(t, regeln, nurAnwesende, true))
        return {};
    const int paare = sternchenPaareImTurnier(t, nurAnwesende, true);
    const auto plan = schlageRundenfolgeVor(paare, false, regeln, t.turnierart);
    std::vector<std::string> ohneZr;
    for (const Meldung &m : t.meldungen) {
        if (!gesetzt(m))
            continue;
        const auto r = static_cast<std::size_t>(m.gesetztFuerRunde);
        if (plan.size() < r || plan[r - 1].art != Rundenart::Zwischenrunde)
            ohneZr.push_back(std::to_string(m.startnummer));
    }
    if (!ohneZr.empty()) {
        std::string nr;
        for (const auto &s : ohneZr)
            nr += (nr.empty() ? "" : ", ") + s;
        return satz("Sternchenpaare (%1) sind für eine Runde gesetzt, die bei %2 Paaren keine Zwischenrunde ist (TSO F I "
                    "4.2.4.1: ein Stern = 1., zwei Sterne = 2. Zwischenrunde). Bitte die Markierung in der Startliste prüfen.",
                    nr, paare);
    }
    return {};
}

std::vector<std::string> sternchenHinweise(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<std::string> h;
    if (!sternchenFormGreift(t, regeln))
        return h;
    const Sternchenregeln &s = regeln.regeln.sternchen;
    int einStern = 0, zweiSterne = 0, weiter = 0;
    for (const Meldung &m : t.meldungen) {
        if (!gesetzt(m))
            continue;
        einStern += m.gesetztFuerRunde == 2;
        zweiSterne += m.gesetztFuerRunde == 3;
        weiter += m.gesetztFuerRunde > 3;
    }
    const int alle = einStern + zweiSterne + weiter;
    const int paare = sternchenPaareImTurnier(t, false);
    if (alle > 0 && paare < s.mindestpaare) {
        h.push_back(pruefeSternchen(t.turnierform, paare, alle, regeln) + " "
                    + (sternchenWirksam(t, regeln, false)
                           ? satz("Veröffentlichte Sterne gelten trotzdem, die gesetzten Paare steigen in ihrer Zwischenrunde ein. Waren es "
                                  "schon bei der Veröffentlichung weniger, die Markierung in der Startliste löschen.")
                           : satz("Eine Zwischenrunde für die gesetzten Paare gibt es bei dieser Paarzahl nicht, sie tanzen ab der ersten "
                                  "Runde.")));
        return h;
    }
    if (const Sternchenregeln::Zeile *z = sternchenzeile(paare, regeln);
        z && (z->einStern != einStern || z->zweiSterne != zweiSterne)) {
        h.push_back(
            z->zweiSterne > 0 || zweiSterne > 0
                ? satz("Tabelle 4.2.4.5 (TSO F I 4.2.4/4.4.4) sieht bei %1 Paaren %2 Paare mit einem Stern und %3 mit zwei "
                       "Sternen vor; gesetzt sind %4 bzw. %5. Verbindlich ist die Meldezahl bei der Veröffentlichung (4.2.4.4); "
                       "bei geteilten Ranglistenplätzen werden alle betroffenen Paare gesetzt (4.2.4.3).",
                       paare, z->einStern, z->zweiSterne, einStern, zweiSterne)
                : satz("Tabelle 4.2.4.5 (TSO F I 4.2.4/4.4.4) sieht bei %1 Paaren %2 Paare mit einem Stern vor; gesetzt sind %3. "
                       "Verbindlich ist die Meldezahl bei der Veröffentlichung (4.2.4.4); bei geteilten Ranglistenplätzen werden "
                       "alle betroffenen Paare gesetzt (4.2.4.3).",
                       paare, z->einStern, einStern));
    }
    if (weiter > 0)
        h.push_back(satz("%1 %2 für eine spätere Runde als die zweite Zwischenrunde gesetzt; die TSO kennt nur einen oder zwei "
                         "Sterne (F I 4.2.4.1).",
                         weiter, (weiter == 1 ? satz("Paar ist") : satz("Paare sind"))));
    if (alle > 0) {
        const auto plan = schlageRundenfolgeVor(paare, false, regeln, t.turnierart);
        const auto pruefe = [&](std::size_t runde, int gesetzteDort) {
            if (gesetzteDort > 0 && (plan.size() < runde || plan[runde - 1].art != Rundenart::Zwischenrunde))
                h.push_back(satz(
                    "Für Runde %1 gesetzte Paare: Bei %2 Paaren sieht die Rundenfolge diese Runde nicht als Zwischenrunde vor.",
                    runde, paare));
        };
        pruefe(2, einStern);
        pruefe(3, zweiSterne);
    }
    return h;
}

} // namespace tz
