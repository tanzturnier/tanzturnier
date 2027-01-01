// Tests für das Gesamtergebnis aus allen Runden und die Stichrunde
// (src/kern/gesamtergebnis.*). Alle Fälle sind SELBST KONSTRUIERT; Regeln aus
// DTV-TSO 2027 F I 6.5.6, 6.8, Teil C 19.1.

#include "testregelwerk.h"
#include "kern/gesamtergebnis.h"

#include <QtTest>

#include <string>
#include <vector>

using namespace tz;
using P = Platzbereich;

namespace {

const Ergebniszeile *zeile(const Gesamtergebnis &g, int nr)
{
    for (const auto &z : g.zeilen)
        if (z.startnummer == nr)
            return &z;
    return nullptr;
}

std::vector<int> reihenfolge(const Gesamtergebnis &g)
{
    std::vector<int> r;
    for (const auto &z : g.zeilen)
        r.push_back(z.startnummer);
    return r;
}

// Vorrunde 10 Paare (Nr. 1..10), Endrunde mit 1..6.
std::vector<Rundenteilnahme> zweiRunden()
{
    Rundenteilnahme v;
    v.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    v.kreuze = {15, 15, 14, 14, 13, 12, 5, 3, 3, 1};
    Rundenteilnahme e;
    e.endrunde = true;
    e.startnummern = {6, 5, 4, 3, 2, 1};
    e.endplaetze = {6, 5, 4, 2.5, 2.5, 1};
    return {v, e};
}

} // namespace

class TstGesamtergebnis : public QObject
{
    Q_OBJECT

private slots:
    // C 16.2.2 (TSO 2027): Zahl der geschlagenen Teilnehmenden; geteilte
    // Plätze schlagen sich nicht, Disqualifizierte zählen nicht mit.
    void geschlageneTeilnehmende()
    {
        Rundenteilnahme vr;
        vr.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        vr.kreuze = {9, 8, 7, 6, 5, 4, 3, 3};
        Rundenteilnahme er;
        er.endrunde = true;
        er.startnummern = {1, 2, 3, 4, 5, 6};
        er.endplaetze = {1, 2, 3, 4, 5, 6};
        auto geschlagen = [](const Gesamtergebnis &g, int nr) {
            for (const auto &z : g.zeilen)
                if (z.startnummer == nr)
                    return z.geschlagen;
            return -99;
        };
        const Gesamtergebnis g = setzeGesamtergebnis({vr, er});
        QCOMPARE(geschlagen(g, 1), 7);
        QCOMPARE(geschlagen(g, 6), 2);
        QCOMPARE(geschlagen(g, 7), 0); // 7.–8. geteilt
        QCOMPARE(geschlagen(g, 8), 0);
        // Nr. 2 in der Endrunde disqualifiziert, „bleibt Letzter“: ohne Platz,
        // zählt bei niemandem als geschlagen.
        const Gesamtergebnis d = setzeGesamtergebnis({vr, er}, {2}, true);
        QCOMPARE(geschlagen(d, 2), -1);
        QCOMPARE(geschlagen(d, 1), 6);
        QCOMPARE(geschlagen(d, 3), 5);
        // in der Vorrunde disqualifiziert (Nr. 8): die übrigen zählen es nicht
        Rundenteilnahme vr2 = vr;
        const Gesamtergebnis e = setzeGesamtergebnis({vr2, er}, {8});
        QCOMPARE(geschlagen(e, 7), 0);
        QCOMPARE(geschlagen(e, 6), 1);
    }

    void platzTexte()
    {
        QCOMPARE(platzText({7, 7}), std::string("7."));
        QCOMPARE(platzText({7, 9}), std::string("7.\u2013" "9."));
        QCOMPARE(platzText({}), std::string());
    }

