#include "kern/ajs24.h"

#include "kern/ajsskating.h"
#include "kern/rundenablauf.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <algorithm>

namespace tz {

namespace {

bool enthaelt(const std::vector<int> &l, int x) { return std::find(l.begin(), l.end(), x) != l.end(); }

// Werte eines WR in einem Tanz und einer Spalte mit den Paaren, die dort zählen.
struct Reihe {
    std::vector<int> nummern;
    std::vector<int> werte;
};

// Im Finale nur die Paare, die den Tanz getanzt haben. In der Auswahlrunde zählt
// der Zettel wie abgegeben: Fällt ein Paar danach aus, behält es seinen Platz in
// der Reihe, und niemand bekommt nachträglich sein Kreuz (wie bei Kreuzrunden).
// Ist an der Grenze noch zu wählen, war der Zettel nicht fertig: dann stehen nur
// die Paare zur Wahl, die den Tanz tanzen. verlangt < 0: Finale.
Reihe reihe(const AjsRunde &a, const std::vector<int> &nummern, const std::map<int, int> &abTanz, int tanz, int wrId, int spalte,
            int verlangt)
{
    const bool finale = verlangt < 0;
    Reihe l, tanzend;
    for (int nr : nummern) {
        const auto ab = abTanz.find(nr);
        const bool gewertet = ab == abTanz.end() || tanz < ab->second;
        const int w = ajsWert(ajsWertung(a, tanz, nr, wrId), spalte);
        if (!gewertet && (finale || w < 0))
            continue;
        l.nummern.push_back(nr);
        l.werte.push_back(w);
        if (gewertet) {
            tanzend.nummern.push_back(nr);
            tanzend.werte.push_back(w);
        }
    }
    return !finale && tanzend.nummern.size() < l.nummern.size() && ajsKreuzeAusWerten(l.werte, verlangt).zuWaehlen > 0 ? tanzend : l;
}

// Unklare Werte einer Reihe. Ein Gleichstand an der Grenze zählt erst, wenn alle Werte da sind.
std::vector<AjsUnklar> unklar(const Reihe &l, int wrId, int tanz, int spalte, int verlangt)
{
    std::vector<AjsUnklar> u;
    const auto melde = [&](const std::vector<int> &starter, bool doppelt, int zuWaehlen) {
        AjsUnklar x{wrId, tanz, spalte, doppelt, l.werte[static_cast<std::size_t>(starter.front())], {}, zuWaehlen};
        for (int s : starter)
            x.startnummern.push_back(l.nummern[static_cast<std::size_t>(s)]);
        std::sort(x.startnummern.begin(), x.startnummern.end());
        u.push_back(std::move(x));
    };
    if (verlangt < 0) {
        for (const std::vector<int> &g : ajsGleicheWerte(l.werte))
            melde(g, true, 0);
    } else if (const AjsKreuze k = ajsKreuzeAusWerten(l.werte, verlangt); k.zuWaehlen > 0) {
        melde(k.grenzgleich, false, k.zuWaehlen);
    }
    return u;
}

std::vector<int> wertende(const AjsRunde &a)
{
    std::vector<int> l;
    for (const auto &g : a.gruppen)
        for (int id : g)
            if (!enthaelt(a.ausgefallen, id))
                l.push_back(id);
    return l;
}

std::vector<AjsUnklar> unklareWerte(const AjsRunde &a, const std::vector<int> &nummern, int anzahlTaenze, const std::map<int, int> &abTanz,
                                    int verlangt, int wrId, int tanz)
{
    std::vector<AjsUnklar> l;
    for (int d = 0; d < anzahlTaenze; ++d)
        if (tanz < 0 || d == tanz)
            for (int id : wertende(a))
                if (wrId == 0 || id == wrId)
                    for (int s = 0; s < static_cast<int>(ajsSpalten(a, d).size()); ++s) {
                        const auto u = unklar(reihe(a, nummern, abTanz, d, id, s, verlangt), id, d, s, verlangt);
                        l.insert(l.end(), u.begin(), u.end());
                    }
    return l;
}

std::string verbunden(const std::vector<int> &nummern)
{
    std::string s;
    for (std::size_t i = 0; i < nummern.size(); ++i)
        s = i == 0 ? std::to_string(nummern[i]) : i + 1 == nummern.size() ? satz("%1 und %2", s, nummern[i]) : s + ", " + std::to_string(nummern[i]);
    return s;
}

} // namespace

bool ajsMitSkating(const AjsRegeln &g) { return g.verfahren == kAjs24; }
bool istAjsPunkterunde(const Runde &r) { return istAjsRunde(r) && !ajsMitSkating(r.ajs.regeln); }

std::vector<int> ajsKriterienwahl(const AjsRegeln &g) { return ajsMitSkating(g) ? std::vector<int>{1, 2, 4} : std::vector<int>{}; }

int ajsKriterienvorgabe(const AjsRegeln &g, const std::string &form, const std::string &typ)
{
    if (!ajsMitSkating(g))
        return 0;
    for (const AjsGeltung &x : g.geltung)
        if (std::find(x.formen.begin(), x.formen.end(), form) != x.formen.end())
            for (const auto &[rt, n] : x.kriterien)
                if (rt == typ)
                    return n;
    // Nach Ermessen angesetzt: wie bei den Meisterschaften.
    return typ == "finale" || typ == "halbfinale" ? 2 : 1;
}

int ajsSpalteDerKomponente(const AjsRunde &a, int tanz, const AjsKomponentenregel &k)
{
    const bool solo = tanz >= 0 && tanz < static_cast<int>(a.tanzarten.size())
                      && a.tanzarten[static_cast<std::size_t>(tanz)] == AjsTanzart::Solo;
    if (solo || (ajsMitSkating(a.regeln) && a.kriterien == 4))
        return k.wert;
    return ajsMitSkating(a.regeln) && a.kriterien == 2 ? k.zusammen : 0;
}

std::vector<AjsSpalte> ajsSpalten(const AjsRunde &a, int tanz, int gruppe)
{
    const AjsRegeln &g = a.regeln;
    const bool solo = tanz >= 0 && tanz < static_cast<int>(a.tanzarten.size())
                      && a.tanzarten[static_cast<std::size_t>(tanz)] == AjsTanzart::Solo;
    std::vector<AjsSpalte> l;
    const auto dazu = [&](int spalte, const AjsKomponentenregel &k) {
        if (spalte >= static_cast<int>(l.size()))
            l.resize(static_cast<std::size_t>(spalte) + 1);
        AjsSpalte &s = l[static_cast<std::size_t>(spalte)];
        s.kuerzel += (s.kuerzel.empty() ? "" : "+") + k.kuerzel;
        s.name += (s.name.empty() ? "" : ", ") + k.name;
    };
    for (const AjsKomponentenregel &k : g.komponenten)
        if (ajsMitSkating(g) || k.gruppe == gruppe)
            dazu(ajsSpalteDerKomponente(a, tanz, k), k);
    // Ohne Komponenten in den Daten so viele Werte wie bisher.
    if (l.empty())
        l.resize(solo ? 2 : 1);
    return l;
}

int verlangteKreuze(const Runde &r) { return istPlatzierungsrunde(r) ? -1 : std::max(0, r.zuQualifizieren); }

std::vector<AjsUnklar> ajsUnklareWerte(const Turnier &t, const Runde &r, int wrId, int tanz)
{
    if (!istAjsRunde(r) || !ajsMitSkating(r.ajs.regeln) || verlangteKreuze(r) == 0)
        return {};
    std::map<int, int> abTanz;
    for (const Rundenausfall &x : r.ausfaelle) {
        const auto [it, neu] = abTanz.try_emplace(x.startnummer, std::max(0, x.abTanz));
        if (!neu)
            it->second = std::min(it->second, std::max(0, x.abTanz));
    }
    return unklareWerte(r.ajs, r.startnummern, static_cast<int>(effektiveTaenze(t, r).size()), abTanz, verlangteKreuze(r), wrId, tanz);
}

std::string ajsUnklarText(const AjsRunde &a, const AjsUnklar &u)
{
    const std::vector<AjsSpalte> spalten = ajsSpalten(a, u.tanz);
    const std::string was = spalten.size() > 1 && u.spalte < static_cast<int>(spalten.size())
                                ? spalten[static_cast<std::size_t>(u.spalte)].kuerzel + ": "
                                : std::string();
    const std::string wert = ajsWertText(u.wert, a.regeln), paare = verbunden(u.startnummern);
    if (u.doppelt)
        return was + satz("%1 steht mehrfach, bei %2; im Finale bekommt jedes Paar einen eigenen Wert", wert, paare);
    return was
           + (u.zuWaehlen == 1 ? satz("%1 steht an der Grenze bei %2, nur eines davon bekommt ein Kreuz", wert, paare)
                               : satz("%1 steht an der Grenze bei %2, nur %3 davon bekommen ein Kreuz", wert, paare, u.zuWaehlen));
}

std::string ajsErgebnisText(const AjsAuswertung &e, const AjsPaarergebnis &p)
{
    switch (e.art) {
    case AjsErgebnisart::Punkte: return p.klasse.empty() ? ajsPunkteText(p.gesamt) : p.klasse;
    case AjsErgebnisart::Kreuze: return std::to_string(p.gesamt);
    case AjsErgebnisart::Plaetze: break;
    }
    return {};
}

std::string ajsTanzText(const AjsAuswertung &e, const AjsTanzergebnis &d)
{
    if (e.art == AjsErgebnisart::Punkte)
        return ajsPunkteText(d.summe);
    if (d.komponenten.empty() && d.tanzplatz <= 0)
        return {}; // nach einem Ausfall nicht mehr getanzt; im Finale zählt dann der letzte Tanzplatz
    if (e.art == AjsErgebnisart::Kreuze)
        return std::to_string(d.summe);
    const int zehntel = static_cast<int>(d.tanzplatz * 10 + 0.5);
    return std::to_string(zehntel / 10) + (zehntel % 10 ? "," + std::to_string(zehntel % 10) : std::string());
}

namespace {

// AJS mit Skating: aus den Werten jedes WR werden Kreuze (Auswahl) oder Plätze (Finale).
class Umrechnung
{
public:
    Umrechnung(const AjsRunde &a, const std::vector<int> &nummern, const std::map<int, int> &abTanz, int verlangt, AjsAuswertung &e)
        : m_a(a), m_nummern(nummern), m_abTanz(abTanz), m_verlangt(verlangt), m_finale(verlangt < 0), m_richter(wertende(a)), m_e(e)
    {
    }

