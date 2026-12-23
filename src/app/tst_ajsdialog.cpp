// Oberflächentest der AJS-Erfassung (ajsdialog.h): genau die Eingabefolge, die
// früher abstürzte – Tippen in die Erfassung baute die Tabelle aus dem Slot
// heraus neu auf und griff danach auf das gelöschte Item zu.
#include "ajsdialog.h"
#include "kern/ajs.h"
#include "kern/stammdaten.h"
#include "../../tests/testregelwerk.h"

#include <QLabel>
#include <QTableWidget>
#include <QtTest>

using namespace tz;

class TstAjsDialog : public QObject {
    Q_OBJECT

    static Veranstaltung beispiel()
    {
        Veranstaltung v;
        v.titel = "AJS-Dialogtest (erfunden)";
        v.regelwerk.wdsf = "2027";
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF World Open";
        t.startgruppe = "Adult";
        t.taenze = {"Langsamer Walzer", "Tango", "Wiener Walzer", "Slowfox", "Quickstep"};
        for (int i = 1; i <= 8; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, static_cast<char>('A' + i - 1));
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(i);
        }
        Runde r;
        r.art = Rundenart::Zwischenrunde;
        for (int i = 0; i < 8; ++i) {
            Meldung m;
            m.starterId = i + 1;
            m.startnummer = 201 + i;
            t.meldungen.push_back(m);
            r.startnummern.push_back(m.startnummer);
        }
        t.runden.push_back(r);
        normalisiere(t);
        v.turniere.push_back(t);
        return v;
    }

private slots:
    void tippenOhneAbsturz()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        d.setzeToleranz(100);
        d.waehleZettel(1, 0);
        QCOMPARE(d.erfassung()->rowCount(), 8);
        // unzulässig, dann gültig, dann Tippfolge über alle Zeilen (auch zweimal dieselbe Zelle)
        d.tippe(0, 1, QStringLiteral("830"));
        QVERIFY(d.erfassungStand()->text().contains(QStringLiteral("Raster")));
        QVERIFY(!ajsWertung(d.turnier().runden[0].ajs, 0, 201, 1));
        d.tippe(0, 1, QStringLiteral("875"));
        QCOMPARE(d.erfassung()->item(0, 1)->text(), QStringLiteral("8,75"));
        d.tippe(0, 1, QStringLiteral("9"));
        for (int z = 1; z < 8; ++z)
            d.tippe(z, 1, QString::number(700 + 25 * z));
        QCOMPARE(ajsWertung(d.turnier().runden[0].ajs, 0, 201, 1)->wert1, 900);
        QCOMPARE(ajsWertung(d.turnier().runden[0].ajs, 0, 208, 1)->wert1, 875);
        QVERIFY(d.erfassungStand()->text().contains(QStringLiteral("vollständig")));
        QCOMPARE(d.erfassung()->currentRow(), 7);
        // Zettelwechsel baut die Tabelle neu auf; Werte stehen danach drin
        d.waehleZettel(2, 0);
        d.waehleZettel(1, 0);
        QCOMPARE(d.erfassung()->item(3, 1)->text(), QStringLiteral("7,75"));
        // Abzug und Leeren einer Zelle
        d.waehleZettel(-1, 0);
        d.tippe(2, 1, QStringLiteral("0,5"));
        QCOMPARE(ajsAbzug(d.turnier().runden[0].ajs, 0, 203), 500);
        d.waehleZettel(1, 0);
        d.tippe(4, 1, QString());
        QCOMPARE(ajsWertung(d.turnier().runden[0].ajs, 0, 205, 1)->wert1, -1);
    }
};

QTEST_MAIN(TstAjsDialog)
#include "tst_ajsdialog.moc"
