// Ausfall und Ersatz eines Wertungsrichters in Worten (gerichtstext.h). Alle Daten sind erfunden.
#include "testregelwerk.h"
#include "gerichtstext.h"
#include "sprache.h"
#include "kern/ablauf.h"
#include "kern/gerichtswechsel.h"
#include "kern/stammdaten.h"

#include <QtTest>

using namespace tz;

namespace {

Veranstaltung veranstaltung(int wr)
{
    Veranstaltung v;
    Turnier t;
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "D";
    t.turnierform = "Offenes Turnier";
    t.taenze = {"Langsamer Walzer", "Tango"};
    t.ablauf.runde = 0;
    for (int i = 0; i < wr + 1; ++i) { // einer in Reserve
        Wertungsrichter w;
        w.id = i + 1;
        w.kennung = wrKennung(i);
        w.name = "WR " + w.kennung;
        v.wertungsrichter.push_back(w);
        if (i < wr)
            t.wertungsrichterIds.push_back(w.id);
    }
    for (int i = 0; i < 8; ++i) {
        Starter s;
        s.id = i + 1;
        v.starter.push_back(s);
        Meldung m;
        m.starterId = s.id;
        m.startnummer = 11 + i;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
    }
    v.turniere.push_back(t);
    return v;
}

} // namespace

class TstGerichtstext : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void abWannDerWechselGilt()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QCOMPARE(Gerichtstext(v, t).wechsel(), QString()); // noch keine Runde
        QVERIFY(legeErsteRundeAn(t, false));
        QCOMPARE(Gerichtstext(v, t).wechsel(true), QStringLiteral("Der Wechsel gilt ab dieser Runde (Vorrunde).\nSchon gedruckte Zettel neu drucken; Digis übernehmen den Wechsel von selbst."));
        t.runden[0].wertungen[0][0][0] = 1;
        QCOMPARE(Gerichtstext(v, t).wechsel(true), QStringLiteral("Der Wechsel gilt schon in der laufenden Runde (Vorrunde): Sie wird ohne den Ausgefallenen zu Ende gewertet."));
        QCOMPARE(Gerichtstext(v, t).wechsel(), QStringLiteral("Der Wechsel gilt ab der nächsten Runde; die laufende Runde (Vorrunde) wird mit A, B, C, D, E zu Ende gewertet."));
        v.wertungsrichter[1].kennung.clear(); // ohne Kennung: der Buchstabe im Gericht und der Name
        QVERIFY(Gerichtstext(v, t).wechsel().contains(QStringLiteral("mit A, B WR B, C,")));
        v.wertungsrichter[1].kennung = "B";
        QVERIFY(!letzteRunde(t));
        t.runden[0].phasentyp = Phasentyp::Platzierung;
        QVERIFY(letzteRunde(t));
        QVERIFY(Gerichtstext(v, t).wechsel().endsWith(QStringLiteral(" ist die letzte; sie wird mit A, B, C, D, E zu Ende gewertet.")));
        t.runden.push_back(t.runden[0]);
        QVERIFY(!letzteRunde(t));
    }

    void letzterWechsel()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        QCOMPARE(Gerichtstext(v, t).zuletzt(), QString());
        t.runden[0].wertungen[0][0][0] = 1;
        QVERIFY(nimmWertungsrichterHeraus(t, 2));
        QCOMPARE(Gerichtstext(v, t).zuletzt(), QStringLiteral("Zuletzt geändert: B WR B fällt aus, ohne Ersatz (ab: nächste Runde)."));
    }

    void mitWeniger()
    {
        const Veranstaltung v = veranstaltung(5);
        const Gerichtstext g(v, v.turniere[0]);
        QCOMPARE(g.weiterOhne(2, 5), QStringLiteral("Ausweg: Ersatzwertungsrichter einsetzen. Steht keiner bereit, nur vermerken; über den Fortgang entscheidet die Turnierleitung."));
        QCOMPARE(g.weiterOhne(5, 5), QString());
        QCOMPARE(g.weiterOhne(3, 5), QStringLiteral("Danach werten nur noch 3 statt 5: nur mit Genehmigung (D 8.1.8)"));
        QCOMPARE(g.weiterOhne(4, 5), QStringLiteral("Danach werten nur noch 4: gerade Zahl (D 8.1.8)"));
    }

    void wasGestrichenWird()
    {
        Veranstaltung v = veranstaltung(5);
        Turnier &t = v.turniere[0];
        QVERIFY(legeErsteRundeAn(t, false));
        const QString ende = QStringLiteral("\nZurücknehmen geht, solange die Runde nicht ausgewertet ist.");
        const QString leer = QStringLiteral("Die laufende Runde wird ohne ihn zu Ende gewertet; erfasst ist von ihm dort noch nichts. Digis der übrigen werten weiter.");
        QCOMPARE(Gerichtstext(v, t).streichung(3), leer + ende);
        t.runden[0].wertungen[0][0][2] = 1;
        QCOMPARE(Gerichtstext(v, t).streichung(3),
                 QStringLiteral("Seine Wertungen der laufenden Runde werden gestrichen, sie wird ohne ihn zu Ende gewertet. Digis der übrigen werten weiter.") + ende);
        QCOMPARE(Gerichtstext(v, t).streichung(4), leer + ende);
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        QVERIFY(Gerichtstext(v, t).streichung(4).contains(QStringLiteral("\nDie Kreuzsummen enthalten seine Kreuze: Sie werden geleert")));
        t.runden[0].maske = Eingabemaske::Summenzettel;
        QVERIFY(!Gerichtstext(v, t).streichung(4).contains(QStringLiteral("Kreuzsummen")));
    }
};

QTEST_GUILESS_MAIN(TstGerichtstext)
#include "tst_gerichtstext.moc"
