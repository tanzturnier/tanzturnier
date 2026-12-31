// Regel-Engine-Entwurf Schritt 3 (2026-12-21; arc42 ADR-21): Rangschlüssel mit
// Richtung, Gesamtergebnis entlang von Phasen mit Platzbereich, Phase der
// Runde (kern/verfahren.h).
//
// - Gleichheit mit dem alten Weg (Entwurf 5.2): Kopien des Stands vor Schritt 3
//   (setzeGesamtergebnis, nummernSpaetererRunden, ausgeschiedenePaare,
//   gesamtergebnisOhneStichrunden, Platzierungsabfragen aus Rundenart) gegen
//   den neuen Weg, mit Sternchen bzw. gesetzten Paaren, Nachrückern
//   (rueckeNach), Hoffnungsrunde, Stichrunde um Platz 1, Disqualifikation,
//   Rückzug, fehlenden Endplätzen und Altdateien (Endrunde nicht zuletzt).
//   Der Vergleichslauf deckt Nachrücker, Hoffnungsrunde und gefüllte
//   Stichrunden nicht ab; WDSF-Freilose und Sternchen hat er, sie sind hier
//   als gesetzte Paare zusätzlich dabei.
// - Neues Verhalten, nur im Test konstruiert: Rangschlüssel „niedriger ist
//   besser“ (wie künftig die Ziffernsumme), Großes/Kleines Finale mit
//   Platzbereich in beiden Listenfolgen, Feldherkunft aus den Übrigen.
#include "testregelwerk.h"

#include "kern/ablauf.h"
#include "kern/annahmen.h"
#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QtTest>

#include <algorithm>
#include <numeric>
#include <random>
#include <set>

using namespace tz;