    void werte(int anzahlTaenze, const std::set<int> &dq)
    {
        legePaareAn(dq);
        for (int d = 0; d < anzahlTaenze; ++d)
            werteTanz(d);
        for (AjsPaarergebnis &p : m_e.paare)
            fasseZusammen(p);
        if (m_finale && !m_dabei.empty() && anzahlTaenze > 0)
            uebernimmPlaetze(werteAjsSkating(m_plaetze));
    }

private:
    void legePaareAn(const std::set<int> &dq)
    {
        for (int nr : m_nummern) {
            AjsPaarergebnis p;
            p.startnummer = nr;
            const auto it = m_abTanz.find(nr);
            if (it != m_abTanz.end()) {
                p.gewertetBis = it->second;
                p.disqualifiziert = dq.count(nr) > 0;
                p.letzter = p.disqualifiziert || it->second == 0;
            }
            // Wer vor der Runde zurückgezogen hat, zählt im Skating nicht mit, sondern steht dahinter.
            if (it == m_abTanz.end() || it->second > 0)
                m_dabei.push_back(nr);
            m_stelle[nr] = m_e.paare.size();
            m_e.paare.push_back(std::move(p));
        }
    }

    void werteTanz(int d)
    {
        const std::vector<AjsSpalte> spalten = ajsSpalten(m_a, d);
        for (AjsPaarergebnis &p : m_e.paare) {
            AjsTanzergebnis te;
            te.art = d < static_cast<int>(m_a.tanzarten.size()) ? m_a.tanzarten[static_cast<std::size_t>(d)] : AjsTanzart::Gruppe;
            if (p.gewertetBis < 0 || d < p.gewertetBis)
                for (const AjsSpalte &s : spalten) {
                    AjsKomponentenergebnis k;
                    k.kuerzel = s.kuerzel;
                    te.komponenten.push_back(std::move(k));
                }
            p.taenze.push_back(std::move(te));
        }
        m_plaetze.emplace_back(m_dabei.size());
        for (std::size_t s = 0; s < spalten.size(); ++s)
            for (int id : m_richter)
                werteZettel(d, s, id);
    }

