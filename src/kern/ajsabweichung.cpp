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

namespace {

class Ajsvergleich
{
public:
    Ajsvergleich(const Veranstaltung &v, const Turnier &t, const AjsAbweichungsschwellen &schwellen) : m_v(v), m_t(t), m_schwellen(schwellen) {}

    AjsAbweichungen rechne()
    {
        sammleRunden();
        if (m_e.runden.empty())
            return std::move(m_e);
        sammlePaare();
        for (int id : wertungsrichter())
            m_e.richter.push_back(vergleicheRichter(id));
        sortiereNachKennung();
        return std::move(m_e);
    }

private:
    using Summen = std::vector<std::vector<Summe>>; // [Paar][Runde]

    const AjsRunde &ajs(int ri) const { return m_t.runden[static_cast<std::size_t>(ri)].ajs; }

    void sammleRunden()
    {
        for (std::size_t ri = 0; ri < m_t.runden.size(); ++ri) {
            if (!istAjsRunde(m_t.runden[ri]))
                continue;
            AjsAuswertung a = werteAjsRunde(m_t, m_t.runden[ri]);
            if (a.auswertbar) {
                m_e.runden.push_back(static_cast<int>(ri));
                m_auswertungen.push_back(std::move(a));
            } else {
                m_e.offen.push_back(static_cast<int>(ri));
            }
        }
    }

    // Paare in Reihenfolge des Turniers; ohne Platz (Disqualifikation) am Ende.
    void sammlePaare()
    {
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(m_t, regelnDesTurniers(m_v, m_t)).zeilen)
            m_plaetze[z.startnummer] = z.platz;
        for (const AjsAuswertung &a : m_auswertungen)
            for (const AjsPaarergebnis &p : a.paare)
                if (std::find(m_nummern.begin(), m_nummern.end(), p.startnummer) == m_nummern.end() && !nieGestartet(m_t, p.startnummer))
                    m_nummern.push_back(p.startnummer);
        std::sort(m_nummern.begin(), m_nummern.end(), [&](int x, int y) {
            const Platzbereich &a = m_plaetze[x], &b = m_plaetze[y];
            if (a.ohnePlatz() != b.ohnePlatz())
                return b.ohnePlatz();
            return a.von != b.von ? a.von < b.von : x < y;
        });
    }

    std::set<int> wertungsrichter() const
    {
        std::set<int> ids;
        for (int ri : m_e.runden)
            for (const auto &g : ajs(ri).gruppen)
                for (int id : g)
                    if (!ajsAusgefallen(ajs(ri), id))
                        ids.insert(id);
        return ids;
    }

    AjsAbweichungsrichter vergleicheRichter(int id)
    {
        AjsAbweichungsrichter r;
        r.wertungsrichterId = id;
        if (const Wertungsrichter *w = findeWertungsrichter(m_v, id))
            r.nation = w->verein.nation;
        const std::string land = nationsschluessel(r.nation);
        m_e.nationFehlt = m_e.nationFehlt || land.empty();
        for (int ri : m_e.runden) {
            const int g = ajsAusgefallen(ajs(ri), id) ? -1 : ajsGruppeVon(ajs(ri), id);
            r.gruppen.push_back(g < 0 ? std::string() : ajs(ri).regeln.gruppen[static_cast<std::size_t>(g)]);
        }
        Summen summen(m_nummern.size(), std::vector<Summe>(m_e.runden.size()));
        for (std::size_t pi = 0; pi < m_nummern.size(); ++pi) {
            AjsAbweichungspaar p;
            p.startnummer = m_nummern[pi];
            p.platz = m_plaetze[p.startnummer];
            if (const Starter *s = starterMitNummer(m_v, m_t, p.startnummer))
                p.nation = s->verein.nation;
            m_e.nationFehlt = m_e.nationFehlt || nationsschluessel(p.nation).empty();
            p.eigeneNation = !land.empty() && nationsschluessel(p.nation) == land;
            for (std::size_t k = 0; k < m_e.runden.size(); ++k)
                sammleWerte(r, p, summen[pi][k], k);
            r.paare.push_back(std::move(p));
        }
        bereinige(r, summen);
        return r;
    }

    void sammleWerte(AjsAbweichungsrichter &r, AjsAbweichungspaar &p, Summe &summe, std::size_t k) const
    {
        const bool skating = ajsMitSkating(ajs(m_e.runden[k]).regeln);
        for (const AjsPaarergebnis &x : m_auswertungen[k].paare) {
            if (x.startnummer != p.startnummer)
                continue;
            for (std::size_t ti = 0; ti < x.taenze.size(); ++ti) {
                AjsAbweichungstanz tanz{m_e.runden[k], static_cast<int>(ti), werteIn(x.taenze[ti], r.wertungsrichterId, skating)};
                for (const AjsAbweichungswert &w : tanz.werte) {
                    ++r.wertungen;
                    r.gestrichen += w.gestrichen;
                    if (w.vergleichbar)
                        summe += {static_cast<long long>(w.gewicht) * (2 * w.wert - w.vergleich2),
                                  static_cast<long long>(w.gewicht) * w.wert,
                                  static_cast<long long>(w.gewicht) * w.vergleich2, w.gewicht};
                }
                p.taenze.push_back(std::move(tanz));
            }
        }
    }

    // Niveau je Runde: Median der Paardifferenzen.
    std::vector<long long> niveauJeRunde(const Summen &summen) const
    {
        std::vector<long long> niveau(m_e.runden.size(), 0);
        for (std::size_t k = 0; k < niveau.size(); ++k) {
            std::vector<long long> d;
            for (const auto &s : summen)
                if (s[k].n > 0)
                    d.push_back(rundeHalbWeg(s[k].diff2 * kFein, 2 * s[k].n));
            if (static_cast<int>(d.size()) >= kAjsNiveauMindestensPaare)
                niveau[k] = rundeHalbWeg(median2(d), 2);
        }
        return niveau;
    }

    void bereinige(AjsAbweichungsrichter &r, const Summen &summen) const
    {
        const std::vector<long long> niveau = niveauJeRunde(summen);
        long long niveauSumme = 0, anzahl = 0, eigeneSumme = 0;
        for (std::size_t pi = 0; pi < m_nummern.size(); ++pi) {
            AjsAbweichungspaar &p = r.paare[pi];
            Summe s;
            long long abzug = 0;
            for (std::size_t k = 0; k < niveau.size(); ++k) {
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
            p.stufe = ajsAbweichungsstufe(p.bereinigt, m_schwellen);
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
    }

    void sortiereNachKennung()
    {
        const auto kennung = [&](int id) {
            const Wertungsrichter *w = findeWertungsrichter(m_v, id);
            return w ? w->kennung : std::string();
        };
        std::stable_sort(m_e.richter.begin(), m_e.richter.end(), [&](const auto &x, const auto &y) {
            const std::string a = kennung(x.wertungsrichterId), b = kennung(y.wertungsrichterId);
            return a.size() != b.size() ? a.size() < b.size() : a < b; // "Z" vor "AA"
        });
    }

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const AjsAbweichungsschwellen &m_schwellen;
    AjsAbweichungen m_e;
    std::vector<AjsAuswertung> m_auswertungen; // je Runde aus `runden`
    std::map<int, Platzbereich> m_plaetze;
    std::vector<int> m_nummern;
};

} // namespace

AjsAbweichungen ajsAbweichungen(const Veranstaltung &v, const Turnier &t, const AjsAbweichungsschwellen &schwellen)
{
    return Ajsvergleich(v, t, schwellen).rechne();
}

} // namespace tz