namespace {

bool enthalten(const std::vector<int> &v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }

// --- Alter Weg (Stand vor Schritt 3, wörtlich übernommen) -------------------

bool istPlatzierungsrundeAlt(const Runde &r) { return r.art == Rundenart::Endrunde; }

int indexDerPlatzierungsrundeAlt(const Turnier &t)
{
    for (int i = static_cast<int>(t.runden.size()) - 1; i >= 0; --i)
        if (istPlatzierungsrundeAlt(t.runden[static_cast<std::size_t>(i)]))
            return i;
    return -1;
}

bool platzierungAusgewertetAlt(const Turnier &t)
{
    return !t.runden.empty() && istPlatzierungsrundeAlt(t.runden.back()) && werteRunde(t, t.runden.back()).auswertbar;
}

Gesamtergebnis setzeGesamtergebnisAlt(const std::vector<Rundenteilnahme> &runden,
                                   const std::vector<int> &disqualifiziert = {}, bool endrundeOhneAufruecken = false, bool dqMitPlatz = false)
{
    Gesamtergebnis g;
    if (runden.empty())
        return g;
    const std::set<int> dq(disqualifiziert.begin(), disqualifiziert.end());

    // Die letzte Runde vergibt die besten Plätze: von hinten nach vorn Plätze
    // vergeben und die Blöcke in dieser Reihenfolge anhängen.
    int naechsterPlatz = 1;
    for (int ri = static_cast<int>(runden.size()) - 1; ri >= 0; --ri) {
        const Rundenteilnahme &r = runden[static_cast<std::size_t>(ri)];
        // Weitergekommen ist, wer in IRGENDEINER späteren Runde steht
        // (Hoffnungsrunden, gesetzte Paare in Folgerunden).
        std::vector<int> spaeterListe;
        for (std::size_t j = static_cast<std::size_t>(ri) + 1; j < runden.size(); ++j)
            spaeterListe.insert(spaeterListe.end(), runden[j].startnummern.begin(), runden[j].startnummern.end());
        const std::vector<int> *spaeter = spaeterListe.empty() ? nullptr : &spaeterListe;
        std::vector<std::size_t> raus;   // in dieser Runde ausgeschieden (ohne D)
        std::vector<std::size_t> dqHier; // in dieser Runde zuletzt getanzt, disqualifiziert
        for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
            const int nr = r.startnummern[i];
            if (spaeter && enthalten(*spaeter, nr))
                continue;
            (dq.count(nr) ? dqHier : raus).push_back(i);
        }

        if (r.endrunde) {
            // Paare ohne Endplatz (Eingabe fehlt) bekommen keinen Platz und stehen hinten.
            std::vector<std::size_t> gueltig, fehlend;
            std::vector<std::size_t> mitDq = raus;
            if (endrundeOhneAufruecken && !dqMitPlatz) // „bleibt Letzter“: D-Paare zählen bei der Platzvergabe mit
                mitDq.insert(mitDq.end(), dqHier.begin(), dqHier.end());
            for (std::size_t i : mitDq) {
                const double w = i < r.endplaetze.size() ? r.endplaetze[i] : 0;
                if (w > 0) {
                    gueltig.push_back(i);
                } else {
                    fehlend.push_back(i);
                    g.hinweise.push_back("Endrunde: kein Endplatz für Startnummer "
                                         + std::to_string(r.startnummern[i]));
                }
            }
            std::vector<double> werte;
            for (std::size_t i : gueltig)
                werte.push_back(r.endplaetze[i]);
            // Ohne disqualifizierte Paare neu durchzählen (C 19.1, Annahme: aufrücken).
            auto bereiche = plaetzeAusEndrunde(werte, naechsterPlatz);
            // Seit 2026-12-31 neu (C 19.1): Unter Gleichstehenden bleibt der letzte Platz für den Disqualifizierten frei.
            for (std::size_t k = 0; k < gueltig.size(); ++k)
                for (std::size_t i : gueltig)
                    if (r.endplaetze[i] == werte[k] && dq.count(r.startnummern[i]))
                        --bereiche[k].bis;
            std::vector<std::size_t> reihenfolge(gueltig.size());
            for (std::size_t k = 0; k < gueltig.size(); ++k)
                reihenfolge[k] = k;
            std::stable_sort(reihenfolge.begin(), reihenfolge.end(), [&](std::size_t a, std::size_t b) {
                if (werte[a] != werte[b])
                    return werte[a] < werte[b];
                return r.startnummern[gueltig[a]] < r.startnummern[gueltig[b]];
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
            auto kreuzeVon = [&](std::size_t i) { return i < r.kreuze.size() ? r.kreuze[i] : 0; };
            std::stable_sort(raus.begin(), raus.end(), [&](std::size_t a, std::size_t b) {
                if (kreuzeVon(a) != kreuzeVon(b))
                    return kreuzeVon(a) > kreuzeVon(b);
                return r.startnummern[a] < r.startnummern[b];
            });
            for (std::size_t i = 0; i < raus.size();) {
                std::size_t j = i;
                while (j < raus.size() && kreuzeVon(raus[j]) == kreuzeVon(raus[i]))
                    ++j;
                for (std::size_t k = i; k < j; ++k) {
                    Ergebniszeile z;
                    z.startnummer = r.startnummern[raus[k]];
                    // Seit 2026-12-30 neu (C 19.1): Bessere Disqualifizierte halten ihren Platz frei.
                    const int frei = !endrundeOhneAufruecken || dqMitPlatz ? 0
                                         : static_cast<int>(std::count_if(dqHier.begin(), dqHier.end(), [&](std::size_t d) { return kreuzeVon(d) > kreuzeVon(raus[k]); }));
                    z.platz = {naechsterPlatz + frei + static_cast<int>(i), naechsterPlatz + frei + static_cast<int>(j) - 1};
                    z.letzteRunde = ri;
                    z.kreuze = std::max(0, kreuzeVon(raus[k]));
                    g.zeilen.push_back(z);
                }
                i = j;
            }
        }
        naechsterPlatz += static_cast<int>(raus.size());
        if (endrundeOhneAufruecken && !dqMitPlatz)
            naechsterPlatz += static_cast<int>(dqHier.size());

        // C 19.1: ans Ende der zuletzt getanzten Runde, ohne Platz, Status D.
        // WDSF (dqMitPlatz): letzter Platz der Runde, geteilt. Seit 2026-12-25 auch in der
        // Endrunde (bewusste Änderung, vorher behielt das Paar dort seinen Platz).
        std::sort(dqHier.begin(), dqHier.end(),
                  [&](std::size_t a, std::size_t b) { return r.startnummern[a] < r.startnummern[b]; });
        const Platzbereich dqPlatz{naechsterPlatz, naechsterPlatz + static_cast<int>(dqHier.size()) - 1};
        for (std::size_t i : dqHier) {
            Ergebniszeile z;
            z.startnummer = r.startnummern[i];
            z.letzteRunde = ri;
            z.status = Ergebnisstatus::Disqualifiziert;
            if (dqMitPlatz)
                z.platz = dqPlatz;
            if (!r.endrunde && i < r.kreuze.size())
                z.kreuze = std::max(0, r.kreuze[i]);
            g.zeilen.push_back(z);
        }
        if (dqMitPlatz)
            naechsterPlatz += static_cast<int>(dqHier.size());
    }

    zaehleGeschlagene(g);

    // Paare, die in einer späteren Runde stehen, aber in der Runde davor
    // fehlen, sind entweder gesetzt (F I 4.2.4/4.4.4, Sternchen) oder ein Eingabefehler.
    for (std::size_t ri = 1; ri < runden.size(); ++ri)
        for (int nr : runden[ri].startnummern)
            if (!enthalten(runden[ri - 1].startnummern, nr))
                g.hinweise.push_back("Startnummer " + std::to_string(nr) + " steht in Runde "
                                     + std::to_string(ri + 1)
                                     + ", aber nicht in der Runde davor (gesetzt?)");
    return g;
}


std::vector<int> nummernSpaetererRundenAlt(const Turnier &t, int ri)
{
    std::vector<int> n;
    for (std::size_t j = static_cast<std::size_t>(std::max(ri + 1, 0)); j < t.runden.size(); ++j)
        n.insert(n.end(), t.runden[j].startnummern.begin(), t.runden[j].startnummern.end());
    std::sort(n.begin(), n.end());
    n.erase(std::unique(n.begin(), n.end()), n.end());
    return n;
}


std::vector<AusgeschiedenesPaar> ausgeschiedenePaareAlt(const Turnier &t, int ri)
{
    std::vector<AusgeschiedenesPaar> aus;
    if (ri < 0 || ri + 1 >= static_cast<int>(t.runden.size()))
        return aus;
    const Runde &r = t.runden[static_cast<std::size_t>(ri)];
    const std::vector<int> spaeter = nummernSpaetererRundenAlt(t, ri);
    if (istPlatzierungsrundeAlt(r))
        return aus;
    // Rangschlüssel aus dem Rechenbaustein der Runde (kern/verfahren.h): Kreuzsumme,
    // bei AJS Gesamtpunkte in Tausendsteln, höher = besser (Annahme AJS-A9).
    const Rundenergebnis ergebnis = werteRunde(t, r);
    const bool ohneKreuze = !ergebnis.liegtVor;
    for (std::size_t i = 0; i < r.startnummern.size(); ++i) {
        const int nr = r.startnummern[i];
        if (std::binary_search(spaeter.begin(), spaeter.end(), nr) || nieGestartet(t, nr))
            continue;
        AusgeschiedenesPaar p;
        p.startnummer = nr;
        p.kreuze = i >= ergebnis.starter.size() ? 0 : ergebnis.starter[i].letzter ? -1 : ergebnis.starter[i].rangschluessel;
        if (ohneKreuze) {
            p.kreuze = -1;
            p.ohneKreuze = true;
        }
        aus.push_back(p);
    }
    // Seit 2026-12-25 neu: Disqualifizierte stehen (außer bei der WDSF) ohne Platz am Ende (C 19.1).
    std::vector<AusgeschiedenesPaar> ohnePlatz;
    if (verbandDesTurniers(t) != Verband::WDSF) {
        const std::vector<int> dq = disqualifizierteBis(t, ri);
        for (std::size_t i = 0; i < aus.size();)
            if (std::binary_search(dq.begin(), dq.end(), aus[i].startnummer)) {
                ohnePlatz.push_back(aus[i]);
                aus.erase(aus.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
    }
    std::sort(aus.begin(), aus.end(), [](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) {
        if (a.kreuze != b.kreuze)
            return a.kreuze > b.kreuze;
        return a.startnummer < b.startnummer;
    });
    // Seit 2026-12-30 neu (C 19.1): Die Plätze Disqualifizierter bleiben frei, hier wie in späteren Runden.
    const int erster = static_cast<int>(static_cast<std::ptrdiff_t>(spaeter.size()) - std::count_if(spaeter.begin(), spaeter.end(), [&](int n) { return nieGestartet(t, n); })) + 1;
    for (std::size_t i = 0; i < aus.size();) {
        std::size_t j = i;
        while (j < aus.size() && aus[j].kreuze == aus[i].kreuze)
            ++j;
        const int frei = static_cast<int>(std::count_if(ohnePlatz.begin(), ohnePlatz.end(), [&](const AusgeschiedenesPaar &d) { return d.kreuze > aus[i].kreuze; }));
        for (std::size_t k = i; k < j; ++k) {
            aus[k].platzVon = erster + frei + static_cast<int>(i);
            aus[k].platzBis = erster + frei + static_cast<int>(j) - 1;
        }
        i = j;
    }
    std::sort(ohnePlatz.begin(), ohnePlatz.end(), [](const AusgeschiedenesPaar &a, const AusgeschiedenesPaar &b) {
        return a.startnummer < b.startnummer; // untereinander gleich, gleich wie viele Kreuze
    });
    aus.insert(aus.end(), ohnePlatz.begin(), ohnePlatz.end());
    if (!ohneKreuze)
        for (AusgeschiedenesPaar &p : aus)
            p.kreuze = std::max(0, p.kreuze);
    return aus;
}


// Seit 2026-12-26 zählen nie gestartete Paare nicht zum Starterfeld (nieGestartet): vor dem alten Rechenweg herausnehmen.
template <class Werte> void ohneNieGestartete(const Turnier &t, std::vector<int> &nummern, Werte &werte)
{
    for (std::size_t i = nummern.size(); i-- > 0;)
        if (nieGestartet(t, nummern[i])) {
            nummern.erase(nummern.begin() + static_cast<std::ptrdiff_t>(i));
            werte.erase(werte.begin() + static_cast<std::ptrdiff_t>(i));
        }
}

Gesamtergebnis gesamtergebnisOhneStichrundenAlt(const Turnier &t, const Regelwerk *regeln)
{
    std::vector<Rundenteilnahme> runden;
    for (const Runde &r : t.runden) {
        Rundenteilnahme x;
        x.startnummern = r.startnummern;
        // Zweig „aufruecken“ (HB 1.4) weggelassen: dateilokale Hilfsfunktion; im Test
        // keine Fassung mit diesem Schalter (QVERIFY in den Testfällen).
        // Rechenbaustein der Runde (kern/verfahren.h): Kreuzsumme, Skating oder AJS.
        // Kreuzsummen sind immer verwendbar; ohne auswertbares Ergebnis endet die Folge.
        // AJS außerhalb der Endrunde: Ausgeschiedene nach Gesamtpunkten (Annahme AJS-A9;
        // `kreuze` dient als „höher ist besser“-Schlüssel, in Tausendsteln).
        const Rundenergebnis e = werteRunde(t, r);
        if (!e.auswertbar)
            break;
        x.endrunde = e.art == Ergebnisart::Platz;
        for (const Rundenergebniszeile &z : e.starter) {
            if (x.endrunde)
                x.endplaetze.push_back(z.endplatz);
            else
                x.kreuze.push_back(z.letzter ? -1 : z.rangschluessel); // Rückzug vor der Runde/DQ: hinten, seit 2026-12-25 auch hinter 0
        }
        if (!x.endrunde)
            ohneNieGestartete(t, x.startnummern, x.kreuze);
        runden.push_back(x);
    }
    const std::string dqArt = regeln ? regeln->regeln.schalter.dqPlatzEndrunde : std::string();
    if (dqArt == "letzterDerRunde")
        return setzeGesamtergebnisAlt(runden, disqualifizierte(t), true, true);
    if (dqArt == "aufruecken")
        return setzeGesamtergebnisAlt(runden, disqualifizierte(t), false, false);
    return setzeGesamtergebnisAlt(runden, disqualifizierte(t), annahmen().endrundeDisqualifiziertBleibtLetzter);
}


// --- Hilfen -------------------------------------------------------------------

QString gesamtText(const Gesamtergebnis &g)
{
    QStringList l;
    for (const Ergebniszeile &z : g.zeilen)
        l << QStringLiteral("%1:%2-%3 r%4 k%5 e%6 s%7 g%8 st%9")
                 .arg(z.startnummer).arg(z.platz.von).arg(z.platz.bis).arg(z.letzteRunde).arg(z.kreuze)
                 .arg(z.endplatz).arg(static_cast<int>(z.status)).arg(z.geschlagen).arg(z.nachStichrunde);
    for (const std::string &h : g.hinweise)
        l << QString::fromStdString(h);
    return l.join(u'\n');
}

QString ausText(const std::vector<AusgeschiedenesPaar> &a)
{
    QStringList l;
    for (const AusgeschiedenesPaar &p : a)
        l << QStringLiteral("%1:%2 %3-%4 %5").arg(p.startnummer).arg(p.kreuze).arg(p.platzVon).arg(p.platzBis).arg(p.ohneKreuze);
    return l.join(u'\n');
}

Platzbereich platzVon(const Gesamtergebnis &g, int nr)
{
    for (const Ergebniszeile &z : g.zeilen)
        if (z.startnummer == nr)
            return z.platz;
    return {-1, -1};
}

std::vector<std::vector<int>> permutationen(std::mt19937 &z, int paare, int wr)
{
    // [starter][wr]: je WR eine Permutation 1..paare
    std::vector<std::vector<int>> w(static_cast<std::size_t>(paare), std::vector<int>(static_cast<std::size_t>(wr)));
    for (int k = 0; k < wr; ++k) {
        std::vector<int> p(static_cast<std::size_t>(paare));
        std::iota(p.begin(), p.end(), 1);
        std::shuffle(p.begin(), p.end(), z);
        for (int s = 0; s < paare; ++s)
            w[static_cast<std::size_t>(s)][static_cast<std::size_t>(k)] = p[static_cast<std::size_t>(s)];
    }
    return w;
}

void setzePlaetze(std::mt19937 &z, const Turnier &t, Runde &r)
{
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const int wr = static_cast<int>(effektiveWertungsrichter(t, r).size());
    r.wertungen.clear();
    for (int d = 0; d < taenze; ++d)
        r.wertungen.push_back(permutationen(z, static_cast<int>(r.startnummern.size()), wr));
}

void setzeKreuze(std::mt19937 &z, const Turnier &t, Runde &r)
{
    const int taenze = static_cast<int>(effektiveTaenze(t, r).size());
    const int wr = static_cast<int>(effektiveWertungsrichter(t, r).size());
    std::bernoulli_distribution kreuz(0.45);
    r.wertungen.assign(static_cast<std::size_t>(taenze),
                       std::vector<std::vector<int>>(r.startnummern.size(), std::vector<int>(static_cast<std::size_t>(wr))));
    for (auto &tanz : r.wertungen)
        for (auto &zeile : tanz)
            for (int &x : zeile)
                x = kreuz(z) ? 1 : 0;
    for (int k = 1; k <= wr; ++k)
        r.erfassteZettel.push_back(k);
    r.zettelstandBekannt = true;
}

// Die `anzahl` besten Starter der Kreuzrunde nach Kreuzsumme (Gleichstand: Startnummer).
std::vector<int> beste(const Runde &r, int anzahl)
{
    const std::vector<int> summen = kreuzsummenDerRunde(r);
    std::vector<std::size_t> idx(r.startnummern.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
        return summen[a] != summen[b] ? summen[a] > summen[b] : r.startnummern[a] < r.startnummern[b];
    });
    std::vector<int> n;
    for (int i = 0; i < anzahl && i < static_cast<int>(idx.size()); ++i)
        n.push_back(r.startnummern[idx[static_cast<std::size_t>(i)]]);
    std::sort(n.begin(), n.end());
    return n;
}

Runde neueRunde(Rundenart art, std::vector<int> nummern)
{
    Runde r;
    r.art = art;
    std::sort(nummern.begin(), nummern.end());
    r.startnummern = std::move(nummern);
    r.zuQualifizieren = art == Rundenart::Endrunde ? 0 : std::max<int>(1, static_cast<int>(r.startnummern.size()) / 2);
    return r;
}

struct Abdeckung {
    int hoffnung = 0, gesetzt = 0, nachruecker = 0, stichrunde = 0, dq = 0, rueckzug = 0, altdatei = 0, fehlend = 0;
    int zweiEndrunden = 0, generalLook = 0;
};

// Zufallsturnier: Vorrunde, wahlweise Hoffnungsrunde, Zwischenrunde mit
// gesetzten Paaren und Nachrückern, Endrunde; Ausfälle, Disqualifikationen,
// fehlende Plätze, Endrunde nicht zuletzt (Altdatei).
Turnier zufallsTurnier(std::mt19937 &z, Abdeckung &a)
{
    std::uniform_int_distribution<int> w(0, 99);
    Turnier t;
    const int taenze = 1 + w(z) % 3;
    for (int d = 0; d < taenze; ++d)
        t.taenze.push_back("T" + std::to_string(d));
    const int wr = 3 + 2 * (w(z) % 3);
    for (int k = 1; k <= wr; ++k)
        t.wertungsrichterIds.push_back(k);
    if (w(z) < 5) { // General Look (Sichtung) vor der Endrunde, 2–6 Paare
        const int n = 2 + w(z) % 5;
        std::vector<int> gl;
        for (int i = 0; i < n; ++i)
            gl.push_back(100 + i);
        Runde s = neueRunde(Rundenart::Vorrunde, gl);
        s.zuQualifizieren = 0;
        t.runden.push_back(s);
        Runde er = neueRunde(Rundenart::Endrunde, gl);
        setzePlaetze(z, t, er);
        t.runden.push_back(er);
        ++a.generalLook;
        return t;
    }
    const int n0 = 8 + w(z) % 23;
    std::vector<int> alle;
    for (int i = 0; i < n0; ++i)
        alle.push_back(100 + i);
    Runde vr = neueRunde(Rundenart::Vorrunde, alle);
    setzeKreuze(z, t, vr);
    t.runden.push_back(vr);
    auto ausfall = [&](Runde &r) {
        if (r.startnummern.size() > 3 && w(z) < 15) {
            r.ausfaelle.push_back({r.startnummern[static_cast<std::size_t>(w(z)) % r.startnummern.size()], 0,
                                   Ausfallart::NichtAngetreten, false, {}});
            ++a.rueckzug;
        }
        if (r.startnummern.size() > 3 && w(z) < 12) {
            r.ausfaelle.push_back({r.startnummern[static_cast<std::size_t>(w(z)) % r.startnummern.size()],
                                   static_cast<int>(w(z) % taenze), Ausfallart::Disqualifikation, false, "Test"});
            ++a.dq;
        }
    };
    ausfall(t.runden.back());
    int letzte = 0;
    const int form = w(z) % 4;
    if (form == 0 && n0 >= 10) {
        // Hoffnungsrunde: untere Hälfte der Vorrunde, danach Zwischenrunde aus den
        // Besten der Vorrunde und der Hoffnungsrunde.
        const std::vector<int> oben = beste(t.runden[0], n0 / 2);
        std::vector<int> unten;
        for (int nr : alle)
            if (!enthalten(oben, nr))
                unten.push_back(nr);
        Runde hr = neueRunde(Rundenart::Zwischenrunde, unten);
        setzeKreuze(z, t, hr);
        ausfall(hr);
        t.runden.push_back(hr);
        std::vector<int> zr = oben;
        for (int nr : beste(t.runden[1], static_cast<int>(unten.size()) / 2))
            zr.push_back(nr);
        Runde r = neueRunde(Rundenart::Zwischenrunde, zr);
        setzeKreuze(z, t, r);
        ausfall(r);
        t.runden.push_back(r);
        letzte = 2;
        if (istHoffnungsrunde(t, 1))
            ++a.hoffnung;
    } else if (form >= 1) {
        // Zwischenrunde mit gesetzten Paaren (nur dort) und Nachrückern.
        std::vector<int> zr = beste(t.runden[0], n0 / 2);
        const int gesetzt = w(z) % 3;
        for (int k = 0; k < gesetzt; ++k)
            zr.push_back(300 + k);
        a.gesetzt += gesetzt > 0;
        Runde r = neueRunde(Rundenart::Zwischenrunde, zr);
        t.runden.push_back(r);
        if (w(z) < 40) {
            std::vector<int> nach;
            for (int nr : alle)
                if (!enthalten(zr, nr) && nach.size() < 2)
                    nach.push_back(nr);
            rueckeNach(t, 1, nach); // F I 6.6: Nachrücker in die angelegte Folgerunde
            a.nachruecker += !nach.empty();
        }
        setzeKreuze(z, t, t.runden[1]);
        ausfall(t.runden[1]);
        letzte = 1;
    }
    // Endrunde aus den Besten der letzten Auswahlrunde
    const int ne = std::min<int>(2 + w(z) % 5, static_cast<int>(t.runden[static_cast<std::size_t>(letzte)].startnummern.size()));
    Runde er = neueRunde(Rundenart::Endrunde, beste(t.runden[static_cast<std::size_t>(letzte)], ne));
    setzePlaetze(z, t, er);
    if (w(z) < 15 && er.startnummern.size() > 2) {
        er.ausfaelle.push_back({er.startnummern.back(), static_cast<int>(w(z) % taenze), Ausfallart::Disqualifikation, false, "Test"});
        ++a.dq;
    }
    if (w(z) < 12) {
        er.wertungen[0][0][0] = 0; // ein Platz fehlt: Endrunde nicht auswertbar
        ++a.fehlend;
    }
    t.runden.push_back(er);
    if (w(z) < 8) { // Altdatei: nach der Endrunde noch eine Kreuzrunde
        Runde x = neueRunde(Rundenart::Vorrunde, {alle[0], alle[1], alle[2]});
        setzeKreuze(z, t, x);
        t.runden.push_back(x);
        ++a.altdatei;
    } else if (w(z) < 10) { // Altdatei: zwei Endrunden hintereinander, die erste unvollständig
        t.runden.back().wertungen[0][0][0] = 0;
        Runde x = neueRunde(Rundenart::Endrunde, t.runden.back().startnummern);
        setzePlaetze(z, t, x);
        t.runden.push_back(x);
        ++a.altdatei;
        ++a.zweiEndrunden;
    }
    return t;
}

// Stichrunde um Platz 1 über den ersten geteilten Platzbereich (Anhang 2 Regel 11
// bzw. Vor-/Zwischenrunde), Plätze zufällig, vollständig.
void setzeStichrunde(std::mt19937 &z, Turnier &t, const Gesamtergebnis &g)
{
    for (const Ergebniszeile &e : g.zeilen) {
        if (e.status != Ergebnisstatus::Platziert || !e.platz.geteilt())
            continue;
        Stichrunde s;
        s.nachRunde = e.letzteRunde;
        s.zweck = Stichrundenzweck::PlatzEins;
        s.platzVon = e.platz.von;
        s.platzBis = e.platz.bis;
        s.freiePlaetze = 1;
        for (const Ergebniszeile &x : g.zeilen)
            if (x.status == Ergebnisstatus::Platziert && x.platz == e.platz)
                s.startnummern.push_back(x.startnummer);
        for (std::size_t d = 0; d < t.taenze.size(); ++d)
            s.wertungen.push_back(permutationen(z, static_cast<int>(s.startnummern.size()),
                                                static_cast<int>(t.wertungsrichterIds.size())));
        t.stichrunden.push_back(s);
        return;
    }
}

QString phaseErwartet(const Turnier &t, int ri)
{
    const std::string n = rundenName(t, ri);
    if (n == "Endrunde")
        return QStringLiteral("endrunde");
    if (istGeneralLook(t.runden[static_cast<std::size_t>(ri)]))
        return QStringLiteral("sichtung");
    if (n == "Vorrunde")
        return QStringLiteral("vorrunde");
    if (n == "Hoffnungsrunde")
        return QStringLiteral("hoffnungsrunde");
    return QStringLiteral("zwischenrunde");
}

// Zufällige Rundenteilnahmen für die reine Funktion: Kreuzrunden und Endrunden
// in beliebiger Folge (auch Endrunde in der Mitte), Lücken in den Werten,
// Startnummern nur in späteren Runden.
std::vector<Rundenteilnahme> zufallsTeilnahmen(std::mt19937 &z, std::vector<int> &dq)
{
    std::uniform_int_distribution<int> w(0, 99);
    const int runden = 1 + w(z) % 4;
    std::vector<int> feld;
    for (int i = 0; i < 4 + w(z) % 20; ++i)
        feld.push_back(1 + i);
    std::vector<Rundenteilnahme> l;
    for (int ri = 0; ri < runden; ++ri) {
        Rundenteilnahme r;
        r.startnummern = feld;
        r.endrunde = ri == runden - 1 ? w(z) < 80 : w(z) < 10;
        if (r.endrunde) {
            for (std::size_t i = 0; i < feld.size(); ++i)
                r.endplaetze.push_back(w(z) < 6 ? 0.0 : 1 + w(z) % static_cast<int>(feld.size()) + (w(z) < 20 ? 0.5 : 0.0));
            if (w(z) < 5 && !r.endplaetze.empty())
                r.endplaetze.pop_back();
        } else {
            for (std::size_t i = 0; i < feld.size(); ++i)
                r.kreuze.push_back(w(z) % 12);
            if (w(z) < 5 && !r.kreuze.empty())
                r.kreuze.pop_back();
        }
        l.push_back(r);
        // nächstes Feld: Teilmenge plus gelegentlich neue Nummern (gesetzt)
        std::vector<int> naechstes;
        for (int nr : feld)
            if (w(z) < 60)
                naechstes.push_back(nr);
        if (w(z) < 30)
            naechstes.push_back(500 + ri);
        if (naechstes.empty())
            break;
        feld = naechstes;
    }
    for (const Rundenteilnahme &r : l)
        for (int nr : r.startnummern)
            if (w(z) < 6 && !enthalten(dq, nr))
                dq.push_back(nr);
    return l;
}

} // namespace

class TestPhasen : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(meldeTestRegelwerkeAn()); }

