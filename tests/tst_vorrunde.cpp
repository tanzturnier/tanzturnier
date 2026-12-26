// Tests für die Vor-/Zwischenrunden-Auswertung (src/kern/vorrunde.*).
// Alle Fälle sind SELBST KONSTRUIERT.

#include "kern/vorrunde.h"

#include <QtTest>

#include <vector>

using tz::werteVorrunde;
using Kreuze = std::vector<std::vector<std::vector<int>>>; // [tanz][starter][wr]
using Liste = std::vector<int>;

namespace {

// Ein Tanz, Starter mit je einer Kreuzsumme (Kreuze auf die ersten WR verteilt).
Kreuze einTanz(const Liste &summen, int wr)
{
    std::vector<std::vector<int>> tanz;
    for (int summe : summen) {
        std::vector<int> zeile(wr, 0);
        for (int i = 0; i < summe; ++i)
            zeile[i] = 1;
        tanz.push_back(zeile);
    }
    return {tanz};
}

} // namespace

class TstVorrunde : public QObject
{
    Q_OBJECT

private slots:
    void kreuzsummenEinTanz()
    {
        const auto e = werteVorrunde(einTanz({5, 2, 0}, 5), 2);
        QCOMPARE(e.kreuze, (Liste{5, 2, 0}));
    }

    // Beispiel aus Martha Williams, „The Skating System, Study Guide“ (2024), PDF-Seite 10:
    // Semifinale, 12 Paare, 2 Tänze, 3 WR, 6 Kreuze; weiter kommen 29, 41, 55, 63, 72 und 236.
    void lehrbuchSemifinale()
    {
        const Kreuze k = {
            {{1, 1, 1}, {1, 0, 1}, {0, 1, 0}, {1, 1, 1}, {1, 1, 1}, {0, 0, 0}, {0, 0, 1}, {1, 1, 0}, {0, 0, 0}, {0, 0, 1}, {0, 0, 0}, {1, 1, 0}},
            {{1, 0, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {0, 0, 0}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 1, 1}, {1, 0, 0}, {1, 0, 1}}};
        const auto e = werteVorrunde(k, 6);
        QCOMPARE(e.kreuze, (Liste{4, 4, 4, 6, 6, 0, 2, 2, 0, 3, 1, 4}));
        QCOMPARE(std::count_if(e.kreuze.begin(), e.kreuze.end(), [](int x) { return x >= 4; }), 6);
    }

    void kreuzsummenUeberMehrereTaenzeUndWr()
    {
        // 2 Tänze, 3 Starter, 3 WR
        const Kreuze k = {
            {{1, 1, 0}, {0, 0, 1}, {1, 1, 1}}, // Tanz 1
            {{1, 0, 1}, {0, 0, 0}, {1, 1, 1}}, // Tanz 2
        };
        const auto e = werteVorrunde(k, 2);
        QCOMPARE(e.kreuze, (Liste{4, 1, 6}));
    }

    void nurNichtNullZaehlt()
    {
        // Jeder Wert ungleich 0 gilt als ein Kreuz, nicht als sein Zahlenwert.
        const Kreuze k = {{{2, 0}, {1, 1}}};
        const auto e = werteVorrunde(k, 1);
        QCOMPARE(e.kreuze, (Liste{1, 2}));
    }

    void reihenfolgeMeisteKreuzeZuerst()
    {
        const auto e = werteVorrunde(einTanz({1, 4, 2, 3}, 5), 2);
        QCOMPARE(e.reihenfolge, (Liste{1, 3, 2, 0}));
    }

    void reihenfolgeIstStabilBeiGleichstand()
    {
        const auto e = werteVorrunde(einTanz({3, 5, 3, 5, 3}, 5), 2);
        QCOMPARE(e.reihenfolge, (Liste{1, 3, 0, 2, 4}));
    }

    void moeglicheSchnitteBeiKreuzgleichheit()
    {
        // Summen 5,4,4,3 → Schnitt nach Platz 1, 3 oder 4, nicht nach 2.
        const auto e = werteVorrunde(einTanz({5, 4, 4, 3}, 5), 2);
        QCOMPARE(e.moeglicheSchnitte, (Liste{1, 3, 4}));
    }

    void moeglicheSchnitteUnsortierteEingabe()
    {
        const auto e = werteVorrunde(einTanz({3, 4, 5, 4}, 5), 2);
        QCOMPARE(e.moeglicheSchnitte, (Liste{1, 3, 4}));
    }

    void leereEingabe()
    {
        const auto e = werteVorrunde({}, 3);
        QVERIFY(e.kreuze.empty());
        QVERIFY(e.reihenfolge.empty());
        QVERIFY(e.moeglicheSchnitte.empty());
    }

    void tanzOhneStarter()
    {
        const auto e = werteVorrunde(Kreuze{{}}, 3);
        QVERIFY(e.kreuze.empty());
        QVERIFY(e.moeglicheSchnitte.empty());
    }

    void alleGleich()
    {
        const auto e = werteVorrunde(einTanz({3, 3, 3, 3}, 5), 2);
        QCOMPARE(e.kreuze, (Liste{3, 3, 3, 3}));
        QCOMPARE(e.reihenfolge, (Liste{0, 1, 2, 3}));
        QCOMPARE(e.moeglicheSchnitte, (Liste{4}));
    }

    void alleOhneKreuze()
    {
        const auto e = werteVorrunde(einTanz({0, 0}, 3), 1);
        QCOMPARE(e.moeglicheSchnitte, (Liste{2}));
    }

    void einzelnerStarter()
    {
        const auto e = werteVorrunde(einTanz({2}, 3), 1);
        QCOMPARE(e.moeglicheSchnitte, (Liste{1}));
    }

    void allesVerschiedenJederSchnittMoeglich()
    {
        const auto e = werteVorrunde(einTanz({4, 3, 2, 1}, 5), 3);
        QCOMPARE(e.moeglicheSchnitte, (Liste{1, 2, 3, 4}));
    }
};

QTEST_APPLESS_MAIN(TstVorrunde)
#include "tst_vorrunde.moc"