    // Drei Paare auf 2.–4.: Mittelwert 3 ist ganzzahlig, Bereich trotzdem richtig.
    void endrundeDreifachGeteilt()
    {
        const auto b = plaetzeAusEndrunde({1, 3, 3, 3, 5, 6});
        QCOMPARE(b, (std::vector<P>{{1, 1}, {2, 4}, {2, 4}, {2, 4}, {5, 5}, {6, 6}}));
        QCOMPARE(plaetzeAusEndrunde({2, 1}, 7), (std::vector<P>{{8, 8}, {7, 7}}));
    }

    void zweiRundenZusammensetzen()
    {
        const auto g = setzeGesamtergebnis(zweiRunden());
        QVERIFY(g.hinweise.empty());
        QCOMPARE(reihenfolge(g), (std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
        QCOMPARE(zeile(g, 1)->platz, (P{1, 1}));
        QCOMPARE(zeile(g, 2)->platz, (P{2, 3}));
        QCOMPARE(zeile(g, 3)->platz, (P{2, 3}));
        QCOMPARE(zeile(g, 6)->platz, (P{6, 6}));
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        QCOMPARE(zeile(g, 8)->platz, (P{8, 9}));
        QCOMPARE(zeile(g, 9)->platz, (P{8, 9}));
        QCOMPARE(zeile(g, 10)->platz, (P{10, 10}));
        QCOMPARE(zeile(g, 8)->kreuze, 3);
        QCOMPARE(zeile(g, 1)->kreuze, -1);
        QCOMPARE(zeile(g, 8)->letzteRunde, 0);
        QCOMPARE(zeile(g, 1)->letzteRunde, 1);
    }

    void dreiRunden()
    {
        Rundenteilnahme v;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
        v.kreuze = {9, 9, 9, 9, 9, 9, 9, 9, 4, 4, 3, 2, 2, 2};
        Rundenteilnahme z;
        z.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        z.kreuze = {6, 6, 6, 6, 6, 6, 2, 1};
        Rundenteilnahme e;
        e.endrunde = true;
        e.startnummern = {1, 2, 3, 4, 5, 6};
        e.endplaetze = {1, 2, 3, 4, 5, 6};
        const auto g = setzeGesamtergebnis({v, z, e});
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        QCOMPARE(zeile(g, 8)->platz, (P{8, 8}));
        QCOMPARE(zeile(g, 9)->platz, (P{9, 10}));
        QCOMPARE(zeile(g, 11)->platz, (P{11, 11}));
        QCOMPARE(zeile(g, 12)->platz, (P{12, 14}));
        QCOMPARE(zeile(g, 14)->platz, (P{12, 14}));
    }

    // C 19.1: Disqualifikation nach der Vorrunde – ohne Platz ans Ende der
    // Vorrunde. DTV: Der frei gewordene Platz bleibt unbesetzt, die Paare dahinter behalten ihren.
    void disqualifikationInVorrundePlatzBleibtFrei()
    {
        const auto g = setzeGesamtergebnis(zweiRunden(), {8}, true);
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        QCOMPARE(zeile(g, 9)->platz, (P{8, 8})); // 8 und 9 waren gleich: frei bleibt der zweite ihrer Plätze
        QCOMPARE(zeile(g, 10)->platz, (P{10, 10}));
        QVERIFY(zeile(g, 8)->platz.ohnePlatz());
        QCOMPARE(zeile(g, 8)->status, Ergebnisstatus::Disqualifiziert);
        QCOMPARE(reihenfolge(g).back(), 8);
        const auto h = setzeGesamtergebnis(zweiRunden(), {7}, true);
        QCOMPARE(zeile(h, 6)->platz, (P{6, 6}));
        QCOMPARE(zeile(h, 8)->platz, (P{8, 9})); // Platz 7 bleibt frei
        QCOMPARE(zeile(h, 10)->platz, (P{10, 10}));
        QCOMPARE(reihenfolge(h).back(), 7);
    }

    // R2-VW-1: Vor dem 30.12.2026 abgeschlossene Turniere behalten ihre Plätze: Dahinter rückte auf, nur in der
    // Endrunde blieb der Platz frei, und ein Gleichstand mit dem Disqualifizierten blieb geteilt.
    void alteDqPlaetzeRueckenAuf()
    {
        const auto g = setzeGesamtergebnis(zweiRunden(), {8}, true, false, false, true);
        QCOMPARE(zeile(g, 9)->platz, (P{8, 8}));
        QCOMPARE(zeile(g, 10)->platz, (P{9, 9}));
        Rundenteilnahme e;
        e.endrunde = true;
        e.startnummern = {1, 2, 3};
        e.endplaetze = {1.5, 1.5, 3};
        QCOMPARE(zeile(setzeGesamtergebnis({e}, {2}, true, false, false, true), 1)->platz, (P{1, 2}));
        QCOMPARE(zeile(setzeGesamtergebnis({e}, {2}, true, false, false, true), 3)->platz, (P{3, 3}));
        QCOMPARE(zeile(setzeGesamtergebnis({e}, {2}, true), 1)->platz, (P{1, 1}));
    }

    // Ebenso in der Zwischenrunde: Vorn wie hinten ändert sich kein Platz.
    void disqualifikationInZwischenrundePlatzBleibtFrei()
    {
        Rundenteilnahme v, z, e;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7};
        v.kreuze = {9, 9, 9, 9, 9, 2, 1};
        z.startnummern = {1, 2, 3, 4, 5};
        z.kreuze = {9, 9, 7, 6, 5};
        e.endrunde = true;
        e.startnummern = {1, 2};
        e.endplaetze = {1, 2};
        const auto g = setzeGesamtergebnis({v, z, e}, {3}, true);
        QCOMPARE(zeile(g, 2)->platz, (P{2, 2}));
        QCOMPARE(zeile(g, 4)->platz, (P{4, 4}));
        QCOMPARE(zeile(g, 5)->platz, (P{5, 5}));
        QCOMPARE(zeile(g, 6)->platz, (P{6, 6}));
        QCOMPARE(reihenfolge(g), (std::vector<int>{1, 2, 4, 5, 3, 6, 7}));
        // Aufrücken (HB 1.4) bleibt wählbar.
        QCOMPARE(zeile(setzeGesamtergebnis({v, z, e}, {3}), 4)->platz, (P{3, 3}));
    }

    // Der eigene Platz des Disqualifizierten nach einer späteren Runde, die nicht die Endrunde ist. Befund R2-TQ-10.
    void platzDesDisqualifiziertenInSpaetererRunde()
    {
        Rundenteilnahme v, z, e;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        v.kreuze = {9, 9, 9, 9, 9, 9, 2, 1};
        z.startnummern = {1, 2, 3, 4, 5, 6};
        z.kreuze = {9, 9, 7, 6, 6, 5};
        e.endrunde = true;
        e.startnummern = {1, 2};
        e.endplaetze = {1, 2};
        auto g = setzeGesamtergebnis({v, z, e}, {3}, true); // DTV: Platz 3 bleibt frei
        QVERIFY(zeile(g, 3)->platz.ohnePlatz());
        QCOMPARE(zeile(g, 3)->freierPlatz, 3);
        QCOMPARE(zeile(g, 3)->letzteRunde, 1);
        QCOMPARE(zeile(g, 4)->platz, (P{4, 5}));
        g = setzeGesamtergebnis({v, z, e}, {4}, true); // gleich mit Nr. 5: der letzte ihrer Plätze
        QCOMPARE(zeile(g, 4)->freierPlatz, 5);
        QCOMPARE(zeile(g, 5)->platz, (P{4, 4}));
        QCOMPARE(zeile(g, 6)->platz, (P{6, 6}));
        g = setzeGesamtergebnis({v, z, e}, {3}, true, true); // WDSF: letzter Platz der Runde, die übrigen rücken auf
        QCOMPARE(zeile(g, 4)->platz, (P{3, 4}));
        QCOMPARE(zeile(g, 6)->platz, (P{5, 5}));
        QCOMPARE(zeile(g, 3)->platz, (P{6, 6}));
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        g = setzeGesamtergebnis({v, z, e}, {3, 4}, true, true); // zwei teilen ihn
        QCOMPARE(zeile(g, 3)->platz, (P{5, 6}));
        QCOMPARE(zeile(g, 4)->platz, (P{5, 6}));
        // OP-5: Rückzug vor der Runde und Disqualifikation in ihr teilen den letzten Platz, wie in der Rundenwertung.
        z.letzte = {6};
        g = setzeGesamtergebnis({v, z, e}, {3}, true, true);
        QCOMPARE(zeile(g, 3)->platz, (P{5, 6}));
        QCOMPARE(zeile(g, 6)->platz, (P{5, 6}));
        QCOMPARE(zeile(g, 5)->platz, (P{3, 4}));
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        Rundenteilnahme f;
        f.endrunde = true;
        f.startnummern = {1, 2, 3, 4};
        f.endplaetze = {1, 2, 3.5, 3.5};
        f.letzte = {3, 4};
        g = setzeGesamtergebnis({f}, {4}, true, true);
        QCOMPARE(zeile(g, 3)->platz, (P{3, 4}));
        QCOMPARE(zeile(g, 4)->platz, (P{3, 4}));
    }

    // Ohne „bleibt frei“ (HB 1.4) rücken die Paare dahinter auf.
    void disqualifikationInVorrunde()
    {
        const auto g = setzeGesamtergebnis(zweiRunden(), {8});
        QCOMPARE(zeile(g, 9)->platz, (P{8, 8}));
        QCOMPARE(zeile(g, 10)->platz, (P{9, 9}));
        const auto *d = zeile(g, 8);
        QCOMPARE(d->status, Ergebnisstatus::Disqualifiziert);
        QVERIFY(d->platz.ohnePlatz());
        QCOMPARE(d->letzteRunde, 0);
        QCOMPARE(reihenfolge(g).back(), 8);
    }

    // Disqualifikation nach der Endrunde: Annahme „aufrücken".
    void disqualifikationInEndrunde()
    {
        const auto g = setzeGesamtergebnis(zweiRunden(), {1});
        QCOMPARE(zeile(g, 2)->platz, (P{1, 2}));
        QCOMPARE(zeile(g, 6)->platz, (P{5, 5}));
        QCOMPARE(zeile(g, 7)->platz, (P{6, 6}));
        QCOMPARE(zeile(g, 10)->platz, (P{9, 9}));
        // D-Zeile direkt hinter dem Endrundenblock, vor den Ausgeschiedenen der Vorrunde.
        QCOMPARE(reihenfolge(g), (std::vector<int>{2, 3, 4, 5, 6, 1, 7, 8, 9, 10}));
        QCOMPARE(zeile(g, 1)->status, Ergebnisstatus::Disqualifiziert);
    }

    // Entscheidung des Nutzers „bleibt Letzter“: kein Aufrücken, Plätze der
    // übrigen wie gerechnet, D-Zeile ohne Platz am Ende der Endrunde.
    void disqualifikationInEndrundeBleibtLetzter()
    {
        const auto g = setzeGesamtergebnis(zweiRunden(), {1}, true);
        QCOMPARE(zeile(g, 1)->status, Ergebnisstatus::Disqualifiziert);
        QVERIFY(zeile(g, 1)->platz.ohnePlatz());
        QCOMPARE(zeile(g, 2)->platz, (P{2, 3})); // Platz 1 bleibt unbesetzt (Paar 1 hatte ihn)
        QCOMPARE(zeile(g, 6)->platz, (P{6, 6}));
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        QCOMPARE(reihenfolge(g), (std::vector<int>{2, 3, 4, 5, 6, 1, 7, 8, 9, 10}));
    }

    // Nicht angetreten zur Zwischenrunde: 0 Kreuze (6.7.4) → letzter Platz der Runde.
    void nichtAngetretenZurZwischenrunde()
    {
        Rundenteilnahme v;
        v.startnummern = {1, 2, 3, 4, 5, 6, 7, 8};
        v.kreuze = {8, 8, 8, 8, 8, 8, 8, 1};
        Rundenteilnahme e;
        e.endrunde = true;
        e.startnummern = {1, 2, 3, 4, 5, 6, 7};
        e.endplaetze = {1, 2, 3, 4, 5, 6, 7}; // 7 tanzt nicht: schlechteste Wertung → 7.
        const auto g = setzeGesamtergebnis({v, e});
        QCOMPARE(zeile(g, 7)->platz, (P{7, 7}));
        QCOMPARE(zeile(g, 8)->platz, (P{8, 8}));
    }

    void hinweise()
    {
        auto r = zweiRunden();
        r[1].endplaetze[0] = 0; // Startnummer 6 ohne Endplatz
        r[1].startnummern.push_back(42);
        r[1].endplaetze.push_back(7);
        const auto g = setzeGesamtergebnis(r);
        QCOMPARE(g.hinweise.size(), std::size_t(2));
        QVERIFY(zeile(g, 6)->platz.ohnePlatz()); // ohne Endplatz kein Platz
        QCOMPARE(zeile(g, 1)->platz, (P{1, 1}));
        QVERIFY(setzeGesamtergebnis({}).zeilen.empty());
    }

    // --- Stichrunde ---------------------------------------------------------
    void stichrundeNoetig()
    {
        const auto g = setzeGesamtergebnis(zweiRunden());
        auto b = pruefeStichrunde(g, 8); // 8.–9. über Platz 8 hinweg
        QVERIFY(b.noetig);
        QCOMPARE(b.umstritten, (P{8, 9}));
        QCOMPARE(b.startnummern, (std::vector<int>{8, 9}));
        QCOMPARE(b.freiePlaetze, 1);
        QVERIFY(!pruefeStichrunde(g, 7).noetig);
        QVERIFY(!pruefeStichrunde(g, 9).noetig);
        QVERIFY(!pruefeStichrunde(g, 0).noetig);
        // Gleichstand in der Endrunde (2.–3.): 6.8.4 geteilt, keine Stichrunde.
        b = pruefeStichrunde(g, 2);
        QVERIFY(!b.noetig);
        QVERIFY(b.gleichstandInEndrunde);
    }

    void stichrundeEntscheidet()
    {
        // Drei Paare um zwei Plätze, zwei Tänze, drei WR; Nr. 30 klar vorn, 20 vor 10.
        std::vector<TanzWertungen> w(2, TanzWertungen{{3, 3, 3}, {2, 2, 2}, {1, 1, 1}});
        const auto s = werteStichrunde(w, {10, 20, 30}, 2, 2);
        QVERIFY(s.hinweise.empty());
        QCOMPARE(s.berechtigt, (std::vector<int>{20, 30}));
        QCOMPARE(s.nichtBerechtigt, (std::vector<int>{10}));
        QVERIFY(s.weiterGeteilt.empty());
        // Falsche Tanzzahl → Hinweis 6.5.6.2.
        QCOMPARE(werteStichrunde(w, {10, 20, 30}, 2, 5).hinweise.size(), std::size_t(1));
    }

    void stichrundeBleibtGeteilt()
    {
        // Spiegelbildliche Wertungen: auch Regel 11 trennt nicht (6.5.6.3).
        std::vector<TanzWertungen> w{{{1, 1, 1}, {2, 2, 2}}, {{2, 2, 2}, {1, 1, 1}}};
        const auto s = werteStichrunde(w, {10, 20}, 1, 2);
        QCOMPARE(s.weiterGeteilt, (std::vector<int>{10, 20}));
        QVERIFY(s.berechtigt.empty());
        QCOMPARE(s.rang[0], (P{1, 2}));
        QVERIFY(!s.hinweise.empty());
    }
};

QTEST_APPLESS_MAIN(TstGesamtergebnis)
#include "tst_gesamtergebnis.moc"
