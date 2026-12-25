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
    // Eine Disqualifikation verschwindet nur mit Begründung; der Vermerk nennt den alten und den neuen Stand.
    void disqualifikationNurMitBegruendung()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        QVERIFY(d.markiereAusfall(202, 0, Ausfallart::Disqualifikation, "Lift"));
        QVERIFY(!d.hebeAusfallAuf(202));
        QVERIFY(!d.markiereAusfall(202, 0, Ausfallart::Aufgabe));
        QCOMPARE(d.turnier().runden[0].ausfaelle[0].art, Ausfallart::Disqualifikation);
        QVERIFY(d.markiereAusfall(202, 1, Ausfallart::Aufgabe, "Verwechslung"));
        QVERIFY(d.vermerke().back().find("Lift") != std::string::npos && d.vermerke().back().find("Verwechslung") != std::string::npos);
        QVERIFY(d.hebeAusfallAuf(202));
        QVERIFY(d.turnier().runden[0].ausfaelle.empty());
    }

    // Papierzettel nur mit der Tastatur: Eingabetaste übernimmt, geht weiter und öffnet den nächsten offenen Zettel.
    void nurMitTastatur()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        d.setzeToleranz(100);
        d.waehleZettel(1, 0);
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        d.activateWindow();
        d.erfassung()->setCurrentCell(0, 1);
        d.erfassung()->setFocus();
        auto tippe = [&d](const char *zahl) {
            for (const char *c = zahl; *c; ++c) // die erste Ziffer öffnet das Eingabefeld, die übrigen gehen hinein
                QTest::keyClick(d.focusWidget(), *c);
            QTest::keyClick(d.focusWidget(), Qt::Key_Enter, Qt::KeypadModifier);
            QCoreApplication::processEvents(); // Qt übernimmt die Eingabe eingereiht
        };
        for (int z = 0; z < 8; ++z) {
            QCOMPARE(d.erfassung()->currentRow(), z);
            if (z == 2) { // unzulässig: bleibt stehen
                tippe("830");
                QCOMPARE(d.erfassung()->currentRow(), z);
                QVERIFY(!ajsWertung(d.turnier().runden[0].ajs, 0, 203, 1));
            }
            tippe("875");
        }
        const AjsRunde &a = d.turnier().runden[0].ajs;
        for (int z = 0; z < 8; ++z)
            QCOMPARE(ajsWertung(a, 0, 201 + z, 1)->wert1, 875);
        QVERIFY(d.isVisible()); // die Eingabetaste schließt den Dialog nicht
        QCOMPARE(d.erfassung()->currentRow(), 0);
        QVERIFY(d.fortschritt()->text().contains(QStringLiteral("1 von 40")) && d.fortschritt()->text().contains(QStringLiteral("✓")));
        tippe("9"); // zweiter Tanz desselben Wertungsrichters, wie auf dem Papier
        QVERIFY(ajsWertung(a, 1, 201, 1));
        // Lücke: am Ende des Zettels geht es zum fehlenden Feld.
        d.erfassung()->setCurrentCell(7, 1);
        tippe("9");
        QCOMPARE(d.erfassung()->currentRow(), 1);
        // Esc verwirft Erfasstes nur nach Rückfrage.
        int gefragt = 0;
        d.setzeRueckfrage([&gefragt] { return ++gefragt > 1; });
        d.reject();
        QVERIFY(d.isVisible());
        d.reject();
        QVERIFY(!d.isVisible() && gefragt == 2);
    }

    // Unzulässige Werte gelten nie als ausgefüllt; jeder gültige Wert ist sofort gespeichert.
    void rotesFeldUndSofortspeicher()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        int gespeichert = 0, gefragt = 0;
        d.setzeSofortspeicher([&](const AjsRunde &, int, int, int) { return ++gespeichert > 0; });
        d.setzeRueckfrage([&gefragt] { return ++gefragt > 0; });
        d.show();
        QVERIFY(QTest::qWaitForWindowExposed(&d));
        d.waehleZettel(1, 0);
        for (int z = 0; z < 8; ++z)
            d.tippe(z, 1, QStringLiteral("875"));
        QCOMPARE(gespeichert, 8);
        d.tippe(3, 1, QStringLiteral("830"));
        QCOMPARE(gespeichert, 8);
        d.erfassung()->setCurrentCell(7, 1);
        QTest::keyClick(d.erfassung(), Qt::Key_PageDown); // hält am roten Feld
        QCOMPARE(d.erfassung()->currentRow(), 3);
        d.erfassung()->setCurrentCell(7, 1);
        d.accept();
        QVERIFY(d.isVisible() && d.erfassung()->currentRow() == 3);
        d.tippe(3, 1, QStringLiteral("825"));
        // Abzug: Umformung sichtbar, mehrdeutige Eingabe abgelehnt, der Grund bleibt beim Ändern der Punkte.
        d.waehleZettel(-1, 0);
        d.tippe(2, 2, QStringLiteral("Hebefigur"));
        d.tippe(2, 1, QStringLiteral("05"));
        QCOMPARE(ajsAbzug(d.turnier().runden[0].ajs, 0, 203), 0);
        d.tippe(2, 1, QStringLiteral("0,5"));
        QCOMPARE(d.erfassung()->item(2, 1)->text(), QStringLiteral("0,50"));
        d.tippe(2, 1, QStringLiteral("1"));
        QCOMPARE(d.turnier().runden[0].ajs.abzuege.front().grund, std::string("Hebefigur"));
        d.reject(); // alles gespeichert: keine Rückfrage
        QVERIFY(!d.isVisible() && gefragt == 0);
    }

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