    // Reine Funktion: ohne Platzvorgaben gleich wie vorher, für alle Schalter;
    // Rangschlüssel „höher ist besser“ statt `kreuze` ebenso.
    void setzeGesamtergebnisWieAlt()
    {
        std::mt19937 z(303);
        for (int fall = 0; fall < 3000; ++fall) {
            std::vector<int> dq;
            const std::vector<Rundenteilnahme> runden = zufallsTeilnahmen(z, dq);
            std::vector<Rundenteilnahme> mitSchluessel = runden;
            for (Rundenteilnahme &r : mitSchluessel)
                std::swap(r.kreuze, r.rangschluessel);
            for (int schalter = 0; schalter < 4; ++schalter) {
                const bool a = schalter & 1, b = schalter & 2;
                const QString alt = gesamtText(setzeGesamtergebnisAlt(runden, dq, a, b));
                QCOMPARE(gesamtText(setzeGesamtergebnis(runden, dq, a, b)), alt);
                QCOMPARE(gesamtText(setzeGesamtergebnis(mitSchluessel, dq, a, b)), alt);
            }
        }
    }

    // Turniere über den Kern: Gesamtergebnis (ohne und mit Stichrunde),
    // Ausgeschiedene, spätere Runden, Platzierungsabfragen, abgeleitete Phase.
    void turniereWieAlt()
    {
        const Regelwerk *dtv = findeRegelwerk(Verband::DTV, "2027");
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(dtv && wdsf);
        QVERIFY(dtv->regeln.schalter.dqPlatzEndrunde != "aufruecken");
        QVERIFY(wdsf->regeln.schalter.dqPlatzEndrunde != "aufruecken");
        std::mt19937 z(2027);
        Abdeckung a;
        int mitStichrundenplatz = 0;
        for (int fall = 0; fall < 600; ++fall) {
            Turnier t = zufallsTurnier(z, a);
            if (z() % 2)
                setzeStichrunde(z, t, gesamtergebnisOhneStichrundenAlt(t, nullptr));
            a.stichrunde += !t.stichrunden.empty();
            for (const Regelwerk *r : {static_cast<const Regelwerk *>(nullptr), dtv, wdsf}) {
                Gesamtergebnis alt = gesamtergebnisOhneStichrundenAlt(t, r);
                const Gesamtergebnis neu = gesamtergebnisOhneStichrunden(t, r);
                QCOMPARE(gesamtText(neu), gesamtText(alt));
                wendeStichrundenAn(alt, t);
                Gesamtergebnis neuMit = neu;
                wendeStichrundenAn(neuMit, t);
                QCOMPARE(gesamtText(neuMit), gesamtText(alt));
                if (r)
                    QCOMPARE(gesamtText(gesamtergebnisImTurnier(t, *r)), gesamtText(alt));
                for (const Ergebniszeile &e : alt.zeilen)
                    mitStichrundenplatz += e.nachStichrunde;
            }
            {
                Gesamtergebnis alt = gesamtergebnisOhneStichrundenAlt(t, nullptr);
                wendeStichrundenAn(alt, t);
                QCOMPARE(gesamtText(gesamtergebnisImTurnier(t)), gesamtText(alt));
            }
            for (int ri = -1; ri <= static_cast<int>(t.runden.size()); ++ri) {
                QCOMPARE(ausText(ausgeschiedenePaare(t, ri)), ausText(ausgeschiedenePaareAlt(t, ri)));
                const std::vector<int> spaeter = nummernSpaetererRundenAlt(t, ri);
                QCOMPARE(nummernSpaetererRunden(t, ri), spaeter);
                if (ri < 0 || ri >= static_cast<int>(t.runden.size()))
                    continue;
                std::vector<int> weiter;
                for (int nr : t.runden[static_cast<std::size_t>(ri)].startnummern)
                    if (std::binary_search(spaeter.begin(), spaeter.end(), nr))
                        weiter.push_back(nr);
                std::sort(weiter.begin(), weiter.end());
                QCOMPARE(weitergekommene(t, ri), weiter);
                const Runde &r = t.runden[static_cast<std::size_t>(ri)];
                QCOMPARE(istPlatzierungsrunde(r), istPlatzierungsrundeAlt(r));
                QCOMPARE(QString::fromStdString(phaseDerRunde(t, ri)), phaseErwartet(t, ri));
                QCOMPARE(feldquelle(t, ri), ri - 1);
            }
            QCOMPARE(indexDerPlatzierungsrunde(t), indexDerPlatzierungsrundeAlt(t));
            QCOMPARE(platzierungAusgewertet(t), platzierungAusgewertetAlt(t));
        }
        qInfo() << "Abdeckung: Hoffnungsrunde" << a.hoffnung << "gesetzt" << a.gesetzt << "Nachrücker" << a.nachruecker
                << "Stichrunde" << a.stichrunde << "(Plätze geändert" << mitStichrundenplatz << ") DQ" << a.dq
                << "Rückzug" << a.rueckzug << "Altdatei" << a.altdatei << "(zwei Endrunden" << a.zweiEndrunden
                << ") fehlender Platz" << a.fehlend << "General Look" << a.generalLook;
        QVERIFY(a.hoffnung > 20 && a.gesetzt > 20 && a.nachruecker > 20 && a.stichrunde > 20);
        QVERIFY(mitStichrundenplatz > 20 && a.dq > 20 && a.rueckzug > 20 && a.altdatei > 5 && a.fehlend > 20);
        QVERIFY(a.zweiEndrunden > 3 && a.generalLook > 10);
    }

