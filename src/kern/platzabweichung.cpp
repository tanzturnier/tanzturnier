#include "kern/platzabweichung.h"

#include "abweichungshilfen.h"

#include "kern/ajsabweichung.h"
#include "kern/auswertung.h"
#include "kern/formation.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"

#include <map>

namespace tz {

using namespace abweichung;

namespace {

class Platzvergleich
{
public:
    Platzvergleich(const Veranstaltung &v, const Turnier &t, const Platzabweichungsschwellen &schwellen) : m_v(v), m_t(t), m_schwellen(schwellen) {}

    Platzabweichungen rechne()
    {
        m_e.nachLtv = verbandDesTurniers(m_t) == Verband::DTV;
        sammleRunden();
        if (m_e.runden.empty())
            return std::move(m_e);
        sammleBeteiligte();
        for (int id : m_ids)
            m_e.richter.push_back(vergleicheRichter(id));
        return std::move(m_e);
    }

private:
    // Wertungen eines Paares durch einen Wertungsrichter: eigene Plätze und Mediane der anderen.
    struct Summe {
        long long eigene = 0, andere2 = 0, n = 0;
    };

    const Runde &runde(std::size_t k) const { return m_t.runden[static_cast<std::size_t>(m_e.runden[k])]; }
    const std::string &herkunft(const Verein &x) const { return m_e.nachLtv ? x.ltv : x.nation; }

    void sammleRunden()
    {
        for (std::size_t ri = 0; ri < m_t.runden.size(); ++ri) {
            const Runde &r = m_t.runden[ri];
            if (!istPlatzierungsrunde(r) || erfassungsart(r) != Erfassungsart::Plaetze)
                continue;
            const Endrundenauswertung a = werteEndrundeImTurnier(m_t, r);
            if (a.auswertbar) {
                m_e.runden.push_back(static_cast<int>(ri));
                m_wertungen.push_back(a.wertungen);
            } else {
                m_e.offen.push_back(static_cast<int>(ri));
            }
        }
    }

    void sammleBeteiligte()
    {
        for (const Ergebniszeile &z : gesamtergebnisImTurnier(m_t, regelnDesTurniers(m_v, m_t)).zeilen)
            m_plaetze[z.startnummer] = z.platz;
        const auto merke = [](std::vector<int> &l, int x) {
            if (std::find(l.begin(), l.end(), x) == l.end())
                l.push_back(x);
        };
        for (std::size_t k = 0; k < m_e.runden.size(); ++k) {
            for (int nr : runde(k).startnummern)
                if (!nieGestartet(m_t, nr))
                    merke(m_nummern, nr);
            for (int id : effektiveWertungsrichter(m_t, runde(k)))
                merke(m_ids, id);
        }
        std::sort(m_nummern.begin(), m_nummern.end(), [&](int x, int y) {
            const Platzbereich a = m_plaetze[x], b = m_plaetze[y];
            if (a.ohnePlatz() != b.ohnePlatz())
                return b.ohnePlatz();
            return a.von != b.von ? a.von < b.von : x < y;
        });
    }

    Platzabweichungsrichter vergleicheRichter(int id)
    {
        Platzabweichungsrichter richter;
        richter.wertungsrichterId = id;
        if (const Wertungsrichter *w = findeWertungsrichter(m_v, id))
            richter.herkunft = herkunft(w->verein);
        const std::string land = nationsschluessel(richter.herkunft);
        m_e.herkunftFehlt = m_e.herkunftFehlt || land.empty();
        long long eigeneSumme = 0;
        for (int nr : m_nummern) {
            Platzabweichungspaar p = vergleichePaar(nr, id, land);
            richter.auffaellig += p.stufe > 0;
            if (p.vergleichbar && p.eigeneHerkunft) {
                ++richter.eigenePaare;
                eigeneSumme += p.differenz;
            }
            if (p.vergleichbar
                && (richter.groesste < 0
                    || std::abs(p.differenz) > std::abs(richter.paare[static_cast<std::size_t>(richter.groesste)].differenz)))
                richter.groesste = static_cast<int>(richter.paare.size());
            richter.paare.push_back(std::move(p));
        }
        if (richter.eigenePaare > 0)
            richter.eigeneDifferenz = static_cast<int>(rundeHalbWeg(eigeneSumme, richter.eigenePaare));
        return richter;
    }

