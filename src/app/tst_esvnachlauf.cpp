// Was rund um eine ESV-Datei am Turnier festgehalten wird: Endzeit, Ausfall, Stichrunden, angenommen, erstellt.
#include "esvnachlauf.h"
#include "kern/stammdaten.h"

#include <QTest>

using namespace tz;

namespace {

const QDateTime kJetzt(QDate(2027, 3, 1), QTime(18, 30));
const std::string kEnde = "2027-03-01T18:30:00";

// Endrunde fertig gewertet, das Turnier steht im Schritt Turnierende.
Turnier turnier(int id)
{
    Turnier t;
    t.id = id;
    t.taenze = {"SB"};
    t.wertungsrichterIds = {1, 2, 3};
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = {101, 102};
    r.wertungen = {{{1, 1, 2}, {2, 2, 1}}};
    r.erfassteZettel = {1, 2, 3};
    t.runden = {r};
    t.ablauf.zustand = Ablaufzustand::Laeuft;
    t.ablauf.schritt = Ablaufschritt::Turnierende;
    return t;
}

// 5 führt 7 mit; 6 steht für sich.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.turniere = {turnier(5), turnier(6), turnier(7)};
    v.turniere[0].kombination.mitTurnierIds = {7};
    return v;
}

Stichrunde stichrunde()
{
    Stichrunde s;
    s.startnummern = {101, 102};
    s.freiePlaetze = 1;
    s.zweck = Stichrundenzweck::PlatzEins;
    s.platzVon = 1;
    s.platzBis = 2;
    s.wertungen = {{{1, 1, 2}, {2, 2, 1}}};
    s.erfassteZettel = {1, 2, 3};
    return s;
}

} // namespace

class TestEsvNachlauf : public QObject {
    Q_OBJECT
private slots:
    void endzeitFuersEndergebnis()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(endergebnisFuerUnterlagen(v.turniere[1]));
        const EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        QCOMPARE(e.turnierId, 6);
        QCOMPARE(e.endzeitId, 6);
        QVERIFY(e.endergebnis);
        QCOMPARE(v.turniere[1].ablauf.ende, kEnde);
        QVERIFY(v.turniere[0].ablauf.ende.empty() && v.turniere[2].ablauf.ende.empty());