    void werteZettel(int d, std::size_t spalte, int id)
    {
        const Reihe l = reihe(m_a, m_nummern, m_abTanz, d, id, static_cast<int>(spalte), m_verlangt);
        const std::vector<int> stimmen = m_finale ? ajsPlaetzeAusWerten(l.werte) : ajsKreuzeAusWerten(l.werte, m_verlangt).kreuze;
        std::map<int, int> platz;
        for (std::size_t i = 0; i < l.nummern.size(); ++i) {
            platz[l.nummern[i]] = stimmen[i];
            AjsTanzergebnis &te = m_e.paare[m_stelle[l.nummern[i]]].taenze.back();
            if (spalte >= te.komponenten.size())
                continue; // Zettel nach einem Ausfall
            AjsKomponentenergebnis &k = te.komponenten[spalte];
            k.wertungsrichterIds.push_back(id);
            k.werte.push_back(l.werte[i]);
            k.gestrichen.push_back(false);
            k.stimmen.push_back(stimmen[i]);
        }
        // Nach einem Ausfall schlechteste Wertung, wie im Skating mit Plätzen.
        for (std::size_t i = 0; m_finale && i < m_dabei.size(); ++i)
            m_plaetze.back()[i].push_back(platz.count(m_dabei[i]) ? platz[m_dabei[i]] : static_cast<int>(m_dabei.size()));
    }

