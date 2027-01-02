// Vermerke zu einzelnen Paaren einer Runde (src/kern/rundenvermerk.*): Die Texte stehen so im Turnierbericht.
// Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "kern/rundenvermerk.h"
#include "kern/trickbegrenzung.h"

#include <QtTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    Turnier t;
    t.id = 1;
    t.datum = "2027-03-06";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.wertungsrichterIds = {1, 2, 3, 4, 5};
    t.ablauf.runde = 0;
    for (int i = 0; i < 8; ++i) {
        Starter s;
        s.id = i + 1;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 100 + i;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    legeErsteRundeAn(v.turniere[0], false);
    return v;
}

} // namespace

class TstRundenvermerk : public QObject {
    Q_OBJECT
private slots:
    void ausfallInWorten()
    {
        const Veranstaltung v = veranstaltung();
        const Turnier &t = v.turniere[0];
        const Runde &r = t.runden[0];
        QCOMPARE(ausfalltext(t, r, {101, 1, Ausfallart::Verletzung, false, "Knie"}), std::string("Verletzung ab Tango (Knie)"));
        QCOMPARE(ausfalltext(t, r, {101, 0, Ausfallart::NichtAngetreten, true, ""}), std::string("nicht angetreten ab Langsamer Walzer, entschuldigt"));
        QCOMPARE(ausfalltext(t, r, {101, -1, Ausfallart::Aufgabe, false, ""}), std::string("Aufgabe ab Langsamer Walzer"));
        QCOMPARE(ausfalltext(t, r, {101, 2, Ausfallart::Disqualifikation, false, "x"}), std::string("Disqualifikation nach der Runde (x)"));
    }

    void ausfallErsetzen()
    {
        Veranstaltung v = veranstaltung();
        const Turnier &t = v.turniere[0];
        Runde &r = v.turniere[0].runden[0];
        QVERIFY(!vermerkterAusfall(r, 101));
        const Rundenausfall alt{101, 1, Ausfallart::Aufgabe, false, ""}, neu{101, 0, Ausfallart::Disqualifikation, false, "grob"};
        setzeAusfall(r, alt);
        setzeAusfall(r, {102, 0, Ausfallart::NichtAngetreten, false, ""});
        QVERIFY(vermerkterAusfall(r, 101) && gleicherAusfall(*vermerkterAusfall(r, 101), alt));
        for (const Rundenausfall &x : {Rundenausfall{101, 0, Ausfallart::Aufgabe, false, ""}, Rundenausfall{101, 1, Ausfallart::Verletzung, false, ""},
                                       Rundenausfall{101, 1, Ausfallart::Aufgabe, true, ""}, Rundenausfall{101, 1, Ausfallart::Aufgabe, false, "y"}})
            QVERIFY(!gleicherAusfall(alt, x));
        QCOMPARE(ausfallErsetzt(t, r, alt, neu),
                 std::string("Vorrunde, Nr. 101: Vermerk „Aufgabe ab Tango“ ersetzt durch „Disqualifikation ab Langsamer Walzer (grob)“."));
        setzeAusfall(r, neu);
        QCOMPARE(r.ausfaelle.size(), std::size_t(2)); // je Startnummer höchstens einer
        QCOMPARE(r.ausfaelle.front().startnummer, 102);
        QVERIFY(gleicherAusfall(r.ausfaelle.back(), neu));
    }

    void schrittbegrenzung()
    {
        Veranstaltung v = veranstaltung();
        const Turnier &t = v.turniere[0];
        Runde &r = v.turniere[0].runden[0];
        QCOMPARE(vermerkeSchritt(v, t, r, 103, false), std::string("Nr. 103: Verwarnung wegen Schrittbegrenzung (TSO F I 10)"));
        QCOMPARE(vermerkeSchritt(v, t, r, 103, true), std::string("Nr. 103: Disqualifikation wegen Schrittbegrenzung (TSO F I 10)"));
        QCOMPARE(r.schrittvermerke.size(), std::size_t(1)); // ersetzt
        QVERIFY(r.schrittvermerke.front().disqualifikation);
        QCOMPARE(nimmSchrittvermerkZurueck(r, 103), std::string("Nr. 103: Vermerk wegen Schrittbegrenzung zurückgenommen"));
        QVERIFY(r.schrittvermerke.empty());
    }

    void trickbegrenzung()
    {
        Veranstaltung v = veranstaltung();
        Turnier &t = v.turniere[0];
        QCOMPARE(vermerkeTrick(t, 0, 104, true), std::string("Vorrunde, Nr. 104: Disqualifikation wegen Trickbegrenzung (TSO G I 8.3.1)"));
        QVERIFY(t.runden[0].trickvermerke.size() == 1 && t.runden[0].trickvermerke[0].disqualifikation);
        // In der Probe gibt es nur die Verwarnung.
        QCOMPARE(vermerkeTrick(t, kTrickProbe, 104, true), std::string("Probe, Nr. 104: Verwarnung wegen Trickbegrenzung (TSO G I 8.3.1)"));
        QCOMPARE(nimmTrickvermerkZurueck(t, 0, 104), std::string("Vorrunde, Nr. 104: Vermerk wegen Trickbegrenzung zurückgenommen"));
        QVERIFY(t.runden[0].trickvermerke.empty());
    }

    void verwarnung()
    {
        Veranstaltung v = veranstaltung();
        Runde &r = v.turniere[0].runden[0];
        QCOMPARE(vermerkeVerwarnung(r, {105, "Hebefigur"}), std::string("Nr. 105: Verwarnung (Hebefigur)"));
        QVERIFY(r.verwarnungen.size() == 1 && r.verwarnungen[0].startnummer == 105 && r.verwarnungen[0].grund == "Hebefigur");
    }
};

QTEST_APPLESS_MAIN(TstRundenvermerk)
#include "tst_rundenvermerk.moc"
