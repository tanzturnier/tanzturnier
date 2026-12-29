// Absolute Wertung mit Skating (kern/ajsskating.h). Alle Werte erfunden; die
// Beispiele stehen auch in docs/wdsf-ajs24.md.
#include "kern/ajs.h"
#include "kern/ajsskating.h"

#include <QtTest>

#include <algorithm>
#include <numeric>
#include <random>

using namespace tz;
using Liste = std::vector<int>;

class TstAjsSkating : public QObject
{
    Q_OBJECT
private slots:
    void werte();
    void plaetze();
    void kreuze();
    void kreuzeAuswahl();
    void ausreisser();
    void gruppentanz();
    void regel11Gewicht();
    void gewichtAendertTanzplaetzeNie();
};

void TstAjsSkating::werte()
{
    AjsRegeln g;
    g.wertMin = 100;
    g.wertMax = 1000;
    g.schritt = 10;
    for (int w = 100; w <= 1000; ++w)
        QCOMPARE(pruefeAjsWert(w, g).empty(), w % 10 == 0);
    QVERIFY(!pruefeAjsWert(90, g).empty());
    QVERIFY(!pruefeAjsWert(1010, g).empty());
}

void TstAjsSkating::plaetze()
{
    QCOMPARE(ajsPlaetzeAusWerten({910, 950, 880}), (Liste{2, 1, 3}));
    QCOMPARE(ajsPlaetzeAusWerten({}), Liste{});
    QCOMPARE(ajsPlaetzeAusWerten({910, -1, 880}), Liste{});       // offen
    QCOMPARE(ajsPlaetzeAusWerten({910, 880, 910}), Liste{});      // doppelt
    QCOMPARE(ajsGleicheWerte({910, 880, 910, 880, 900, -1, -1}), (std::vector<Liste>{{0, 2}, {1, 3}}));
    QVERIFY(ajsGleicheWerte({910, 880, 900}).empty());
}

void TstAjsSkating::kreuze()
{
    const AjsKreuze k = ajsKreuzeAusWerten({860, 910, 800, 880}, 2);
    QVERIFY(k.fertig);
    QCOMPARE(k.kreuze, (Liste{0, 1, 0, 1}));
    QCOMPARE(k.sicher, (Liste{1, 3}));
    // Gleiche Werte abseits der Grenze stören nicht.
    QCOMPARE(ajsKreuzeAusWerten({900, 900, 800, 700, 700}, 3).kreuze, (Liste{1, 1, 1, 0, 0}));
    // Offener Wert: noch keine Kreuze.
    QVERIFY(!ajsKreuzeAusWerten({900, -1, 800}, 1).fertig);
    QVERIFY(ajsKreuzeAusWerten({900, -1, 800}, 1).kreuze.empty());
    // Ränder: alle oder niemand.
    QCOMPARE(ajsKreuzeAusWerten({900, 900}, 5).kreuze, (Liste{1, 1}));
    QCOMPARE(ajsKreuzeAusWerten({900, 900}, 0).kreuze, (Liste{0, 0}));
}

void TstAjsSkating::kreuzeAuswahl()
{
    // Drei Paare gleichauf um das dritte Kreuz.
    const Liste w{910, 880, 860, 860, 860, 800};
    const AjsKreuze offen = ajsKreuzeAusWerten(w, 3);
    QVERIFY(!offen.fertig);
    QVERIFY(offen.kreuze.empty());
    QCOMPARE(offen.sicher, (Liste{0, 1}));
    QCOMPARE(offen.grenzgleich, (Liste{2, 3, 4}));
    QCOMPARE(offen.zuWaehlen, 1);
    // Das gewählte Paar bekommt 0,1 mehr, danach ist die Grenze eindeutig.
    const Liste gewaehlt = ajsWaehleAnGrenze(w, 3, {4}, 10, 1000);
    QCOMPARE(gewaehlt, (Liste{910, 880, 860, 860, 870, 800}));
    QCOMPARE(ajsKreuzeAusWerten(gewaehlt, 3).kreuze, (Liste{1, 1, 0, 0, 1, 0}));
    // Beim Höchstwert sinken stattdessen die anderen.
    const Liste hoch{1000, 1000, 1000, 990};
    QCOMPARE(ajsWaehleAnGrenze(hoch, 1, {1}, 10, 1000), (Liste{990, 1000, 990, 990}));
    // Falsche Wahl gilt nicht: zu viele, keines der Grenzgleichen, zu wenige, nichts zu wählen.
    QVERIFY(ajsWaehleAnGrenze(w, 3, {3, 4}, 10, 1000).empty());
    QVERIFY(ajsWaehleAnGrenze(w, 3, {5}, 10, 1000).empty());
    QVERIFY(ajsWaehleAnGrenze(w, 4, {4, 4}, 10, 1000).empty());
    QVERIFY(ajsWaehleAnGrenze(w, 2, {4}, 10, 1000).empty());
    QCOMPARE(ajsWaehleAnGrenze(w, 3, {4, 4}, 10, 1000), gewaehlt);
    // Ist nichts mehr zu wählen, muss auch keine Wahl mehr stehen.
    QVERIFY(ajsKreuzeAusWerten({910, 880, 870, 860, 860, 800}, 3).fertig);
    QCOMPARE(ajsKreuzeAusWerten({910, 880, 870, 860, 860, 800}, 3).kreuze, (Liste{1, 1, 1, 0, 0, 0}));
}