    // Richtung des Rangschlüssels.
    void rangrichtung()
    {
        QCOMPARE(hintersterSchluessel(Rangrichtung::HoeherBesser), -1); // auch hinter 0 Kreuzen
        QCOMPARE(hintersterSchluessel(Rangrichtung::NiedrigerBesser), std::numeric_limits<int>::max());
        QVERIFY(schluesselBesser(5, 3, Rangrichtung::HoeherBesser));
        QVERIFY(!schluesselBesser(3, 5, Rangrichtung::HoeherBesser));
        QVERIFY(schluesselBesser(3, 5, Rangrichtung::NiedrigerBesser));
        QVERIFY(!schluesselBesser(4, 4, Rangrichtung::NiedrigerBesser));

        // Eine Auswahlrunde (niedriger ist besser, z. B. Ziffernsumme in Halben),
        // danach Endrunde mit 1..3: Ausgeschiedene aufsteigend, Gleichstand geteilt,
        // fehlender Wert hinten.
        Rundenteilnahme v;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        v.rangschluessel = {9, 4, 5, 30, 12, 12, 7}; // Nr. 8 ohne Wert
        v.richtung = Rangrichtung::NiedrigerBesser;
        Rundenteilnahme e;
        e.endrunde = true;
        e.startnummern = {2, 3, 7};
        e.endplaetze = {2, 1, 3};
        const Gesamtergebnis g = setzeGesamtergebnis({v, e}, {4});
        QCOMPARE(platzVon(g, 3), (Platzbereich{1, 1}));
        QCOMPARE(platzVon(g, 7), (Platzbereich{3, 3}));
        QCOMPARE(platzVon(g, 1), (Platzbereich{4, 4}));
        QCOMPARE(platzVon(g, 5), (Platzbereich{5, 6}));
        QCOMPARE(platzVon(g, 6), (Platzbereich{5, 6}));
        QCOMPARE(platzVon(g, 8), (Platzbereich{7, 7}));
        QCOMPARE(platzVon(g, 4), (Platzbereich{})); // disqualifiziert, ohne Platz
        for (const Ergebniszeile &z : g.zeilen)
            if (z.letzteRunde == 0)
                QCOMPARE(z.richtung, Rangrichtung::NiedrigerBesser);
        QCOMPARE(g.zeilen.back().startnummer, 4);
        QCOMPARE(g.zeilen.back().kreuze, 30);
        // Höher ist besser mit denselben Zahlen: umgekehrte Folge
        v.richtung = Rangrichtung::HoeherBesser;
        const Gesamtergebnis h = setzeGesamtergebnis({v, e}, {4});
        QCOMPARE(platzVon(h, 5), (Platzbereich{4, 5}));
        QCOMPARE(platzVon(h, 1), (Platzbereich{6, 6}));
        QCOMPARE(platzVon(h, 8), (Platzbereich{7, 7})); // ohne Wert: 0 = hinten
    }

