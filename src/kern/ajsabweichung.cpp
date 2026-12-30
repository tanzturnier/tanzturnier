#include "kern/ajsabweichung.h"

#include "abweichungshilfen.h"

#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

namespace tz {

using namespace abweichung;

namespace {

// Zwischenwerte in Hunderttausendsteln Punkten (1000 je Hundertstel), erst die
// Ausgabe rundet auf Hundertstel.
constexpr long long kFein = 1000;

int hundertstel(long long fein) { return static_cast<int>(rundeHalbWeg(fein, kFein)); }

// Summen eines Paares, je Runde und gesamt.
struct Summe {
    long long diff2 = 0;   // Σ Gewicht × (2 × Wert − vergleich2)
    long long eigene = 0;  // Σ Gewicht × Wert
    long long andere2 = 0; // Σ Gewicht × vergleich2
    long long n = 0;       // Σ Gewicht
    void operator+=(const Summe &s)
    {
        diff2 += s.diff2;
        eigene += s.eigene;
        andere2 += s.andere2;
        n += s.n;
    }
};

// Wertungen von `id` für ein Paar in einem Tanz mit ihren Vergleichswerten.
std::vector<AjsAbweichungswert> werteIn(const AjsTanzergebnis &te, int id, bool skating)
{
    std::vector<AjsAbweichungswert> l;
    for (const AjsKomponentenergebnis &k : te.komponenten) {
        const auto it = std::find(k.wertungsrichterIds.begin(), k.wertungsrichterIds.end(), id);
        if (it == k.wertungsrichterIds.end())
            continue;
        if (!skating && te.art == AjsTanzart::Gruppe && !l.empty()) { // derselbe Wert für die nächste Komponente
            ++l.front().gewicht;
            continue;
        }
        const std::size_t i = static_cast<std::size_t>(it - k.wertungsrichterIds.begin());
        AjsAbweichungswert w;
        w.wert = k.werte[i];
        w.gestrichen = k.gestrichen[i];
        if (skating) // AJS 24: eigene Werte, zusammen gelten sie für alle vier Komponenten
            w.gewicht = std::max(1, 4 / static_cast<int>(te.komponenten.size()));
        std::vector<int> andere = k.werte;
        andere.erase(andere.begin() + static_cast<std::ptrdiff_t>(i));
        w.vergleichbar = static_cast<int>(andere.size()) >= kAjsAbweichungMindestensAndere;
        if (w.vergleichbar)
            w.vergleich2 = median2(andere);
        l.push_back(w);
    }
    return l;
}

} // namespace

int ajsAbweichungsstufe(int h, const AjsAbweichungsschwellen &s)
{
    const int b = std::abs(h);
    return b >= s.stark ? 3 : b >= s.deutlich ? 2 : b >= s.leicht ? 1 : 0;
}

std::string ajsDifferenzText(int h)
{
    return (h > 0 ? "+" : h < 0 ? "−" : "") + ajsWertText(std::abs(h));
}

AjsAbweichungen ajsAbweichungen(const Veranstaltung &v, const Turnier &t, const AjsAbweichungsschwellen &schwellen)
{
    AjsAbweichungen e;
    std::vector<AjsAuswertung> auswertungen;
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri) {
        if (!istAjsRunde(t.runden[ri]))
            continue;
        AjsAuswertung a = werteAjsRunde(t, t.runden[ri]);
        if (a.auswertbar) {
            e.runden.push_back(static_cast<int>(ri));
            auswertungen.push_back(std::move(a));
        } else {
            e.offen.push_back(static_cast<int>(ri));
        }
    }
    if (e.runden.empty())
        return e;

