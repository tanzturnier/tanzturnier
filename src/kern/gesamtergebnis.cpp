#include "gesamtergebnis.h"
#include "kern/satz.h"

#include "kern/fundstellen.h"
#include "kern/verfahren.h"

#include <algorithm>
#include <limits>
#include <map>
#include <set>

namespace tz {

std::string platzText(const Platzbereich &p)
{
    if (p.ohnePlatz())
        return {};
    if (!p.geteilt())
        return std::to_string(p.von) + ".";
    return std::to_string(p.von) + ".\u2013" + std::to_string(p.bis) + ".";
}

std::vector<Platzbereich> plaetzeAusEndrunde(const std::vector<double> &endplaetze, int ersterPlatz)
{
    const std::size_t n = endplaetze.size();
    std::vector<std::size_t> ordnung(n);
    for (std::size_t i = 0; i < n; ++i)
        ordnung[i] = i;
    std::stable_sort(ordnung.begin(), ordnung.end(),
                     [&](std::size_t a, std::size_t b) { return endplaetze[a] < endplaetze[b]; });
    std::vector<Platzbereich> bereiche(n);
    for (std::size_t i = 0; i < n;) {
        std::size_t j = i;
        while (j < n && endplaetze[ordnung[j]] == endplaetze[ordnung[i]])
            ++j;
        for (std::size_t k = i; k < j; ++k)
            bereiche[ordnung[k]] = {ersterPlatz + static_cast<int>(i),
                                    ersterPlatz + static_cast<int>(j) - 1};
        i = j;
    }
    return bereiche;
}

namespace {

bool enthalten(const std::vector<int> &v, int x)
{
    return std::find(v.begin(), v.end(), x) != v.end();
}

} // namespace

int hintersterSchluessel(Rangrichtung r)
{
    return r == Rangrichtung::HoeherBesser ? -1 : std::numeric_limits<int>::max(); // auch hinter 0 Kreuzen
}

bool schluesselBesser(int a, int b, Rangrichtung r)
{
    return r == Rangrichtung::HoeherBesser ? a > b : a < b;
}

Gesamtergebnis setzeGesamtergebnis(const std::vector<Rundenteilnahme> &runden,
                                   const std::vector<int> &disqualifiziert, bool endrundeOhneAufruecken, bool dqMitPlatz,
                                   bool letzterBleibtLeer, bool alteDqPlaetze)
{
    Gesamtergebnis g;
    if (runden.empty())
        return g;
    const std::set<int> dq(disqualifiziert.begin(), disqualifiziert.end());
    const int anzahl = static_cast<int>(runden.size());
    const auto bleibtFrei = [&](const Rundenteilnahme &r) {
        return endrundeOhneAufruecken && !dqMitPlatz && !letzterBleibtLeer && (r.endrunde || !alteDqPlaetze);
    };

    // 1. Je Runde: wer hier endet (ohne D), wer hier zuletzt getanzt hat und
    //    disqualifiziert ist, und wie viele Plätze die Runde belegt. Das hängt
    //    nicht davon ab, bei welchem Platz ihr Block beginnt.
    struct Block {
        std::vector<std::size_t> raus;   // in dieser Runde ausgeschieden bzw. platziert (ohne D)
        std::vector<std::size_t> dqHier; // in dieser Runde zuletzt getanzt, disqualifiziert
        int belegt = 0;                  // Zahl der Plätze, die die Runde vergibt
        int erster = 0;                  // erster Platz des Blocks (0 = noch offen)
        bool ohnePlatz = false;          // Platzvorgabe nicht auflösbar
    };
    std::vector<Block> bloecke(runden.size());
    for (int ri = 0; ri < anzahl; ++ri) {
        const Rundenteilnahme &r = runden[static_cast<std::size_t>(ri)];
        Block &b = bloecke[static_cast<std::size_t>(ri)];
        // Weitergekommen ist, wer in IRGENDEINER späteren Runde steht
        // (Hoffnungsrunden, gesetzte Paare in Folgerunden, Nachrücker). Wer in
        // eine parallele Platzierungsphase geht, bekommt dort seinen Platz.
        std::vector<int> spaeter;
        for (std::size_t j = static_cast<std::size_t>(ri) + 1; j < runden.size(); ++j)
            spaeter.insert(spaeter.end(), runden[j].startnummern.begin(), runden[j].startnummern.end());
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
            const int nr = r.startnummern[i];
            if (enthalten(spaeter, nr))
                continue;
            (dq.count(nr) ? b.dqHier : b.raus).push_back(i);
        }
        b.belegt = static_cast<int>(b.raus.size());
        if (dqMitPlatz || letzterBleibtLeer || bleibtFrei(r))
            b.belegt += static_cast<int>(b.dqHier.size()); // „bleibt Letzter“, C 19.1: Platz bleibt frei; WDSF: letzter Platz der Runde
    }

