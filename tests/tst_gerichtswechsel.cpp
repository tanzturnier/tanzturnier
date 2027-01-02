// Ausfall und Ersatz eines Wertungsrichters: was schon erfasst ist und wie es im Turnierbericht steht
// (src/kern/gerichtswechsel.*). Die Texte sind Wort für Wort die der Ablaufseite. Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "kern/ajs.h"
#include "kern/gerichtswechsel.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(int paare, int richter = 5)
{
    Veranstaltung v;
    for (int i = 0; i < richter + 2; ++i) {
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = "WR " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.id = 1;
    t.datum = "2027-03-06";
    t.ablauf.runde = 0;
    t.taenze = {"LW", "TG"};
    for (int i = 0; i < richter; ++i)
        t.wertungsrichterIds.push_back(i + 1);
    for (int i = 0; i < paare; ++i) {
        Starter s;
        s.id = i + 1;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 100 + i;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

} // namespace

class TstGerichtswechsel : public QObject {
    Q_OBJECT
private slots:
    void gewertetMitKreuzen()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        for (int id : {1, 3, 5, 9})
            QVERIFY(!hatGewertet(t, r, id));
        r.wertungen[1][4][2] = 1; // C, zweiter Tanz
        QVERIFY(hatGewertet(t, r, 3));
        QVERIFY(!hatGewertet(t, r, 2) && !hatGewertet(t, r, 4) && !hatGewertet(t, r, 9));
        // Leer abgegebener Zettel und Lift zählen auch.
        r.erfassteZettel = {2};
        QVERIFY(hatGewertet(t, r, 2));
        Liftwertung l;
        l.wertungsrichterId = 4;
        r.lifts.push_back(l);
        QVERIFY(hatGewertet(t, r, 4) && !hatGewertet(t, r, 5));
    }

    void gewertetMitSummen()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Runde &r = t.runden[0];
        r.eingabeart = Eingabeart::Kreuzsumme;
        r.kreuzsummen.assign(8, -1);
        QVERIFY(!hatGewertet(t, r, 1));
        r.kreuzsummen[3] = 0; // seine Kreuze stecken in jeder Summe, auch in einer Null
        QVERIFY(hatGewertet(t, r, 1) && hatGewertet(t, r, 5));
        r.maske = Eingabemaske::Summenzettel; // hier zählt nur der eigene Zettel
        QVERIFY(!hatGewertet(t, r, 1));
        Zettelsumme z;
        z.wertungsrichterId = 1;
        z.startnummer = 100;
        r.zettelsummen.push_back(z);
        QVERIFY(hatGewertet(t, r, 1) && !hatGewertet(t, r, 5));
    }

    void ausDerLaufendenRunde()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(streicheInLaufenderRunde(t, 3).empty()); // noch keine Runde
        QVERIFY(legeErsteRundeAn(t, false));
        t.runden[0].wertungen[0][0][2] = 1;
        QCOMPARE(streicheInLaufenderRunde(t, 9), std::string());
        QCOMPARE(t.runden[0].wertungen[0][0].size(), std::size_t(5));
        Turnier beendet = t;
        beendet.runden[0].beendet = "2027-03-06T20:00:00";
        QCOMPARE(streicheInLaufenderRunde(beendet, 3), std::string());
        QCOMPARE(beendet.runden[0].wertungen[0][0].size(), std::size_t(5));
        t.ablauf.berichtErstellt = true;
        QCOMPARE(streicheInLaufenderRunde(t, 3),
                 std::string(". Seine Wertungen in dieser Runde (Vorrunde) sind gestrichen; sie wird mit den verbliebenen 4 Wertungsrichtern zu Ende "
                             "gewertet (Entscheidung der Turnierleitung)."));
        QCOMPARE(t.runden[0].wertungen[0][0].size(), std::size_t(4));
        QVERIFY(!t.ablauf.berichtErstellt); // die Unterlagen gelten nicht mehr
    }

    void ausDerLaufendenRundeMitSummen()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        t.runden[0].kreuzsummen.assign(8, 3);
        const std::string text = streicheInLaufenderRunde(t, 3);
        QVERIFY2(QByteArray::fromStdString(text).endsWith(" Die Kreuzsummen dieser Runde wurden geleert und ohne seinen Zettel neu eingegeben."), text.c_str());
    }

    void ersatzvermerkJeRegel_data()
    {
        QTest::addColumn<int>("regel");
        QTest::addColumn<bool>("begonnen");
        QTest::addColumn<bool>("abDieser");
        QTest::addColumn<QString>("text");
        QTest::newRow("vor Beginn") << int(Ersatzregel::TurnierleiterDarf) << false << true
                                    << QStringLiteral("Ersatzwertungsrichter F WR F für C WR C ab Turnierbeginn (TSO D 4.4)");
        QTest::newRow("Chairperson") << int(Ersatzregel::NurDurchChairperson) << true << false
                                     << QStringLiteral("Entscheidung der Chairperson Kim Muster (TSO D 6.2): Ersatzwertungsrichter F WR F für C WR C ab der nächsten Runde");
        QTest::newRow("ohne Chairperson")
            << int(Ersatzregel::OhneChairperson) << true << true
            << QStringLiteral("Einsatz nach Turnierbeginn (TSO D 8.2), keine Chairperson benannt (D 6.2). Ersatz entschieden von Robin Test: "
                              "Ersatzwertungsrichter F WR F für C WR C ab dieser Runde (Vorrunde)");
    }
    void ersatzvermerkJeRegel()
    {
        QFETCH(int, regel);
        QFETCH(bool, begonnen);
        QFETCH(bool, abDieser);
        QFETCH(QString, text);
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        Ersatzvermerk e;
        e.regel = static_cast<Ersatzregel>(regel);
        e.altId = 3;
        e.neuId = 6;
        e.chairperson = "Kim Muster";
        e.entschiedenVon = "Robin Test";
        e.begonnen = begonnen;
        e.abDieserRunde = abDieser;
        QCOMPARE(QString::fromStdString(ersatzvermerk(v, t, e)), text);
        e.begruendung = "krank";
        e.verstoesse = "zu viele aus einem Verein";
        QCOMPARE(QString::fromStdString(ersatzvermerk(v, t, e)),
                 text + QStringLiteral(". Begründung: krank. Trotz Regelverstoß eingesetzt – zu viele aus einem Verein"));
    }

    void ausfallOhneErsatz()
    {
        Veranstaltung v = veranstaltung(8);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QCOMPARE(ausfallvermerk(v, t, 3, ""), std::string("Wertungsrichter C WR C fällt aus (Vorrunde)"));
        QCOMPARE(ausfallvermerk(v, t, 3, "krank"), std::string("Wertungsrichter C WR C fällt aus (Vorrunde): krank"));
        QCOMPARE(ausfallvermerk(v, t, 42, ""), std::string("Wertungsrichter 42 fällt aus (Vorrunde)"));

        Turnier vorher = t; // nichts gewertet: gilt schon ab dieser Runde
        QVERIFY(gerichtswechselAbLaufenderRunde(t));
        QCOMPARE(nimmOhneErsatzHeraus(v, t, 3, true, false).value_or("-"),
                 std::string(". Ab dieser Runde wird mit den verbliebenen 4 Wertungsrichtern weitergewertet (kein Austausch während des Turniers, TSO D 8.2)."));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 4, 5}));

        t = vorher;
        t.runden[0].wertungen[0][0][0] = 1;
        QVERIFY(!gerichtswechselAbLaufenderRunde(t));
        QCOMPARE(nimmOhneErsatzHeraus(v, t, 3, false, true).value_or("-"),
                 std::string(". Ab der nächsten Runde wird mit den verbliebenen 4 Wertungsrichtern weitergewertet (kein Austausch während des Turniers, TSO D 8.2)."
                             " Ohne Ersatz bleibt er bei der WDSF gemeldet, ohne Wertung."));
        QCOMPARE(t.runden[0].wertungen[0][0].size(), std::size_t(5));

        t = vorher;
        t.runden[0].wertungen[0][0][0] = 1;
        const auto gestrichen = nimmOhneErsatzHeraus(v, t, 3, true, false);
        QVERIFY(gestrichen && gestrichen->starts_with(". Seine Wertungen in dieser Runde (Vorrunde) sind gestrichen;"));
        QCOMPARE(t.runden[0].wertungen[0][0].size(), std::size_t(4));
    }

    void ausfallBeiZuWenigen()
    {
        Veranstaltung v = veranstaltung(8, 3);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QVERIFY(!nimmOhneErsatzHeraus(v, t, 3, true, false));
        QCOMPARE(t.wertungsrichterIds, (std::vector<int>{1, 2, 3}));
    }

    // Fällt er während der Stichrunde aus, wird dort seine Spalte gestrichen: gehört in den Vermerk.
    void laufendeStichrunde()
    {
        Veranstaltung v = veranstaltung(6);
        Turnier &t = v.turniere[0];
        QCOMPARE(stichrundenvermerk(t, 3), std::string());
        Stichrunde s;
        s.startnummern = {100, 101};
        s.taenze = {"LW"};
        s.wertungen.assign(1, std::vector<std::vector<int>>(2, std::vector<int>(5, 0)));
        s.wertungen[0][0][0] = 1; // A hat gewertet, C noch nicht
        t.stichrunden.push_back(s);
        QCOMPARE(stichrundenvermerk(t, 3),
                 std::string(" Seine Wertungen in der laufenden Stichrunde sind gestrichen; sie wird mit den verbliebenen 4 Wertungsrichtern zu Ende gewertet."));
    }
};

QTEST_APPLESS_MAIN(TstGerichtswechsel)
#include "tst_gerichtswechsel.moc"
