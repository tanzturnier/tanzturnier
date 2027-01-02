// Turnier von einem anderen Rechner: Fallen hier Wertungen weg, ist eine Runde fertig?
#include "netzabgleich.h"

#include <QTest>

using namespace tz;

namespace {

Runde runde(std::vector<int> startnummern, std::vector<std::vector<int>> wertungen)
{
    Runde r;
    r.startnummern = std::move(startnummern);
    r.wertungen = {std::move(wertungen)};
    return r;
}

Turnier turnier(std::vector<Runde> runden)
{
    Turnier t;
    t.runden = std::move(runden);
    return t;
}

Turnierablauf ablauf(int runde, Ablaufschritt schritt, Ablaufzustand zustand = Ablaufzustand::Laeuft)
{
    Turnierablauf a;
    a.runde = runde;
    a.schritt = schritt;
    a.zustand = zustand;
    return a;
}

} // namespace

class TestNetzabgleich : public QObject {
    Q_OBJECT
private slots:
    void wertungenFallenWeg()
    {
        const Runde gewertet = runde({101, 102}, {{1, 1}, {2, 2}});
        const Runde leer = runde({101, 102}, {{0, 0}, {0, 0}});
        const Turnier hier = turnier({leer, gewertet});
        QVERIFY(!verliertWertungen({}, hier));
        QVERIFY(!verliertWertungen(hier, hier));
        QVERIFY(verliertWertungen(hier, turnier({leer})));         // Runde zurückgenommen
        QVERIFY(verliertWertungen(hier, turnier({leer, leer})));   // Runde neu angelegt
        QVERIFY(verliertWertungen(hier, turnier({leer, runde({101}, {{1, 1}})}))); // Starter herausgenommen
    }

    void weitergewertet()
    {
        const Turnier hier = turnier({runde({101, 102}, {{1, 1}, {2, 2}})});
        QVERIFY(!verliertWertungen(hier, turnier({runde({101, 102}, {{2, 1}, {0, 2}})}))); // berichtigt
        QVERIFY(!verliertWertungen(hier, turnier({runde({101, 102, 103}, {{1, 1}, {2, 2}, {0, 0}})})));
        // Ohne Wertung geht nichts verloren.
        QVERIFY(!verliertWertungen(turnier({runde({101, 102}, {{0, 0}, {0, 0}})}), turnier({})));
    }

    void rundeFertig_data()
    {
        QTest::addColumn<int>("rundeVorher");
        QTest::addColumn<Ablaufschritt>("schrittVorher");
        QTest::addColumn<Ablaufzustand>("zustandVorher");
        QTest::addColumn<int>("runde");
        QTest::addColumn<Ablaufschritt>("schritt");
        QTest::addColumn<Ablaufzustand>("zustand");
        QTest::addColumn<bool>("fertig");
        using S = Ablaufschritt;
        constexpr auto laeuft = Ablaufzustand::Laeuft;
        constexpr auto zu = Ablaufzustand::Abgeschlossen;
        QTest::newRow("unverändert") << 1 << S::Wertung << laeuft << 1 << S::Wertung << laeuft << false;
        QTest::newRow("nächste Runde") << 0 << S::Qualifikation << laeuft << 1 << S::Rundenermittlung << laeuft << true;
        QTest::newRow("Runde zurückgenommen") << 1 << S::Wertung << laeuft << 0 << S::Qualifikation << laeuft << false;
        QTest::newRow("Schnitt") << 0 << S::Wertung << laeuft << 0 << S::Qualifikation << laeuft << false;
        QTest::newRow("Endrunde gewertet") << 1 << S::Wertung << laeuft << 1 << S::Endrundenergebnis << laeuft << false;
        QTest::newRow("Ergebnis bestätigt") << 1 << S::Endrundenergebnis << laeuft << 1 << S::Turnierende << laeuft << true;
        QTest::newRow("schon am Ende") << 1 << S::Turnierende << laeuft << 1 << S::Turnierende << laeuft << false;
        QTest::newRow("abgeschlossen") << 1 << S::Turnierende << laeuft << 1 << S::Turnierende << zu << true;
        QTest::newRow("schon abgeschlossen") << 1 << S::Turnierende << zu << 1 << S::Turnierende << zu << false;
        QTest::newRow("wieder geöffnet") << 1 << S::Turnierende << zu << 1 << S::Turnierende << laeuft << false;
    }
    void rundeFertig()
    {
        QFETCH(int, rundeVorher);
        QFETCH(Ablaufschritt, schrittVorher);
        QFETCH(Ablaufzustand, zustandVorher);
        QFETCH(int, runde);
        QFETCH(Ablaufschritt, schritt);
        QFETCH(Ablaufzustand, zustand);
        QTEST(rundeBeendet(ablauf(rundeVorher, schrittVorher, zustandVorher), ablauf(runde, schritt, zustand)), "fertig");
    }
};

QTEST_GUILESS_MAIN(TestNetzabgleich)
#include "tst_netzabgleich.moc"