    // 2. Erster Platz je Block. Ohne Vorgabe: nach allen späteren Runden (bisher).
    std::vector<int> spaeterBelegt(runden.size() + 1, 0);
    for (int ri = anzahl - 1; ri >= 0; --ri)
        spaeterBelegt[static_cast<std::size_t>(ri)] = spaeterBelegt[static_cast<std::size_t>(ri) + 1]
                                                      + bloecke[static_cast<std::size_t>(ri)].belegt;
    std::vector<int> zustand(runden.size(), 0); // 0 offen, 1 in Arbeit, 2 fertig
    auto ersterPlatz = [&](auto &&selbst, int ri) -> int {
        Block &b = bloecke[static_cast<std::size_t>(ri)];
        int &z = zustand[static_cast<std::size_t>(ri)];
        if (z == 2)
            return b.erster;
        const Rundenteilnahme &r = runden[static_cast<std::size_t>(ri)];
        const int standard = 1 + spaeterBelegt[static_cast<std::size_t>(ri) + 1];
        if (z == 1) { // Kreis über anschliessendAn
            b.ohnePlatz = true;
            return standard;
        }
        z = 1;
        int erster = standard;
        if (r.plaetzeAb > 0) {
            erster = r.plaetzeAb;
        } else if (r.anschliessendAn >= 0) {
            const int k = r.anschliessendAn;
            if (k >= anzahl || k == ri) {
                b.ohnePlatz = true;
                g.hinweise.push_back(
                    satz("Runde %1: Plätze schließen an eine Runde an, deren Ergebnis fehlt; ohne Platz", ri + 1));
            } else {
                const int vorn = selbst(selbst, k);
                if (b.ohnePlatz || bloecke[static_cast<std::size_t>(k)].ohnePlatz) {
                    if (!b.ohnePlatz)
                        g.hinweise.push_back(satz("Runde %1: Plätze schließen an eine Runde ohne Platz an; ohne Platz", ri + 1));
                    else
                        g.hinweise.push_back(satz("Runde %1: Platzvorgabe im Kreis; ohne Platz", ri + 1));
                    b.ohnePlatz = true;
                } else {
                    erster = vorn + bloecke[static_cast<std::size_t>(k)].belegt;
                }
            }
        }
        b.erster = erster;
        z = 2;
        return erster;
    };
    std::vector<int> folge(runden.size());
    for (int ri = 0; ri < anzahl; ++ri) {
        ersterPlatz(ersterPlatz, ri);
        folge[static_cast<std::size_t>(ri)] = ri;
    }
    // Blöcke nach erstem Platz; gleich: spätere Runde zuerst (ohne Vorgaben
    // genau die bisherige Folge von der letzten Runde zur ersten).
    std::stable_sort(folge.begin(), folge.end(), [&](int a, int b) {
        const int ea = bloecke[static_cast<std::size_t>(a)].erster, eb = bloecke[static_cast<std::size_t>(b)].erster;
        return ea != eb ? ea < eb : a > b;
    });