        nimmEndzeitZurueck(v, e);
        QVERIFY(v.turniere[1].ablauf.ende.empty());
    }

    void vorhandeneEndzeitBleibt()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[1].ablauf.ende = "2027-03-01T17:00:00";
        const EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        QVERIFY(e.endergebnis);
        QCOMPARE(e.endzeitId, 0);
        nimmEndzeitZurueck(v, e);
        QCOMPARE(v.turniere[1].ablauf.ende, std::string("2027-03-01T17:00:00"));
    }

    // Im Dialog beendet: Die Endzeit gehört dann dem Turnier und bleibt.
    void endzeitBleibtWennNichtMehrLaufend()
    {
        Veranstaltung v = veranstaltung();
        const EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        v.turniere[1].ablauf.zustand = Ablaufzustand::Abgeschlossen;
        nimmEndzeitZurueck(v, e);
        QCOMPARE(v.turniere[1].ablauf.ende, kEnde);
    }

    void zwischenstandIstKeinEndergebnis()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[1].ablauf.schritt = Ablaufschritt::Wertung;
        const EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        QCOMPARE(e.turnierId, 6);
        QVERIFY(!e.endergebnis);
        QCOMPARE(e.endzeitId, 0);
        QVERIFY(v.turniere[1].ablauf.ende.empty());
        QVERIFY(!vermerkeStichrunden(v, e));
    }

    // Die Ergebnisdatei eines mitgeführten Turniers beruht auf dem führenden, den Ausfall meldet jedes für sich.
    void mitgefuehrtesTurnier()
    {
        Veranstaltung v = veranstaltung();
        const EsvVorgang ergebnis = beginneEsvVorgang(v, 2, false, kJetzt);
        QCOMPARE(ergebnis.turnierId, 5);
        QCOMPARE(ergebnis.endzeitId, 5);
        QCOMPARE(v.turniere[0].ablauf.ende, kEnde);
        QVERIFY(v.turniere[2].ablauf.ende.empty());

        v = veranstaltung();
        const EsvVorgang ausfall = beginneEsvVorgang(v, 2, true, kJetzt);
        QCOMPARE(ausfall.turnierId, 7);
        QVERIFY(!ausfall.endergebnis);
        QCOMPARE(ausfall.endzeitId, 0);
    }

    // Ein ausgefallenes mitgeführtes hat kein Endergebnis, auch wenn das führende eines hat.
    void ausgefallenesMitgefuehrtes()
    {
        Veranstaltung v = veranstaltung();
        v.turniere[2].ablauf.zustand = Ablaufzustand::Ausgefallen;
        const EsvVorgang e = beginneEsvVorgang(v, 2, false, kJetzt);
        QVERIFY(!e.endergebnis);
        QCOMPARE(e.endzeitId, 0);
        QVERIFY(v.turniere[0].ablauf.ende.empty());
    }

    void ohneTurnier()
    {
        Veranstaltung v = veranstaltung();
        for (int i : {-1, 3}) {
            const EsvVorgang e = beginneEsvVorgang(v, i, false, kJetzt);
            QCOMPARE(e.turnierId, 0);
            QVERIFY(!e.endergebnis);
            QVERIFY(!vermerkeAusfallmeldung(v, e) && !vermerkeStichrunden(v, e));
            QVERIFY(!vermerkeAnnahme(v, i, true) && !vermerkeErgebnisdatei(v, i));
        }
    }

    void ausfallmeldung()
    {
        Veranstaltung v = veranstaltung();
        const EsvVorgang e = beginneEsvVorgang(v, 1, true, kJetzt);
        QVERIFY(!vermerkeAusfallmeldung(v, e)); // nicht ausgefallen
        QVERIFY(!v.turniere[1].ablauf.esvErstellt);
        v.turniere[1].ablauf.zustand = Ablaufzustand::Ausgefallen;
        QVERIFY(vermerkeAusfallmeldung(v, e));
        QVERIFY(v.turniere[1].ablauf.esvErstellt);
    }

    void stichrundenGezaehlt()
    {
        Veranstaltung v = veranstaltung();
        EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        QVERIFY(vermerkeStichrunden(v, e));
        QCOMPARE(v.turniere[1].ablauf.esvStichrunden, 0);
        v.turniere[1].stichrunden = {stichrunde()};
        QVERIFY(vermerkeStichrunden(v, e));
        QCOMPARE(v.turniere[1].ablauf.esvStichrunden, 1);
        QCOMPARE(v.turniere[0].ablauf.esvStichrunden, -1);
    }

    // Nur ein neuer Stand zählt als Änderung; nur gespeichert nimmt die Annahme zurück.
    void annahmeUndDatei()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(!vermerkeAnnahme(v, 1, false));
        QVERIFY(vermerkeAnnahme(v, 1, true));
        QVERIFY(v.turniere[1].ablauf.esvAngenommen);
        QVERIFY(!vermerkeAnnahme(v, 1, true));
        QVERIFY(vermerkeAnnahme(v, 1, false));
        QVERIFY(!v.turniere[1].ablauf.esvAngenommen);

        QVERIFY(vermerkeErgebnisdatei(v, 1));
        QVERIFY(v.turniere[1].ablauf.esvErstellt);
        QVERIFY(!vermerkeErgebnisdatei(v, 1));
        QVERIFY(!v.turniere[0].ablauf.esvErstellt && !v.turniere[2].ablauf.esvErstellt);
    }

    // Die Turnierliste kann sich ändern, solange der Dialog offen ist.
    void findetDasTurnierNachUmsortieren()
    {
        Veranstaltung v = veranstaltung();
        const EsvVorgang e = beginneEsvVorgang(v, 1, false, kJetzt);
        std::swap(v.turniere[0], v.turniere[1]);
        nimmEndzeitZurueck(v, e);
        QVERIFY(v.turniere[0].ablauf.ende.empty());
        v.turniere.erase(v.turniere.begin());
        QVERIFY(!vermerkeStichrunden(v, e));
    }
};

QTEST_GUILESS_MAIN(TestEsvNachlauf)
#include "tst_esvnachlauf.moc"
