#include "kern/solofinale.h"

#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auslosung.h"
#include "kern/engine.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <cctype>

namespace tz {

namespace {
bool enthaelt(const std::vector<std::string> &l, const std::string &x) { return std::find(l.begin(), l.end(), x) != l.end(); }

// Tanzfolge des Finales nach dem Muster aus „gruppe“ und „solo“ je fünf Tänze; über zehn Tänze
// erst Standard, dann Latein. Passt das Muster nicht, bleibt die Folge.
std::vector<std::string> tanzfolgeMitSolo(std::vector<std::string> taenze, const std::vector<std::string> &solo,
                                          const std::vector<std::string> &muster)
{
    const std::size_t m = muster.size();
    const auto soloImMuster = static_cast<std::size_t>(std::count(muster.begin(), muster.end(), "solo"));
    if (m == 0 || taenze.size() % m != 0 || solo.size() != soloImMuster * (taenze.size() / m))
        return taenze;
    std::vector<std::string> gruppe;
    for (const std::string &tanz : taenze)
        if (!enthaelt(solo, tanz))
            gruppe.push_back(tanz);
    std::size_t s = 0, n = 0;
    for (std::size_t i = 0; i < taenze.size(); ++i)
        taenze[i] = muster[i % m] == "solo" ? solo[s++] : gruppe[n++];
    return taenze;
}
} // namespace

bool solofinaleVorgesehen(const Turnier &t, const Regelwerk &regeln)
{
    const Solofinalregeln &s = regeln.regeln.solofinale;
    return s.vorhanden && (t.wettbewerbsart.empty() || t.wettbewerbsart == kArtOhneAngabe) && enthaelt(s.formen, t.turnierform)
           && enthaelt(s.startgruppen, t.startgruppe);
}

bool solofinaleMoeglich(const Turnier &t, int ri, const Regelwerk &regeln)
{
    if (!regeln.regeln.solofinale.vorhanden || ri < 0 || ri >= static_cast<int>(t.runden.size()))
        return false;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    return istPlatzierungsrunde(r) && !(istAjsRunde(r) && r.ajs.regeln.immerZweiWerte) && !r.einzelvortrag && effektiveTaenze(t, r).size() > 1;
}

std::vector<std::string> solotaenzeVorgabe(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<std::string> l;
    for (const Klassentaenze &k : regeln.regeln.solofinale.taenze)
        if (k.turnierart == t.turnierart)
            for (const std::string &tanz : k.ohne)
                if (enthaelt(t.taenze, tanz))
                    l.push_back(tanz);
    return l;
}

bool setzeSolotaenze(Turnier &t, int ri, const std::vector<std::string> &taenze, const Regelwerk &regeln, std::string *fehler)
{
    const auto nicht = [fehler](const std::string &text) {
        if (fehler)
            *fehler = text;
        return false;
    };
    if (!solofinaleMoeglich(t, ri, regeln))
        return nicht(satz("In dieser Runde gibt es keine Solotänze."));
    Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<std::string> &alle = effektiveTaenze(t, r);
    std::vector<std::string> l;
    for (const std::string &tanz : alle)
        if (enthaelt(taenze, tanz))
            l.push_back(tanz);
    for (const std::string &tanz : taenze)
        if (!enthaelt(alle, tanz))
            return nicht(satz("%1 wird in dieser Runde nicht getanzt.", tanz));
    const bool ajs = istAjsRunde(r);
    std::vector<std::string> bisher;
    for (std::size_t i = 0; i < alle.size(); ++i)
        if (istSoloauftritt(t, r, static_cast<int>(i)))
            bisher.push_back(alle[i]);
    if (l == bisher)
        return true;
    if (ajs && (!r.ajs.wertungen.empty() || !r.ajs.abzuege.empty())) // Solo- und Gruppentanz haben verschieden viele Werte
        return nicht(satz("Die Solotänze lassen sich nur ändern, bevor in der Runde etwas erfasst ist."));
    r.auslosung = {};
    if (ajs) {
        r.ajs.tanzarten.assign(alle.size(), AjsTanzart::Gruppe);
        for (std::size_t i = 0; i < alle.size(); ++i)
            if (enthaelt(l, alle[i]))
                r.ajs.tanzarten[i] = AjsTanzart::Solo;
    } else {
        r.solotaenze = std::move(l);
        // Ganz ohne Solotänze gilt wieder die Folge des Turniers, sofern sie nur vorbelegt war.
        if (r.solotaenze.empty() && r.taenze == tanzfolgeMitSolo(t.taenze, solotaenzeVorgabe(t, regeln), regeln.regeln.ajs.finaleTanzfolge))
            r.taenze.clear();
    }
    return true;
}

std::vector<Solofolge> solofolgenDerOrte(const Turnier &t, const Regelwerk &regeln)
{
    std::vector<Solofolge> l;
    for (const Solofinalort &o : regeln.regeln.solofinale.orte)
        if (enthaelt(o.formen, t.turnierform))
            for (const Klassentaenze &k : o.folge)
                if (k.turnierart == t.turnierart && k.ohne.size() == t.taenze.size()
                    && std::is_permutation(k.ohne.begin(), k.ohne.end(), t.taenze.begin()))
                    l.push_back({o.ort, k.ohne, {k.ohne[1], k.ohne[3]}});
    return l;
}

int solofolgeFuerOrt(const std::vector<Solofolge> &folgen, const std::string &ort)
{
    // „Rom“, „Rom (EUR)“, aber nicht „Romanshorn“
    const auto beginnt = [&](const std::string &o) {
        return ort.starts_with(o) && (ort.size() == o.size() || !std::isalpha(static_cast<unsigned char>(ort[o.size()])));
    };
    for (std::size_t i = 0; i < folgen.size(); ++i)
        if (beginnt(folgen[i].ort) || (folgen[i].ort == "Rom" && (beginnt("Rome") || beginnt("Roma"))))
            return static_cast<int>(i);
    return -1;
}

bool setzeSolofolge(Turnier &t, int ri, const Solofolge &folge, const Regelwerk &regeln, std::string *fehler)
{
    if (!solofinaleMoeglich(t, ri, regeln)) {
        if (fehler)
            *fehler = satz("In dieser Runde gibt es keine Solotänze.");
        return false;
    }
    if (const std::string grund = setzeTanzfolge(t, ri, folge.taenze); !grund.empty()) {
        if (fehler)
            *fehler = grund;
        return false;
    }
    return setzeSolotaenze(t, ri, folge.solo, regeln, fehler);
}

void belegeSolofinaleVor(const Turnier &t, Runde &r, const Regelwerk &regeln)
{
    if (!istPlatzierungsrunde(r) || istAjsRunde(r) || !solofinaleVorgesehen(t, regeln))
        return;
    r.solotaenze = solotaenzeVorgabe(t, regeln);
    if (effektiveTaenze(t, r) != t.taenze)
        return;
    std::vector<std::string> folge = tanzfolgeMitSolo(t.taenze, r.solotaenze, regeln.regeln.ajs.finaleTanzfolge);
    if (folge != t.taenze)
        r.taenze = std::move(folge);
}

int solotaenzeAusJahr(const Regelwerk &regeln, const std::string &datum)
{
    const int jahr = regeln.regeln.solofinale.jahr;
    return jahr > 0 && datum.size() >= 4 && datum.substr(0, 4) != std::to_string(jahr) ? jahr : 0;
}

void belegeAjsFinaltaenzeVor(const Turnier &t, Runde &r, const Regelwerk &regeln)
{
    const AjsRegeln &g = r.ajs.regeln;
    if (!istAjsRunde(r) || !istPlatzierungsrunde(r) || g.immerZweiWerte)
        return;
    std::vector<std::string> taenze = effektiveTaenze(t, r), solo;
    for (const std::string &tanz : solotaenzeVorgabe(t, regeln))
        if (enthaelt(taenze, tanz))
            solo.push_back(tanz);
    if (solo.empty())
        return; // Tanzarten nach der Stelle (stelleRundeAufAjsUm)
    if (taenze == t.taenze) {
        taenze = tanzfolgeMitSolo(taenze, solo, g.finaleTanzfolge);
        if (taenze != t.taenze)
            r.taenze = taenze;
    }
    r.ajs.tanzarten.assign(taenze.size(), AjsTanzart::Gruppe);
    for (std::size_t i = 0; i < taenze.size(); ++i)
        if (enthaelt(solo, taenze[i]))
            r.ajs.tanzarten[i] = AjsTanzart::Solo;
}

bool istSolotanz(const Turnier &t, const Runde &r, int tanz)
{
    const std::vector<std::string> &alle = effektiveTaenze(t, r);
    return tanz >= 0 && tanz < static_cast<int>(alle.size()) && enthaelt(r.solotaenze, alle[static_cast<std::size_t>(tanz)]);
}

bool istSoloauftritt(const Turnier &t, const Runde &r, int tanz)
{
    return istAjsRunde(r) ? istPlatzierungsrunde(r) && !r.einzelvortrag && istAjsSolotanz(r, tanz) : istSolotanz(t, r, tanz);
}

bool hatSolotaenze(const Turnier &t, const Runde &r)
{
    for (int i = 0; i < static_cast<int>(effektiveTaenze(t, r).size()); ++i)
        if (istSoloauftritt(t, r, i))
            return true;
    return false;
}

std::vector<std::pair<std::string, bool>> auftritteDerRunde(const Turnier &t, const Runde &r)
{
    std::vector<std::pair<std::string, bool>> l;
    const std::vector<std::string> &taenze = effektiveTaenze(t, r);
    for (std::size_t i = 0; i < taenze.size(); ++i) {
        const bool solo = istSoloauftritt(t, r, static_cast<int>(i));
        if (solo)
            l.push_back({taenze[i], true});
        if (!solo || !istAjsRunde(r)) // bei absoluter Wertung folgt auf das Solo kein Gruppentanz
            l.push_back({taenze[i], false});
    }
    return l;
}

// --- Startfolge -----------------------------------------------------------------

namespace {
std::vector<std::vector<int>> einzeln(const std::vector<int> &folge)
{
    std::vector<std::vector<int>> l;
    for (int nr : folge)
        l.push_back({nr});
    return l;
}

void setzeAuslosung(const Turnier &t, Runde &r, const std::vector<std::vector<int>> &folgen, Losherkunft herkunft, int startwert,
                    const std::string &zeitpunkt)
{
    std::vector<int> alle = antretendePaare(r);
    std::sort(alle.begin(), alle.end());
    Rundenauslosung a;
    std::size_t s = 0;
    for (int i = 0; i < static_cast<int>(effektiveTaenze(t, r).size()); ++i)
        a.gruppen.push_back(istSoloauftritt(t, r, i) ? einzeln(folgen[s++]) : std::vector<std::vector<int>>{alle});
    a.herkunft = herkunft;
    a.jeTanz = true;
    a.startwert = startwert;
    a.zeitpunkt = zeitpunkt;
    r.auslosung = std::move(a);
}

std::size_t zahlSolotaenze(const Turnier &t, const Runde &r)
{
    std::size_t n = 0;
    for (int i = 0; i < static_cast<int>(effektiveTaenze(t, r).size()); ++i)
        n += istSoloauftritt(t, r, i);
    return n;
}
} // namespace

void loseSolofolgen(const Turnier &t, Runde &r, std::uint64_t startwert, const std::string &zeitpunkt)
{
    if (!hatSolotaenze(t, r) || antretendePaare(r).empty())
        return;
    std::vector<int> reihe = antretendePaare(r);
    std::sort(reihe.begin(), reihe.end()); // gleicher Startwert, gleiches Ergebnis
    Zufall z(startwert);
    std::vector<std::vector<int>> folgen;
    for (std::size_t n = zahlSolotaenze(t, r); n > 0; --n) {
        for (std::size_t i = reihe.size(); i > 1; --i)
            std::swap(reihe[i - 1], reihe[z.unter(i)]);
        folgen.push_back(reihe);
    }
    setzeAuslosung(t, r, folgen, Losherkunft::Ausgelost, static_cast<int>(startwert % 1000000), zeitpunkt);
}

bool setzeSolofolgen(const Turnier &t, Runde &r, const std::vector<std::vector<int>> &folgen, const std::string &zeitpunkt)
{
    if (folgen.empty() || folgen.size() != zahlSolotaenze(t, r))
        return false;
    for (const std::vector<int> &folge : folgen)
        if (!pruefeAuslosung({einzeln(folge)}, antretendePaare(r), 1).empty())
            return false;
    setzeAuslosung(t, r, folgen, Losherkunft::VonHand, 0, zeitpunkt);
    return true;
}

std::vector<int> solofolge(const Turnier &t, const Runde &r, int tanz)
{
    if (tanz < 0 || !istSoloauftritt(t, r, tanz) || !auslosungPasst(t, r))
        return {};
    std::vector<int> da = r.startnummern;
    for (const Rundenausfall &a : r.ausfaelle) // auch wer erst nach einem früheren Tanz ausschied
        if (a.abTanz <= tanz)
            std::erase(da, a.startnummer);
    std::vector<int> l;
    for (const auto &g : r.auslosung.gruppen[static_cast<std::size_t>(tanz)]) {
        if (g.size() != 1)
            return {}; // als Gruppen eingegeben, keine Reihenfolge
        if (std::find(da.begin(), da.end(), g.front()) != da.end())
            l.push_back(g.front());
    }
    return l;
}

bool solofolgenGelost(const Turnier &t, const Runde &r)
{
    for (int i = 0; i < static_cast<int>(effektiveTaenze(t, r).size()); ++i)
        if (istSoloauftritt(t, r, i) && solofolge(t, r, i).empty())
            return false;
    return true;
}

void passeRundenauslosungAn(const Turnier &t, Runde &r, const std::vector<int> &startnummern)
{
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const Auslosung alt = r.auslosung.gruppen;
    r.auslosung.gruppen = passeAuslosungAn(alt, startnummern, taenze);
    for (int i = 0; i < taenze && i < static_cast<int>(alt.size()); ++i) {
        if (!istSoloauftritt(t, r, i))
            continue;
        std::vector<int> folge;
        const auto nimm = [&](int nr) {
            if (std::find(startnummern.begin(), startnummern.end(), nr) != startnummern.end() && std::find(folge.begin(), folge.end(), nr) == folge.end())
                folge.push_back(nr);
        };
        for (const auto &g : alt[static_cast<std::size_t>(i)])
            for (int nr : g)
                nimm(nr);
        for (int nr : startnummern)
            nimm(nr);
        r.auslosung.gruppen[static_cast<std::size_t>(i)] = einzeln(folge);
    }
}

} // namespace tz