    // 3. Zeilen je Block.
    for (int ri : folge) {
        const Rundenteilnahme &r = runden[static_cast<std::size_t>(ri)];
        Block &b = bloecke[static_cast<std::size_t>(ri)];
        const bool platzBleibtFrei = bleibtFrei(r);
        std::vector<std::size_t> &raus = b.raus;
        std::vector<std::size_t> &dqHier = b.dqHier;
        const std::size_t zeilenVorher = g.zeilen.size();
        int naechsterPlatz = b.erster;
        std::map<int, int> freierPlatz; // je Disqualifiziertem, unter Gleichstehenden der letzte ihrer Plätze
        const std::vector<int> &schluessel = r.rangschluessel.empty() ? r.kreuze : r.rangschluessel;

        if (r.endrunde) {
            // Paare ohne Endplatz (Eingabe fehlt) bekommen keinen Platz und stehen hinten.
            std::vector<std::size_t> gueltig, fehlend;
            std::vector<std::size_t> mitDq = raus;
            if (platzBleibtFrei) // „bleibt Letzter“: D-Paare zählen bei der Platzvergabe mit
                mitDq.insert(mitDq.end(), dqHier.begin(), dqHier.end());
            for (std::size_t i : mitDq) {
                const double w = i < r.endplaetze.size() ? r.endplaetze[i] : 0;
                if (w > 0) {
                    gueltig.push_back(i);
                } else {
                    fehlend.push_back(i);
                    g.hinweise.push_back(satz("Endrunde: kein Endplatz für Startnummer %1", r.startnummern[i]));
                }
            }
            std::vector<double> werte;
            for (std::size_t i : gueltig)
                werte.push_back(r.endplaetze[i]);
            // Ohne disqualifizierte Paare neu durchzählen (C 19.1, Annahme: aufrücken).
            auto bereiche = plaetzeAusEndrunde(werte, naechsterPlatz);
            for (std::size_t k = 0; k < gueltig.size(); ++k)
                if (dq.count(r.startnummern[gueltig[k]]))
                    freierPlatz[r.startnummern[gueltig[k]]] = bereiche[k].bis;
            // Bleibt der Platz eines Disqualifizierten frei, ist es unter Gleichstehenden der letzte ihrer Plätze,
            // wie in den Kreuzrunden: Die übrigen teilen nur noch die Plätze davor.
            for (std::size_t k = 0; k < gueltig.size() && !alteDqPlaetze; ++k)
                bereiche[k].bis -= static_cast<int>(std::count_if(gueltig.begin(), gueltig.end(), [&](std::size_t i) {
                    return r.endplaetze[i] == werte[k] && dq.count(r.startnummern[i]) > 0;
                }));
            std::vector<std::size_t> reihenfolge(gueltig.size());
            for (std::size_t k = 0; k < gueltig.size(); ++k)
                reihenfolge[k] = k;
            std::stable_sort(reihenfolge.begin(), reihenfolge.end(), [&](std::size_t a, std::size_t c) {
                if (werte[a] != werte[c])
                    return werte[a] < werte[c];
                return r.startnummern[gueltig[a]] < r.startnummern[gueltig[c]];
            });
            for (std::size_t k : reihenfolge) {
                if (dq.count(r.startnummern[gueltig[k]]))
                    continue; // steht unten mit Status D
                Ergebniszeile z;
                z.startnummer = r.startnummern[gueltig[k]];
                z.platz = bereiche[k];
                z.letzteRunde = ri;
                z.endplatz = werte[k];
                g.zeilen.push_back(z);
            }
            for (std::size_t i : fehlend) {
                Ergebniszeile z;
                z.startnummer = r.startnummern[i];
                z.letzteRunde = ri;
                g.zeilen.push_back(z);
            }
        } else {
            const int hinten = r.richtung == Rangrichtung::HoeherBesser ? 0 : hintersterSchluessel(r.richtung); // fehlender Wert: 0 Kreuze
            auto schluesselVon = [&](std::size_t i) { return i < schluessel.size() ? schluessel[i] : hinten; };
            auto feinVon = [&](std::size_t i) { return i < r.feinrang.size() ? r.feinrang[i] : 0; };
            // C 19.1: Der Platz eines Disqualifizierten bleibt frei, die dahinter behalten ihren. Unter
            // Gleichstehenden ist es der letzte ihrer Plätze.
            std::vector<std::size_t> alle = raus;
            if (platzBleibtFrei)
                alle.insert(alle.end(), dqHier.begin(), dqHier.end());
            const auto istDq = [&](std::size_t i) { return dq.count(r.startnummern[i]) > 0; };
            std::stable_sort(alle.begin(), alle.end(), [&](std::size_t a, std::size_t c) {
                if (schluesselVon(a) != schluesselVon(c))
                    return schluesselBesser(schluesselVon(a), schluesselVon(c), r.richtung);
                if (feinVon(a) != feinVon(c))
                    return feinVon(a) < feinVon(c);
                if (istDq(a) != istDq(c))
                    return istDq(c);
                return r.startnummern[a] < r.startnummern[c];
            });
            for (std::size_t i = 0; i < alle.size();) {
                std::size_t j = i;
                while (j < alle.size() && schluesselVon(alle[j]) == schluesselVon(alle[i]) && feinVon(alle[j]) == feinVon(alle[i])
                       && istDq(alle[j]) == istDq(alle[i]))
                    ++j;
                for (std::size_t k = i; k < j && istDq(alle[i]); ++k)
                    freierPlatz[r.startnummern[alle[k]]] = naechsterPlatz + static_cast<int>(j) - 1;
                for (std::size_t k = i; k < j && !istDq(alle[i]); ++k) { // Disqualifizierte stehen unten mit Status D
                    Ergebniszeile z;
                    z.startnummer = r.startnummern[alle[k]];
                    z.platz = {naechsterPlatz + static_cast<int>(i), naechsterPlatz + static_cast<int>(j) - 1};
                    z.letzteRunde = ri;
                    z.kreuze = r.richtung == Rangrichtung::HoeherBesser ? std::max(0, schluesselVon(alle[k])) : schluesselVon(alle[k]);
                    z.richtung = r.richtung;
                    g.zeilen.push_back(z);
                }
                i = j;
            }
        }
        naechsterPlatz += static_cast<int>(raus.size());
        if (platzBleibtFrei)
            naechsterPlatz += static_cast<int>(dqHier.size());

        // C 19.1: ans Ende der zuletzt getanzten Runde, ohne Platz, Status D.
        // WDSF (dqMitPlatz): letzter Platz der Runde, geteilt, auch in der Endrunde und
        // auch bei einer Disqualifikation nach dem letzten Tanz; die anderen rücken auf.
        std::sort(dqHier.begin(), dqHier.end(),
                  [&](std::size_t a, std::size_t c) { return r.startnummern[a] < r.startnummern[c]; });
        Platzbereich dqPlatz{naechsterPlatz, naechsterPlatz + static_cast<int>(dqHier.size()) - 1};
        // Wer vor der Runde zurückzog, hat ebenfalls ihren letzten Platz (HB 1.22): Beide teilen ihn wie in der
        // Rundenwertung, mehrere Letzte sind zulässig (HB 1.11). Annahme OP-5.
        if (dqMitPlatz && !dqHier.empty()) {
            const auto zurueck = [&](int nr) { return enthalten(r.letzte, nr); };
            dqPlatz.von -= static_cast<int>(std::count_if(raus.begin(), raus.end(), [&](std::size_t i) { return zurueck(r.startnummern[i]); }));
            for (std::size_t k = zeilenVorher; k < g.zeilen.size(); ++k)
                if (zurueck(g.zeilen[k].startnummer) && !g.zeilen[k].platz.ohnePlatz())
                    g.zeilen[k].platz = dqPlatz;
        }
        for (std::size_t i : dqHier) {
            Ergebniszeile z;
            z.startnummer = r.startnummern[i];
            z.letzteRunde = ri;
            z.status = Ergebnisstatus::Disqualifiziert;
            if (dqMitPlatz)
                z.platz = dqPlatz;
            else if (platzBleibtFrei && !alteDqPlaetze) { // ohne Endplatz: hinter allen der Runde
                const auto frei = freierPlatz.find(z.startnummer);
                z.freierPlatz = frei == freierPlatz.end() ? naechsterPlatz - 1 : frei->second;
            }
            if (!r.endrunde && i < schluessel.size()) {
                z.kreuze = r.richtung == Rangrichtung::HoeherBesser ? std::max(0, schluessel[i]) : schluessel[i];
                z.richtung = r.richtung;
            }
            g.zeilen.push_back(z);
        }
        if (b.ohnePlatz)
            for (std::size_t k = zeilenVorher; k < g.zeilen.size(); ++k)
                g.zeilen[k].platz = {}, g.zeilen[k].freierPlatz = 0;
    }