    // Paare in Reihenfolge des Turniers; ohne Platz (Disqualifikation) am Ende.
    std::map<int, Platzbereich> plaetze;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen)
        plaetze[z.startnummer] = z.platz;
    std::vector<int> nummern;
    for (const AjsAuswertung &a : auswertungen)
        for (const AjsPaarergebnis &p : a.paare)
            if (std::find(nummern.begin(), nummern.end(), p.startnummer) == nummern.end() && !nieGestartet(t, p.startnummer))
                nummern.push_back(p.startnummer);
    std::sort(nummern.begin(), nummern.end(), [&](int x, int y) {
        const Platzbereich &a = plaetze[x], &b = plaetze[y];
        if (a.ohnePlatz() != b.ohnePlatz())
            return b.ohnePlatz();
        return a.von != b.von ? a.von < b.von : x < y;
    });

    std::set<int> ids;
    for (int ri : e.runden)
        for (const auto &g : t.runden[static_cast<std::size_t>(ri)].ajs.gruppen)
            for (int id : g)
                if (!ajsAusgefallen(t.runden[static_cast<std::size_t>(ri)].ajs, id))
                    ids.insert(id);

    for (int id : ids) {
        AjsAbweichungsrichter r;
        r.wertungsrichterId = id;
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            r.nation = w->verein.nation;
        const std::string land = nationsschluessel(r.nation);
        e.nationFehlt = e.nationFehlt || land.empty();
        for (int ri : e.runden) {
            const AjsRunde &a = t.runden[static_cast<std::size_t>(ri)].ajs;
            const int g = ajsAusgefallen(a, id) ? -1 : ajsGruppeVon(a, id);
            r.gruppen.push_back(g < 0 ? std::string() : a.regeln.gruppen[static_cast<std::size_t>(g)]);
        }

        // summen[Paar][Runde]
        std::vector<std::vector<Summe>> summen(nummern.size(), std::vector<Summe>(e.runden.size()));
        for (std::size_t pi = 0; pi < nummern.size(); ++pi) {
            AjsAbweichungspaar p;
            p.startnummer = nummern[pi];
            p.platz = plaetze[p.startnummer];
            if (const Starter *s = starterMitNummer(v, t, p.startnummer))
                p.nation = s->verein.nation;
            e.nationFehlt = e.nationFehlt || nationsschluessel(p.nation).empty();
            p.eigeneNation = !land.empty() && nationsschluessel(p.nation) == land;
            for (std::size_t k = 0; k < e.runden.size(); ++k)
                for (const AjsPaarergebnis &x : auswertungen[k].paare) {
                    if (x.startnummer != p.startnummer)
                        continue;
                    for (std::size_t ti = 0; ti < x.taenze.size(); ++ti) {
                        AjsAbweichungstanz tanz{e.runden[k], static_cast<int>(ti), werteIn(x.taenze[ti], id, ajsMitSkating(t.runden[static_cast<std::size_t>(e.runden[k])].ajs.regeln))};
                        for (const AjsAbweichungswert &w : tanz.werte) {
                            ++r.wertungen;
                            r.gestrichen += w.gestrichen;
                            if (w.vergleichbar)
                                summen[pi][k] += {static_cast<long long>(w.gewicht) * (2 * w.wert - w.vergleich2),
                                                  static_cast<long long>(w.gewicht) * w.wert,
                                                  static_cast<long long>(w.gewicht) * w.vergleich2, w.gewicht};
                        }
                        p.taenze.push_back(std::move(tanz));
                    }
                }
            r.paare.push_back(std::move(p));
        }

        // Niveau je Runde: Median der Paardifferenzen.
        std::vector<long long> niveau(e.runden.size(), 0);
        for (std::size_t k = 0; k < e.runden.size(); ++k) {
            std::vector<long long> d;
            for (const auto &s : summen)
                if (s[k].n > 0)
                    d.push_back(rundeHalbWeg(s[k].diff2 * kFein, 2 * s[k].n));
            if (static_cast<int>(d.size()) >= kAjsNiveauMindestensPaare)
                niveau[k] = rundeHalbWeg(median2(d), 2);
        }

        long long niveauSumme = 0, anzahl = 0, eigeneSumme = 0;
        for (std::size_t pi = 0; pi < nummern.size(); ++pi) {
            AjsAbweichungspaar &p = r.paare[pi];
            Summe s;
            long long abzug = 0;
            for (std::size_t k = 0; k < e.runden.size(); ++k) {
                s += summen[pi][k];
                abzug += niveau[k] * summen[pi][k].n;
            }
            niveauSumme += abzug;
            anzahl += s.n;
            if (s.n == 0)
                continue;
            p.vergleichbar = true;
            p.eigene = hundertstel(rundeHalbWeg(s.eigene * kFein, s.n));
            p.andere = hundertstel(rundeHalbWeg(s.andere2 * kFein, 2 * s.n));
            p.differenz = hundertstel(rundeHalbWeg(s.diff2 * kFein, 2 * s.n));
            const long long rest = rundeHalbWeg(s.diff2 * kFein - 2 * abzug, 2 * s.n);
            p.bereinigt = hundertstel(rest);
            p.stufe = ajsAbweichungsstufe(p.bereinigt, schwellen);
            r.auffaellig += p.stufe > 0;
            if (r.groesste < 0 || std::abs(p.bereinigt) > std::abs(r.paare[static_cast<std::size_t>(r.groesste)].bereinigt))
                r.groesste = static_cast<int>(pi);
            if (p.eigeneNation) {
                ++r.eigenePaare;
                eigeneSumme += rest;
            }
        }
        if (anzahl > 0)
            r.niveau = hundertstel(rundeHalbWeg(niveauSumme, anzahl));
        if (r.eigenePaare > 0)
            r.eigeneDifferenz = hundertstel(rundeHalbWeg(eigeneSumme, r.eigenePaare));
        e.richter.push_back(std::move(r));
    }
    auto kennung = [&](int id) {
        const Wertungsrichter *w = findeWertungsrichter(v, id);
        return w ? w->kennung : std::string();
    };
    std::stable_sort(e.richter.begin(), e.richter.end(), [&](const auto &x, const auto &y) {
        const std::string a = kennung(x.wertungsrichterId), b = kennung(y.wertungsrichterId);
        return a.size() != b.size() ? a.size() < b.size() : a < b; // "Z" vor "AA"
    });
    return e;
}

} // namespace tz
