// Gezeigte Seite nach einem Wechsel des Modells wiederfinden und Fenstertitel, ohne Oberfläche.
#include "fenstertitel.h"
#include "seitenwahl.h"
#include "sprache.h"

#include <QCoreApplication>
#include <QTest>

using namespace tz;

namespace {
Veranstaltung mit(std::initializer_list<int> ids)
{
    Veranstaltung v;
    for (const int id : ids) {
        Turnier t;
        t.id = id;
        v.turniere.push_back(t);
    }
    return v;
}
} // namespace

class TstSeitenwahl : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void merktDasTurnier()
    {
        const Veranstaltung v = mit({7, 9});
        QCOMPARE(seitenwahlFuer(v, Seitenart::Turnier, 1).turnierId, 9);
        QCOMPARE(seitenwahlFuer(v, Seitenart::Turnier, 1).index, 1);
        QCOMPARE(seitenwahlFuer(v, Seitenart::Turnier, 2).turnierId, 0);
        QCOMPARE(seitenwahlFuer(v, Seitenart::Starter, -1).turnierId, 0);
        QCOMPARE(turnierIds(v), (QList<int>{7, 9}));
    }

    // Kommt ein Turnier davor, zeigt die Seite weiter dasselbe Turnier, nicht denselben Platz.
    void folgtDemTurnier()
    {
        bool weg = true;
        const Seitenwahl w = wiedergefunden(mit({3, 7, 9}), {Seitenart::Turnier, 9, 1}, &weg);
        QVERIFY(!weg);
        QCOMPARE(w.art, Seitenart::Turnier);
        QCOMPARE(w.index, 2);
    }

    void turnierGeloescht()
    {
        bool weg = false;
        Seitenwahl w = wiedergefunden(mit({7}), {Seitenart::Turnier, 9, 1}, &weg);
        QVERIFY(weg);
        QCOMPARE(w.art, Seitenart::Uebersicht);
        QCOMPARE(w.index, -1);
        w = wiedergefunden(mit({}), {Seitenart::Turnier, 9, 1}, &weg);
        QVERIFY(weg);
        QCOMPARE(w.art, Seitenart::Veranstaltung);
    }

    void seiteOhneTurnier()
    {
        bool weg = true;
        QCOMPARE(wiedergefunden(mit({7}), {Seitenart::Starter, 0, -1}, &weg).art, Seitenart::Starter);
        QVERIFY(!weg);
        QCOMPARE(wiedergefunden(mit({7}), {}, &weg).art, Seitenart::Uebersicht);
        QCOMPARE(wiedergefunden(mit({}), {}, &weg).art, Seitenart::Veranstaltung); // die Übersicht wäre leer
        QVERIFY(!weg);
    }

    void verschoben()
    {
        const Seitenwahl w{Seitenart::Turnier, 9, 1};
        QVERIFY(!turnierVerschoben(mit({7, 9}), w));
        QVERIFY(turnierVerschoben(mit({9, 7}), w));
        QVERIFY(turnierVerschoben(mit({9}), w)); // der Platz ist weg
        QVERIFY(!turnierVerschoben(mit({}), {Seitenart::Starter, 0, -1}));
    }

    void titel()
    {
        QCoreApplication::setApplicationVersion(QStringLiteral("9.8"));
        QCOMPARE(auswahltitel(), QStringLiteral("Tanzturnier 9.8 – Veranstaltung wählen"));
#if defined(Q_OS_MACOS)
        QCOMPARE(fenstertitel(QStringLiteral("Pokal"), false), QStringLiteral("Pokal[*]"));
        QCOMPARE(fenstertitel(QStringLiteral("Pokal"), true), QStringLiteral("Pokal – nur Ansicht[*]"));
        QCOMPARE(fenstertitel({}, false), QStringLiteral("Tanzturnier[*]"));
#else
#ifdef Q_OS_WIN
        const QString programm = QStringLiteral("Tanzturnier");
#else
        const QString programm = QStringLiteral("Tanzturnier 9.8");
#endif
        QCOMPARE(fenstertitel(QStringLiteral("Pokal"), false), programm + QStringLiteral(" – Pokal[*]"));
        QCOMPARE(fenstertitel(QStringLiteral("Pokal"), true), programm + QStringLiteral(" – Pokal – Arbeitsplatz (nur Ansicht)[*]"));
        QCOMPARE(fenstertitel({}, false), programm + QStringLiteral("[*]"));
#endif
    }
};

QTEST_GUILESS_MAIN(TstSeitenwahl)
#include "tst_seitenwahl.moc"