    zaehleGeschlagene(g);

    // Paare, die in einer späteren Runde stehen, aber in der Runde fehlen, aus
    // der ihr Feld kommt (bisher: Runde davor), sind entweder gesetzt
    // (F I 4.2.4/4.4.4, Sternchen) oder ein Eingabefehler.
    for (std::size_t ri = 1; ri < runden.size(); ++ri) {
        const int quelle = runden[ri].feldAus >= 0 && runden[ri].feldAus < static_cast<int>(ri)
                               ? runden[ri].feldAus
                               : static_cast<int>(ri) - 1;
        for (int nr : runden[ri].startnummern)
            if (!enthalten(runden[static_cast<std::size_t>(quelle)].startnummern, nr)
                && !enthalten(runden[static_cast<std::size_t>(quelle)].direktWeiter, nr))
                g.hinweise.push_back(
                    satz("Startnummer %1 steht in Runde %2, aber nicht in der Runde davor (gesetzt?)", nr, ri + 1));
    }
    return g;
}

void zaehleGeschlagene(Gesamtergebnis &g)
{
    // C 16.2.2: Zahl der geschlagenen Teilnehmenden je platziertem Paar.
    for (Ergebniszeile &z : g.zeilen) {
        z.geschlagen = -1;
        if (z.status != Ergebnisstatus::Platziert || z.platz.ohnePlatz())
            continue;
        z.geschlagen = static_cast<int>(std::count_if(g.zeilen.begin(), g.zeilen.end(), [&](const Ergebniszeile &x) {
            return x.status == Ergebnisstatus::Platziert && !x.platz.ohnePlatz() && x.platz.von > z.platz.bis;
        }));
    }
}

