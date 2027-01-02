// Prüfliste ohne Netz: Fälle, die tst_netzbetrieb nicht unterscheidet.
#include "pruefliste.h"

#include "daten/speicher.h"

#include <QtTest>

using namespace tz;

namespace {

Startbuchstand startbuch(int punkte)
{
    Startbuchstand s;
    s.turnierart = "Standard";
    s.startgruppe = "Hauptgruppe";
    s.startklasse = "C";
    s.punkte = punkte;
    s.platzierungen = 1;
    return s;
}

Turnier turnier(int id)
{
    Turnier t;
    t.id = id;
    t.taenze = {"Tango"};
    t.wertungsrichterIds = {1};
    Meldung m;
    m.starterId = 5;
    m.startnummer = 11;
    t.meldungen = {m};
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = {11};
    r.taenze = t.taenze;
    t.runden = {r};
    return t;
}

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "probe";
    Wertungsrichter w;
    w.id = 1;
    w.kennung = "A";
    v.wertungsrichter = {w};
    Starter s;
    s.id = 5;
    s.startbuch = {startbuch(10)};
    v.starter = {s};
    v.turniere = {turnier(1), turnier(2)};
    return v;
}

GesicherteEingabe gesichertesTurnier(const Turnier &t)
{
    GesicherteEingabe e;
    e.veranstaltung = QStringLiteral("probe");
    e.bereich = QStringLiteral("turnier:%1").arg(t.id);
    e.stand = turnierNachJson(t);
    return e;
}

} // namespace

class TestPruefliste : public QObject {
    Q_OBJECT
private slots:
    // Ein Check-in für zwei Turniere wird zu zwei Buchungen; das vorgelegte Startbuch darf nur in der ersten stehen.
    void startbuchNurInDerErstenBuchung()
    {
        Checkinbuchung b;
        b.kennung = "probe";
        b.zeitpunkt = "2027-01-02T10:00:00";
        b.starterId = 5;
        b.startbuch = {startbuch(20)};
        for (const int id : {1, 2}) {
            Checkinbuchung::Eintrag x;
            x.turnierId = id;
            b.eintraege.push_back(x);
        }
        GesicherteEingabe e;
        e.bereich = QStringLiteral("checkin");
        e.stand = QJsonObject{{QStringLiteral("buchungen"), QJsonArray{checkinbuchungNachJson(b)}}};
        const Checkinnachtrag n = offeneCheckins(veranstaltung(), e);
        QCOMPARE(n.hindernisse, QStringList());
        QCOMPARE(n.buchungen.size(), 2);
        QCOMPARE(n.buchungen[0].startbuch, std::vector<Startbuchstand>{startbuch(20)});
        QCOMPARE(n.buchungen[0].startbuchVorher, std::vector<Startbuchstand>{startbuch(10)});
        QCOMPARE(n.buchungen[0].eintraege.front().turnierId, 1);
        QVERIFY(n.buchungen[1].startbuch.empty());
        QVERIFY(n.buchungen[1].startbuchVorher.empty());
        QCOMPARE(n.buchungen[1].eintraege.front().turnierId, 2);
    }

    void verlustJeArtDerWertung_data()
    {
        QTest::addColumn<int>("art");
        QTest::newRow("Einzelwertung") << 0;
        QTest::newRow("Kreuzsumme") << 1;
        QTest::newRow("absolute Wertung") << 2;
    }
    void verlustJeArtDerWertung()
    {
        QFETCH(int, art);
        Veranstaltung mit = veranstaltung();
        const Veranstaltung ohne = mit;
        Runde &r = mit.turniere[0].runden[0];
        if (art == 0) {
            r.wertungen = {{{1}}};
        } else if (art == 1) {
            r.kreuzsummen = {3};
        } else {
            AjsEintrag a;
            a.startnummer = 11;
            a.wertungsrichterId = 1;
            a.wert1 = 80;
            r.verfahren = Wertungsverfahren::Ajs;
            r.ajs.wertungen = {a};
        }
        QCOMPARE(prueflisteVerlust(mit, gesichertesTurnier(ohne.turniere[0])), QStringList{QStringLiteral("Wertungen in „Endrunde“")});
        QCOMPARE(prueflisteVerlust(ohne, gesichertesTurnier(mit.turniere[0])), QStringList());
        QCOMPARE(prueflisteVerlust(mit, gesichertesTurnier(mit.turniere[0])), QStringList());
    }

    void gesperrtesTurnierBleibt()
    {
        Veranstaltung v = veranstaltung();
        Turnier t = v.turniere[0];
        t.titel = "gesichert";
        QString fehler;
        QVERIFY(!wendeGesicherteEingabeAn(v, gesichertesTurnier(t), {1}, &fehler));
        QCOMPARE(fehler, QStringLiteral("Das Turnier wird gerade an einem anderen Rechner bearbeitet."));
        QCOMPARE(v.turniere[0].titel, std::string());
        QVERIFY(wendeGesicherteEingabeAn(v, gesichertesTurnier(t), {2}, &fehler));
        QCOMPARE(v.turniere[0].titel, std::string("gesichert"));
    }
};

QTEST_GUILESS_MAIN(TestPruefliste)
#include "tst_pruefliste.moc"