    // Großes und Kleines Finale nach einer Auswahlrunde „niedriger ist besser“:
    // Platzbereich je Phase, unabhängig davon, welches Finale zuerst getanzt wird.
    void zweitesFinaleMitPlatzbereich()
    {
        Rundenteilnahme v;
        for (int i = 1; i <= 14; ++i)
            v.startnummern.push_back(i);
        v.rangschluessel = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 20, 20};
        v.richtung = Rangrichtung::NiedrigerBesser;
        Rundenteilnahme gross;
        gross.endrunde = true;
        gross.startnummern = {1, 2, 3, 4, 5, 6};
        gross.endplaetze = {6, 5, 4, 3, 2, 1};
        gross.plaetzeAb = 1;
        gross.feldAus = 0;
        Rundenteilnahme klein;
        klein.endrunde = true;
        klein.startnummern = {7, 8, 9, 10, 11, 12};
        klein.endplaetze = {1, 2, 3, 4.5, 4.5, 6};
        klein.feldAus = 0;
        for (int folge = 0; folge < 2; ++folge) {
            std::vector<Rundenteilnahme> l{v};
            if (folge == 0) { // Großes Finale zuerst in der Liste
                klein.anschliessendAn = 1;
                l.push_back(gross);
                l.push_back(klein);
            } else { // Kleines Finale zuerst getanzt
                klein.anschliessendAn = 2;
                l.push_back(klein);
                l.push_back(gross);
            }
            const Gesamtergebnis g = setzeGesamtergebnis(l);
            QCOMPARE(platzVon(g, 6), (Platzbereich{1, 1}));
            QCOMPARE(platzVon(g, 1), (Platzbereich{6, 6}));
            QCOMPARE(platzVon(g, 7), (Platzbereich{7, 7}));
            QCOMPARE(platzVon(g, 10), (Platzbereich{10, 11}));
            QCOMPARE(platzVon(g, 11), (Platzbereich{10, 11}));
            QCOMPARE(platzVon(g, 12), (Platzbereich{12, 12}));
            QCOMPARE(platzVon(g, 13), (Platzbereich{13, 14}));
            QCOMPARE(platzVon(g, 14), (Platzbereich{13, 14}));
            // Zeilen nach Platz, keine Hinweise „gesetzt?“ (Feld aus Runde 0)
            for (std::size_t k = 1; k < g.zeilen.size(); ++k)
                QVERIFY(g.zeilen[k - 1].platz.von <= g.zeilen[k].platz.von);
            QVERIFY(g.hinweise.empty());
            QCOMPARE(g.zeilen.front().geschlagen, 13);
        }
        // Ohne Vorgabe (bisherige Regel) vergibt die letzte Runde die besten Plätze:
        // genau der Bruch aus Entwurf 2.7.
        std::vector<Rundenteilnahme> ohne{v, gross, klein};
        ohne[2].anschliessendAn = -1;
        ohne[1].plaetzeAb = 0;
        QCOMPARE(platzVon(setzeGesamtergebnis(ohne), 7), (Platzbereich{1, 1}));
        // Anschluss an eine fehlende Runde oder im Kreis: ohne Platz, mit Hinweis
        std::vector<Rundenteilnahme> fehlt{v, klein};
        fehlt[1].anschliessendAn = 5;
        const Gesamtergebnis f = setzeGesamtergebnis(fehlt);
        QCOMPARE(platzVon(f, 7), (Platzbereich{}));
        QCOMPARE(platzVon(f, 1), (Platzbereich{7, 7})); // Vorrunde dahinter wie bisher
        QVERIFY(!f.hinweise.empty());
        std::vector<Rundenteilnahme> kreis{v, gross, klein};
        kreis[1].plaetzeAb = 0;
        kreis[1].anschliessendAn = 2;
        kreis[2].anschliessendAn = 1;
        const Gesamtergebnis k = setzeGesamtergebnis(kreis);
        QCOMPARE(platzVon(k, 7), (Platzbereich{}));
        QCOMPARE(platzVon(k, 1), (Platzbereich{}));
        QVERIFY(!k.hinweise.empty());
    }

    // Phase an der Runde (nur im Test gesetzt): Kleines Finale aus den Übrigen
    // der Vorrunde, vor dem Großen Finale getanzt.
    void phasenImTurnier()
    {
        std::mt19937 z(5);
        Turnier t;
        t.taenze = {"A", "B"};
        t.wertungsrichterIds = {1, 2, 3, 4, 5};
        std::vector<int> alle;
        for (int i = 0; i < 16; ++i)
            alle.push_back(100 + i);
        Runde vr = neueRunde(Rundenart::Vorrunde, alle);
        setzeKreuze(z, t, vr);
        t.runden.push_back(vr);
        const std::vector<int> oben = beste(t.runden[0], 6);
        const std::vector<int> mitte = [&] {
            std::vector<int> b = beste(t.runden[0], 12), m;
            for (int nr : b)
                if (!enthalten(oben, nr))
                    m.push_back(nr);
            return m;
        }();
        Runde klein = neueRunde(Rundenart::Endrunde, mitte);
        klein.phase = "kleines-finale";
        klein.plaetze.anschliessendAn = "grosses-finale";
        klein.feldAus = {0, Feldliste::Uebrige};
        setzePlaetze(z, t, klein);
        Runde gross = neueRunde(Rundenart::Endrunde, oben);
        gross.phase = "grosses-finale";
        gross.plaetze.ab = 1;
        gross.feldAus = {0, Feldliste::Gewaehlte};
        setzePlaetze(z, t, gross);
        t.runden.push_back(klein);
        t.runden.push_back(gross);

        QCOMPARE(phaseDerRunde(t, 0), std::string("vorrunde"));
        QCOMPARE(phaseDerRunde(t, 1), std::string("kleines-finale"));
        QCOMPARE(rundeDerPhase(t, "grosses-finale"), 2);
        QCOMPARE(rundeDerPhase(t, "gibt-es-nicht"), -1);
        QCOMPARE(feldquelle(t, 2), 0);
        QCOMPARE(indexDerPlatzierungsrunde(t), 2); // vergibt Platz 1
        QVERIFY(platzierungErreicht(t));
        QVERIFY(platzierungAusgewertet(t));

        const Gesamtergebnis g = gesamtergebnisImTurnier(t);
        const Endrundenauswertung eg = werteEndrundeImTurnier(t, t.runden[2]);
        const Endrundenauswertung ek = werteEndrundeImTurnier(t, t.runden[1]);
        for (std::size_t i = 0; i < oben.size(); ++i) {
            const Platzbereich p = platzVon(g, t.runden[2].startnummern[i]);
            QVERIFY(p.von >= 1 && p.bis <= 6);
            QCOMPARE(static_cast<double>(p.von + p.bis) / 2, eg.ergebnis.plaetze[i].platz);
        }
        for (std::size_t i = 0; i < mitte.size(); ++i) {
            const Platzbereich p = platzVon(g, t.runden[1].startnummern[i]);
            QVERIFY(p.von >= 7 && p.bis <= 12);
            QCOMPARE(static_cast<double>(p.von + p.bis) / 2 - 6, ek.ergebnis.plaetze[i].platz);
        }
        for (const AusgeschiedenesPaar &p : ausgeschiedenePaare(t, 0))
            QVERIFY(p.platzVon >= 13 && p.platzBis <= 16);
        QCOMPARE(ausgeschiedenePaare(t, 0).size(), std::size_t(4));
        for (const std::string &h : g.hinweise)
            QVERIFY2(h.find("gesetzt") == std::string::npos, h.c_str());

        // Weitergekommen sind nur die Paare des Großen Finales; das Kleine
        // Finale wird aus den Übrigen gespeist. Ausgeschieden ist, wer in keiner
        // späteren Runde steht.
        QCOMPARE(weitergekommene(t, 0), oben);
        QCOMPARE(nummernSpaetererRunden(t, 0).size(), std::size_t(12));

        // Das Kleine Finale wird zuerst getanzt. Solange das Große nicht
        // ausgewertet ist, stehen seine Plätze trotzdem schon fest: hinter dem
        // ganzen Feld des Großen Finales.
        t.runden[2].wertungen[0][0][0] = 0;
        QVERIFY(!platzierungAusgewertet(t));
        const Gesamtergebnis offen = gesamtergebnisOhneStichrunden(t, nullptr);
        for (std::size_t i = 0; i < mitte.size(); ++i)
            QCOMPARE(platzVon(offen, t.runden[1].startnummern[i]), platzVon(g, t.runden[1].startnummern[i]));
        QCOMPARE(platzVon(offen, oben.front()), (Platzbereich{-1, -1})); // steht noch nicht im Ergebnis
        // Unbekannte Phase im Anschluss: ebenso ohne Platz.
        t.runden[2].wertungen[0][0][0] = gross.wertungen[0][0][0];
        t.runden[1].plaetze.anschliessendAn = "gibt-es-nicht";
        QCOMPARE(platzVon(gesamtergebnisImTurnier(t), mitte.front()), (Platzbereich{}));

        // Phasentyp an der Runde geht vor Rundenart.
        Runde r = neueRunde(Rundenart::Endrunde, {1, 2});
        QVERIFY(istPlatzierungsrunde(r));
        r.phasentyp = Phasentyp::Auswahl;
        QVERIFY(!istPlatzierungsrunde(r) && istAuswahlrunde(r));
        Runde s = neueRunde(Rundenart::Zwischenrunde, {1, 2, 3});
        s.phasentyp = Phasentyp::Platzierung;
        QVERIFY(istPlatzierungsrunde(s));
        QCOMPARE(phasentypDerRunde(neueRunde(Rundenart::Zwischenrunde, {1, 2, 3})), Phasentyp::Auswahl);
        // General Look: Sichtung, zählt als Auswahlrunde (wie bisher).
        Turnier gl;
        Runde sicht = neueRunde(Rundenart::Vorrunde, {1, 2, 3, 4});
        sicht.zuQualifizieren = 0;
        gl.runden.push_back(sicht);
        gl.runden.push_back(neueRunde(Rundenart::Endrunde, {1, 2, 3, 4}));
        QCOMPARE(phasentypDerRunde(gl.runden[0]), Phasentyp::Sichtung);
        QVERIFY(istAuswahlrunde(gl.runden[0]));
        QCOMPARE(phaseDerRunde(gl, 0), std::string("sichtung"));
        QCOMPARE(phaseDerRunde(gl, 1), std::string("endrunde"));
    }
};

QTEST_GUILESS_MAIN(TestPhasen)
#include "tst_phasen.moc"
