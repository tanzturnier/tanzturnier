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

Platzabweichungen platzabweichungen(const Veranstaltung &v, const Turnier &t, const Platzabweichungsschwellen &schwellen)
{
    Platzabweichungen e;
    e.nachLtv = verbandDesTurniers(t) == Verband::DTV;
    std::vector<std::vector<TanzWertungen>> wertungen; // je Runde aus `runden`
    for (std::size_t ri = 0; ri < t.runden.size(); ++ri) {
        const Runde &r = t.runden[ri];
        if (!istPlatzierungsrunde(r) || erfassungsart(r) != Erfassungsart::Plaetze)
            continue;
        const Endrundenauswertung a = werteEndrundeImTurnier(t, r);
        if (a.auswertbar) {
            e.runden.push_back(static_cast<int>(ri));
            wertungen.push_back(a.wertungen);
        } else {
            e.offen.push_back(static_cast<int>(ri));
        }
    }
    if (e.runden.empty())
        return e;

    std::map<int, Platzbereich> plaetze;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v, t)).zeilen)
        plaetze[z.startnummer] = z.platz;
    std::vector<int> nummern, ids;
    auto merke = [](std::vector<int> &l, int x) {
        if (std::find(l.begin(), l.end(), x) == l.end())
            l.push_back(x);
    };
    for (int ri : e.runden) {
        const Runde &r = t.runden[static_cast<std::size_t>(ri)];
        for (int nr : r.startnummern)
            if (!nieGestartet(t, nr))
                merke(nummern, nr);
        for (int id : effektiveWertungsrichter(t, r))
            merke(ids, id);
    }
    std::sort(nummern.begin(), nummern.end(), [&](int x, int y) {
        const Platzbereich a = plaetze[x], b = plaetze[y];
        if (a.ohnePlatz() != b.ohnePlatz())
            return b.ohnePlatz();
        return a.von != b.von ? a.von < b.von : x < y;
    });

    for (int id : ids) {
        Platzabweichungsrichter richter;
        richter.wertungsrichterId = id;
        if (const Wertungsrichter *w = findeWertungsrichter(v, id))
            richter.herkunft = e.nachLtv ? w->verein.ltv : w->verein.nation;
        const std::string land = nationsschluessel(richter.herkunft);
        e.herkunftFehlt = e.herkunftFehlt || land.empty();
        long long eigeneSumme = 0;
        for (int nr : nummern) {
            Platzabweichungspaar p;
            p.startnummer = nr;
            p.platz = plaetze[nr];
            if (const Starter *s = starterMitNummer(v, t, nr))
                p.herkunft = e.nachLtv ? s->verein.ltv : s->verein.nation;
            e.herkunftFehlt = e.herkunftFehlt || nationsschluessel(p.herkunft).empty();
            p.eigeneHerkunft = !land.empty() && nationsschluessel(p.herkunft) == land;
            long long eigene = 0, andere2 = 0, n = 0;
            for (std::size_t k = 0; k < e.runden.size(); ++k) {
                const Runde &r = t.runden[static_cast<std::size_t>(e.runden[k])];
                const auto si = std::find(r.startnummern.begin(), r.startnummern.end(), nr) - r.startnummern.begin();
                const auto &gericht = effektiveWertungsrichter(t, r);
                const auto wi = std::find(gericht.begin(), gericht.end(), id) - gericht.begin();
                if (si == static_cast<std::ptrdiff_t>(r.startnummern.size()) || wi == static_cast<std::ptrdiff_t>(gericht.size()))
                    continue;
                const Wrgruppe *gruppe = wrGruppe(r, id);
                for (std::size_t ti = 0; ti < wertungen[k].size(); ++ti) {
                    const int tanz = static_cast<int>(ti), s = static_cast<int>(si);
                    Platzabweichungswert w;
                    w.runde = e.runden[k];
                    w.tanz = tanz;
                    if (!feldDurchAusfall(r, tanz, s)) {
                        const auto &zeile = wertungen[k][ti][static_cast<std::size_t>(si)];
                        w.platz = zeile[static_cast<std::size_t>(wi)];
                        w.lift = feldIstLift(t, r, tanz, s, static_cast<int>(wi));
                        std::vector<int> andere;
                        for (std::size_t x = 0; x < zeile.size() && x < gericht.size(); ++x)
                            if (static_cast<std::ptrdiff_t>(x) != wi && !feldIstLift(t, r, tanz, s, static_cast<int>(x))
                                && (!gruppe || wrGruppe(r, gericht[x]) == gruppe))
                                andere.push_back(zeile[x]);
                        w.vergleichbar = !w.lift && static_cast<int>(andere.size()) >= kAjsAbweichungMindestensAndere;
                        if (w.vergleichbar) {
                            w.vergleich2 = median2(andere);
                            eigene += w.platz;
                            andere2 += w.vergleich2;
                            ++n;
                        }
                    }
                    p.werte.push_back(w);
                }
            }
            if (n > 0) {
                p.vergleichbar = true;
                p.eigene = static_cast<int>(rundeHalbWeg(100 * eigene, n));
                p.andere = static_cast<int>(rundeHalbWeg(50 * andere2, n));
                p.differenz = static_cast<int>(rundeHalbWeg(50 * andere2 - 100 * eigene, n));
                p.stufe = ajsAbweichungsstufe(p.differenz, {schwellen.leicht, schwellen.deutlich, schwellen.stark});
                richter.auffaellig += p.stufe > 0;
                if (p.eigeneHerkunft) {
                    ++richter.eigenePaare;
                    eigeneSumme += p.differenz;
                }
                if (richter.groesste < 0
                    || std::abs(p.differenz) > std::abs(richter.paare[static_cast<std::size_t>(richter.groesste)].differenz))
                    richter.groesste = static_cast<int>(richter.paare.size());
            }
            richter.paare.push_back(std::move(p));
        }
        if (richter.eigenePaare > 0)
            richter.eigeneDifferenz = static_cast<int>(rundeHalbWeg(eigeneSumme, richter.eigenePaare));
        e.richter.push_back(std::move(richter));
    }
    return e;
}

} // namespace tz
