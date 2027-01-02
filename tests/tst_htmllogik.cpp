// Rechnen und Ordnen für die HTML-Seiten (html/seitenlogik.h) und die
// Textfassung, ohne Export und ohne Veranstaltung.
#include "html/seitenlogik.h"

#include <QtTest>

using namespace tz::htmlseiten;

class TstHtmllogik : public QObject
{
    Q_OBJECT
private slots:
    // Regel 5 und 6: Mehrheit in der ersten Spalte, dann mehr Wertungen; gezeigt wird bis zur Entscheidung.
    void rechenwegMehrheit()
    {
        const Skatingweg w = skatingweg({{1, 1, 2, 3, 1}, {2, 2, 1, 1, 3}, {3, 3, 3, 2, 2}}, {0, 1, 2}, 5);
        QCOMPARE(w.bis, (std::vector<int>{1, 2, 3}));
        QCOMPARE(w.anzahl[0], (std::vector<int>{3, 4, 5}));
        QCOMPARE(w.anzahl[1], (std::vector<int>{2, 4, 5}));
        QCOMPARE(w.anzahl[2], (std::vector<int>{0, 2, 5}));
        for (const auto &zeile : w.mitSumme)
            QVERIFY(std::find(zeile.begin(), zeile.end(), true) == zeile.end());
    }

    // Regel 7: gleiche Mehrheit, die kleinere Summe entscheidet in derselben Spalte.
    void rechenwegSumme()
    {
        const Skatingweg w = skatingweg({{1, 3, 2}, {2, 2, 3}, {3, 1, 1}}, {0, 1, 2}, 3);
        QCOMPARE(w.bis, (std::vector<int>{2, 2, 1}));
        QCOMPARE(w.summe[0][1], 3);
        QCOMPARE(w.summe[1][1], 4);
        QVERIFY(w.mitSumme[0][1]);
        QVERIFY(w.mitSumme[1][1]);
        QVERIFY(!w.mitSumme[2][0]);
    }

    // Regel 8: auch die Summe gleich, erst die nächste Spalte trennt.
    void rechenwegNaechsteSpalte()
    {
        const Skatingweg w = skatingweg({{1, 2, 4}, {2, 1, 3}, {3, 3, 1}, {4, 4, 2}}, {0, 1, 2, 3}, 3);
        QCOMPARE(w.bis, (std::vector<int>{3, 3, 3, 4}));
        QVERIFY(w.mitSumme[0][1] && w.mitSumme[1][1]);
        QVERIFY(!w.mitSumme[0][2] && !w.mitSumme[1][2]); // 2 gegen 3 Wertungen
    }

    // Wer nie auf der Fläche stand, zählt weder als Paar noch als Spalte.
    void rechenwegOhnePaar()
    {
        const Skatingweg w = skatingweg({{1, 1, 2}, {3, 3, 3}, {2, 2, 1}}, {0, 2}, 3);
        QCOMPARE(w.bis[0], 1);
        QCOMPARE(w.bis[2], 2);
        QCOMPARE(w.anzahl[1], (std::vector<int>{0, 0, 0}));
    }

    void kleinsteSummeDerWeiteren()
    {
        QCOMPARE(kleinsteSumme({101, 102, 103}, {9, 4, 7}, {101, 103}), 7);
        QCOMPARE(kleinsteSumme({101, 102}, {0, 4}, {101}), 0);
        QCOMPARE(kleinsteSumme({101, 102}, {9, 4}, {205}), -1); // nur gesetzte Paare
        QCOMPARE(kleinsteSumme({101, 102}, {}, {101}), -1);
    }

    void kuerzelDerRunden_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("erste");
        QTest::addColumn<bool>("englisch");
        QTest::addColumn<QString>("kurz");
        QTest::newRow("Endrunde") << "Endrunde" << false << false << "ER";
        QTest::newRow("Final") << "Final" << false << true << "F";
        QTest::newRow("Vorrunde") << "Vorrunde" << true << false << "VR";
        QTest::newRow("erste Runde en") << "First round" << true << true << "1R";
        QTest::newRow("erste Runde Halbfinale") << "Halbfinale" << true << false << "VR";
        QTest::newRow("2. Zwischenrunde") << "2. Zwischenrunde" << false << false << "2. ZR";
        QTest::newRow("Zwischenrunde") << "Zwischenrunde" << false << false << "ZR";
        QTest::newRow("Intermediate") << "Intermediate round 2" << false << true << "2I";
        QTest::newRow("Halbfinale") << "Halbfinale" << false << false << "HF";
        QTest::newRow("Viertelfinale") << "Viertelfinale" << false << false << "VF";
        QTest::newRow("Hoffnungsrunde") << "Hoffnungsrunde" << false << false << "HR";
        QTest::newRow("Kleines Finale") << "Kleines Finale" << false << false << "KF";
        QTest::newRow("Großes Finale") << "Großes Finale" << false << false << "GF";
        QTest::newRow("Semi-final") << "Semi-final" << false << true << "SF";
        QTest::newRow("unbekannt") << "Platzierungsrunde" << false << false << "Platzi";
    }
    void kuerzelDerRunden()
    {
        QFETCH(QString, name);
        QFETCH(bool, erste);
        QFETCH(bool, englisch);
        QTEST(rundenkuerzel(name, erste, englisch), "kurz");
    }

    void alphabet()
    {
        QCOMPARE(sortierschluessel(QStringLiteral("Öztürk")), QStringLiteral("ozturk"));
        QCOMPARE(sortierschluessel(QStringLiteral("Weiß, É")), QStringLiteral("weiss, e"));
        QCOMPARE(anfangsbuchstabe(QStringLiteral("ozturk")), QStringLiteral("O"));
        QCOMPARE(anfangsbuchstabe(QStringLiteral("1. club")), QStringLiteral("#"));
        QCOMPARE(anfangsbuchstabe(QStringLiteral("şahin")), QStringLiteral("#")); // ohne Schlüssel: kein A bis Z
        QCOMPARE(anfangsbuchstabe(QString()), QStringLiteral("#"));
    }

    void zustandMitNaechsterRunde()
    {
        QCOMPARE(mitNaechsterRunde(QStringLiteral("läuft – Vorrunde"), QStringLiteral("Vorrunde, geplant 15:00 Uhr")),
                 QStringLiteral("läuft – Vorrunde, geplant 15:00 Uhr"));
        QCOMPARE(mitNaechsterRunde(QStringLiteral("läuft – Vorrunde"), QStringLiteral("Endrunde, geplant 16:00 Uhr")),
                 QStringLiteral("läuft – Vorrunde (Endrunde, geplant 16:00 Uhr)"));
        QCOMPARE(mitNaechsterRunde(QStringLiteral("läuft"), QString()), QStringLiteral("läuft"));
    }
};

QTEST_GUILESS_MAIN(TstHtmllogik)
#include "tst_htmllogik.moc"