    Platzabweichungspaar vergleichePaar(int nr, int id, const std::string &land)
    {
        Platzabweichungspaar p;
        p.startnummer = nr;
        p.platz = m_plaetze[nr];
        if (const Starter *s = starterMitNummer(m_v, m_t, nr))
            p.herkunft = herkunft(s->verein);
        m_e.herkunftFehlt = m_e.herkunftFehlt || nationsschluessel(p.herkunft).empty();
        p.eigeneHerkunft = !land.empty() && nationsschluessel(p.herkunft) == land;
        Summe s;
        for (std::size_t k = 0; k < m_e.runden.size(); ++k)
            vergleicheRunde(p, s, k, id);
        if (s.n == 0)
            return p;
        p.vergleichbar = true;
        p.eigene = static_cast<int>(rundeHalbWeg(100 * s.eigene, s.n));
        p.andere = static_cast<int>(rundeHalbWeg(50 * s.andere2, s.n));
        p.differenz = static_cast<int>(rundeHalbWeg(50 * s.andere2 - 100 * s.eigene, s.n));
        p.stufe = ajsAbweichungsstufe(p.differenz, {m_schwellen.leicht, m_schwellen.deutlich, m_schwellen.stark});
        return p;
    }

    void vergleicheRunde(Platzabweichungspaar &p, Summe &summe, std::size_t k, int id) const
    {
        const Runde &r = runde(k);
        const auto si = std::find(r.startnummern.begin(), r.startnummern.end(), p.startnummer) - r.startnummern.begin();
        const auto &gericht = effektiveWertungsrichter(m_t, r);
        const auto wi = std::find(gericht.begin(), gericht.end(), id) - gericht.begin();
        if (si == static_cast<std::ptrdiff_t>(r.startnummern.size()) || wi == static_cast<std::ptrdiff_t>(gericht.size()))
            return;
        for (std::size_t ti = 0; ti < m_wertungen[k].size(); ++ti) {
            Platzabweichungswert w;
            w.runde = m_e.runden[k];
            w.tanz = static_cast<int>(ti);
            if (!feldDurchAusfall(r, w.tanz, static_cast<int>(si)))
                vergleicheFeld(w, r, m_wertungen[k][ti][static_cast<std::size_t>(si)], static_cast<int>(si), static_cast<int>(wi));
            if (w.vergleichbar) {
                summe.eigene += w.platz;
                summe.andere2 += w.vergleich2;
                ++summe.n;
            }
            p.werte.push_back(w);
        }
    }

    // `zeile`: Plätze aller Wertungsrichter für das Paar in diesem Tanz, `wi` der verglichene.
    void vergleicheFeld(Platzabweichungswert &w, const Runde &r, const std::vector<int> &zeile, int si, int wi) const
    {
        const auto &gericht = effektiveWertungsrichter(m_t, r);
        const Wrgruppe *gruppe = wrGruppe(r, gericht[static_cast<std::size_t>(wi)]);
        w.platz = zeile[static_cast<std::size_t>(wi)];
        w.lift = feldIstLift(m_t, r, w.tanz, si, wi);
        std::vector<int> andere;
        for (std::size_t x = 0; x < zeile.size() && x < gericht.size(); ++x)
            if (static_cast<int>(x) != wi && !feldIstLift(m_t, r, w.tanz, si, static_cast<int>(x))
                && (!gruppe || wrGruppe(r, gericht[x]) == gruppe))
                andere.push_back(zeile[x]);
        w.vergleichbar = !w.lift && static_cast<int>(andere.size()) >= kAjsAbweichungMindestensAndere;
        if (w.vergleichbar)
            w.vergleich2 = median2(andere);
    }

    const Veranstaltung &m_v;
    const Turnier &m_t;
    const Platzabweichungsschwellen &m_schwellen;
    Platzabweichungen m_e;
    std::vector<std::vector<TanzWertungen>> m_wertungen; // je Runde aus `runden`
    std::map<int, Platzbereich> m_plaetze;
    std::vector<int> m_nummern, m_ids;
};

} // namespace

Platzabweichungen platzabweichungen(const Veranstaltung &v, const Turnier &t, const Platzabweichungsschwellen &schwellen)
{
    return Platzvergleich(v, t, schwellen).rechne();
}

} // namespace tz