Stichrundenbedarf pruefeStichrunde(const Gesamtergebnis &ergebnis, int m)
{
    Stichrundenbedarf b;
    if (m <= 0)
        return b;
    for (const auto &z : ergebnis.zeilen) {
        if (z.status != Ergebnisstatus::Platziert || !z.platz.geteilt())
            continue;
        if (z.platz.von <= m && z.platz.bis > m) {
            b.umstritten = z.platz;
            break;
        }
    }
    if (b.umstritten.ohnePlatz())
        return b;
    for (const auto &z : ergebnis.zeilen)
        if (z.status == Ergebnisstatus::Platziert && z.platz == b.umstritten) {
            b.startnummern.push_back(z.startnummer);
            if (z.kreuze < 0)
                b.gleichstandInEndrunde = true;
        }
    b.freiePlaetze = m - b.umstritten.von + 1;
    // 6.5.6.1 verlangt die Stichrunde nur für Gleichstand in Vor- und
    // Zwischenrunden; in der Endrunde gilt 6.8.4 (geteilt).
    b.noetig = !b.gleichstandInEndrunde;
    return b;
}

void verteileBerechtigung(Stichrundenergebnis &s, const std::vector<int> &startnummern, int freiePlaetze)
{
    s.berechtigt.clear();
    s.nichtBerechtigt.clear();
    s.weiterGeteilt.clear();
    std::vector<double> plaetze;
    for (const auto &p : s.auswertung.plaetze)
        plaetze.push_back(p.platz);
    s.rang = plaetzeAusEndrunde(plaetze);
    for (std::size_t i = 0; i < startnummern.size() && i < s.rang.size(); ++i) {
        const Platzbereich &r = s.rang[i];
        if (r.bis <= freiePlaetze)
            s.berechtigt.push_back(startnummern[i]);
        else if (r.von > freiePlaetze)
            s.nichtBerechtigt.push_back(startnummern[i]);
        else
            s.weiterGeteilt.push_back(startnummern[i]); // 6.5.6.3
    }
}

Stichrundenergebnis werteStichrunde(const std::vector<TanzWertungen> &wertungen,
                                    const std::vector<int> &startnummern, int freiePlaetze,
                                    int turniertaenze, const Regelwerk &regeln)
{
    Stichrundenergebnis s;
    if (static_cast<int>(wertungen.size()) != turniertaenze)
        s.hinweise.push_back(satz("Stichrunde mit %1 statt %2 Tänzen; %3 verlangt alle Turniertänze", wertungen.size(),
                                  turniertaenze, tsoFundstelle(regeln, Fundstelle::StichrundeAlleTaenze)));
    for (const auto &h : pruefeEndrunde(wertungen))
        s.hinweise.push_back(h);
    // Plätze wie in der Endrunde, gerechnet mit skating@1 (kern/verfahren.h).
    s.auswertung = findeAuswertung(kSkating)->werteTabelle(wertungen);
    verteileBerechtigung(s, startnummern, freiePlaetze);
    if (!s.weiterGeteilt.empty())
        s.hinweise.push_back(
            satz("Auch nach Skating über den letzten berechtigenden Platz geteilt (%1); wer berechtigt ist, regelt die TSO nicht",
                 fundstelle(regeln, Fundstelle::StichrundeGeteilt)));
    return s;
}

} // namespace tz