void TstAjsSkating::ausreisser()
{
    QCOMPARE(ajsAusreisser({910, 330, 900, 890}), (Liste{1}));
    QCOMPARE(ajsAusreisser({910, 700, 900, 890}), Liste{}); // schwaches Paar, kein Tippfehler
    QCOMPARE(ajsAusreisser({910, 330}), Liste{});           // zu wenige zum Vergleichen
    QCOMPARE(ajsAusreisser({-1, 120, 900, 890, 910}), (Liste{1}));
}

void TstAjsSkating::gruppentanz()
{
    // Drei Wertungsrichter, je zwei Werte, vier Paare: [wertung][paar].
    const std::vector<Liste> werte{
        {920, 900, 880, 850}, {930, 940, 870, 860}, // A
        {900, 910, 890, 840}, {880, 900, 890, 850}, // B
        {940, 920, 910, 890}, {940, 930, 920, 880}, // C
    };
    TanzWertungen t(4);
    for (const Liste &w : werte) {
        const Liste p = ajsPlaetzeAusWerten(w);
        QCOMPARE(int(p.size()), 4);
        for (int s = 0; s < 4; ++s)
            t[s].push_back(p[s]);
    }
    QCOMPARE(t[0], (Liste{1, 2, 2, 3, 1, 1}));
    QCOMPARE(t[1], (Liste{2, 1, 1, 1, 2, 2}));
    // Sechs Wertungen, Majorität vier. Keiner hat vier erste Plätze; „2. und
    // besser“ hat das zweite Paar sechsmal, das erste fünfmal. Nach
    // Punktsumme läge das erste vorn (55,1 gegen 55,0).
    const Endergebnis e = werteAjsSkating({t});
    QCOMPARE(e.tanzplaetze[0], (std::vector<double>{2, 1, 3, 4}));
}

void TstAjsSkating::regel11Gewicht()
{
    // Gruppentanz, Solotanz, Gruppentanz. Zwei Paare mit gleicher Summe 4,5.
    const std::vector<TanzWertungen> t{
        {{3, 1, 1, 2, 1, 2}, {1, 2, 3, 1, 2, 1}, {2, 3, 2, 3, 3, 3}},
        {{3, 1, 3, 2, 3, 2, 1, 3, 1, 3, 2, 1}, {1, 2, 2, 3, 1, 1, 2, 1, 2, 2, 1, 2}, {2, 3, 1, 1, 2, 3, 3, 2, 3, 1, 3, 3}},
        {{1, 1, 2, 2, 2, 1}, {2, 3, 3, 1, 1, 3}, {3, 2, 1, 3, 3, 2}},
    };
    const Endergebnis e = werteAjsSkating(t);
    QCOMPARE(e.plaetze[0].summe, 4.5);
    QCOMPARE(e.plaetze[1].summe, 4.5);
    QCOMPARE(e.plaetze[0].regel, 11);
    QCOMPARE(e.plaetze[0].platz, 1.0);
    QCOMPARE(e.plaetze[1].platz, 2.0);
    // Ohne die doppelte Zählung der Gruppentänze käme es umgekehrt heraus.
    QCOMPARE(werteEndrunde(t).plaetze[0].platz, 2.0);
    const auto gleich = ajsGleichesGewicht(t);
    for (const TanzWertungen &x : gleich)
        for (const Liste &zeile : x)
            QCOMPARE(int(zeile.size()), 12);
}

void TstAjsSkating::gewichtAendertTanzplaetzeNie()
{
    std::mt19937 g(24);
    for (int lauf = 0; lauf < 400; ++lauf) {
        const int n = 2 + lauf % 7, wr = 3 + lauf % 9;
        std::vector<TanzWertungen> t;
        for (int je : {2, 4, 1, 2}) {
            TanzWertungen x(n);
            for (int w = 0; w < wr * je; ++w) {
                Liste p(n);
                std::iota(p.begin(), p.end(), 1);
                std::shuffle(p.begin(), p.end(), g);
                for (int s = 0; s < n; ++s)
                    x[s].push_back(p[s]);
            }
            t.push_back(x);
        }
        QCOMPARE(werteAjsSkating(t).tanzplaetze, werteEndrunde(t).tanzplaetze);
    }
}

QTEST_APPLESS_MAIN(TstAjsSkating)
#include "tst_ajsskating.moc"