    void fasseZusammen(AjsPaarergebnis &p) const
    {
        for (AjsTanzergebnis &te : p.taenze)
            for (AjsKomponentenergebnis &k : te.komponenten) {
                long long summe = 0;
                for (int w : k.werte)
                    summe += w;
                const long long n = static_cast<long long>(k.werte.size());
                k.ergebnis = n ? static_cast<int>((20 * summe + n) / (2 * n)) : 0;
                if (!m_finale)
                    for (int x : k.stimmen) {
                        te.summe += x;
                        p.gesamt += x;
                    }
            }
    }

    void uebernimmPlaetze(const Endergebnis &s)
    {
        for (std::size_t i = 0; i < m_dabei.size(); ++i) {
            AjsPaarergebnis &p = m_e.paare[m_stelle[m_dabei[i]]];
            p.skating = s.plaetze[i];
            for (std::size_t d = 0; d < p.taenze.size(); ++d)
                p.taenze[d].tanzplatz = s.tanzplaetze[d][i];
        }
    }

    const AjsRunde &m_a;
    const std::vector<int> &m_nummern;
    const std::map<int, int> &m_abTanz;
    const int m_verlangt;
    const bool m_finale;
    const std::vector<int> m_richter;
    AjsAuswertung &m_e;
    std::map<int, std::size_t> m_stelle; // in m_e.paare
    std::vector<int> m_dabei;
    std::vector<TanzWertungen> m_plaetze; // [tanz][dabei][wertung]
};

} // namespace

void werteAjsMitSkating(const AjsRunde &a, const std::vector<int> &nummern, int anzahlTaenze, const std::map<int, int> &abTanz,
                        const std::set<int> &dq, int verlangt, AjsAuswertung &e)
{
    for (const AjsUnklar &u : unklareWerte(a, nummern, anzahlTaenze, abTanz, verlangt, 0, -1))
        if (e.fehler.size() < 10)
            e.fehler.push_back(satz("Tanz %1, %2.", u.tanz + 1, ajsUnklarText(a, u)));
    if (e.fehler.empty())
        Umrechnung(a, nummern, abTanz, verlangt, e).werte(anzahlTaenze, dq);
}

} // namespace tz
