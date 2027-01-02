// Oberflächentest der AJS-Erfassung (ajsdialog.h): genau die Eingabefolge, die
// früher abstürzte – Tippen in die Erfassung baute die Tabelle aus dem Slot
// heraus neu auf und griff danach auf das gelöschte Item zu.
#include "ajsdialog.h"
#include "kern/ajs.h"
#include "kern/ajsskating.h"
#include "kern/stammdaten.h"
#include "kern/rundenablauf.h"
#include "../../tests/testregelwerk.h"

#include <QLabel>
#include <QCheckBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QComboBox>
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
    // Prüfrunde 2026-12-31, TAF-3: Ohne Redance und ohne Begründung legt der Dialog das Halbfinale nicht an.
    void setzlisteMitGleichstand()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *taf = findeRegelwerk(Verband::TAF, "2027");
        QVERIFY(taf);
        const Wettbewerbsart *art = taf->wettbewerbsart("Breaking Solo Girl");
        QVERIFY(art);
        Veranstaltung v;
        v.regelwerk.taf = "2027";
        Turnier t;
        t.id = 1;
        t.wettbewerbsart = art->name;
        t.turnierart = art->turnierarten.front().name;
        t.turnierform = art->turnierformen.front().kuerzel;
        t.startgruppe = art->startgruppen.empty() ? "" : art->startgruppen.back();
        t.startklasse = art->startklassen.empty() ? "" : art->startklassen.back();
        t.taenze = art->taenzeFuer(t.turnierart, t.startklasse, t.startgruppe);
        for (int i = 1; i <= 3; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, static_cast<char>('A' + i - 1));
            v.wertungsrichter.push_back(w);
            t.wertungsrichterIds.push_back(i);
        }
        for (int i = 1; i <= 8; ++i) {
            Meldung m;
            m.starterId = m.startnummer = i;
            m.anwesenheit = Anwesenheit::Anwesend;
            t.meldungen.push_back(m);
        }
        std::string f;
        QVERIFY2(legeErsteRundeAn(t, false, *taf, &f), f.c_str());
        for (int nr = 1; nr <= 8; ++nr)
            for (int id = 1; id <= 3; ++id)
                setzeAjsWerte(t.runden[0].ajs, 0, nr, id, {nr <= 2 ? 1000 : 1000 - 100 * nr, nr <= 2 ? 400 : nr == 3 ? 300 : nr == 4 ? 200 : 50});
        v.turniere.push_back(t);
        AjsRundenDialog d(v, v.turniere[0], 0, *taf);
        QVERIFY(!d.legeFolgerundeAn(4));
        QCOMPARE(d.turnier().runden.size(), std::size_t(1));
        // Testmodus: geht weiter, aber mit Vermerk.
        QVERIFY(d.legeFolgerundeAn(4, 1));
        QCOMPARE(d.turnier().runden.size(), std::size_t(2));
        QVERIFY(!d.turnier().runden[0].schnittBegruendung.empty());
        const auto vermerke = d.vermerke();
        QVERIFY(std::any_of(vermerke.begin(), vermerke.end(), [](const std::string &x) { return x.find("Ohne Redance") != std::string::npos; }));
    }

    // Prüfrunde 3, WC3-1: „Alle weiter“ gilt nur, wenn das Anlegen es auch annimmt.
    void alleNurBeiGleichstandAnDerGrenze()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        for (const bool ander : {true, false}) { // gleich ab Platz 6: an der Grenze, oder dahinter bei 5 verlangten Paaren
            Veranstaltung v = beispiel();
            Turnier &t = v.turniere[0];
            t.wertungsrichterIds.resize(3);
            t.runden[0].zuQualifizieren = ander ? 6 : 5;
            normalisiere(t);
            QVERIFY(stelleRundeAufAjsUm(t, 0, *wdsf));
            for (int tanz = 0; tanz < static_cast<int>(t.taenze.size()); ++tanz)
                for (int i = 0; i < 8; ++i)
                    for (int id : t.wertungsrichterIds)
                        setzeAjsWerte(t.runden[0].ajs, tanz, 201 + i, id,
                                      std::vector<int>(ajsSpalten(t.runden[0].ajs, tanz).size(), i < 5 ? 900 - 10 * i : ander && i == 4 + id ? 750 : 700));
            AjsRundenDialog d(v, t, 0, *wdsf);
            QVERIFY(d.legeFolgerundeAn(6, 1));
            QCOMPARE(d.turnier().runden.size(), std::size_t(2));
            QCOMPARE(d.turnier().runden[1].startnummern.size(), std::size_t(ander ? 8 : 5));
        }
    }

    // Eine Disqualifikation verschwindet nur mit Begründung; der Vermerk nennt den alten und den neuen Stand.
    void disqualifikationNurMitBegruendung()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, nullptr, "3.0"));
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
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, nullptr, "3.0"));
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
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, nullptr, "3.0"));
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
        // Rückmeldung vom 2027-01-01: Den Abzug der Chairperson kennt kein Regelwerk, er steht nicht zur Wahl.
        for (const QComboBox *c : d.findChildren<QComboBox *>())
            QVERIFY(c->findText(QStringLiteral("Abzüge"), Qt::MatchStartsWith) < 0);
        d.reject(); // alles gespeichert: keine Rückfrage
        QVERIFY(!d.isVisible() && gefragt == 0);
    }

    // Reiter „Festlegung“: Jede Wahl in der Maske kommt in der Runde an, das bloße Füllen ändert nichts.
    void festlegungUeberDieMaske()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, nullptr, "3.0"));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf, nullptr, AjsDialogSeite::Festlegung);
        QVERIFY(d.vermerke().empty());
        const auto ajs = [&d]() -> const AjsRunde & { return d.turnier().runden[0].ajs; };
        const auto waehle = [](QComboBox *c, int i) {
            c->setCurrentIndex(i);
            emit c->activated(i);
        };
        QComboBox *toleranz = nullptr;
        for (QComboBox *c : d.findChildren<QComboBox *>())
            if (c->objectName().isEmpty() && c->findData(100) >= 0 && c->findData(0) == 0)
                toleranz = c;
        QVERIFY(toleranz);
        waehle(toleranz, toleranz->findData(100));
        QCOMPARE(ajs().toleranz, 100);

        QTableWidget *gruppen = nullptr;
        for (QTableWidget *x : d.findChildren<QTableWidget *>())
            if (qobject_cast<QComboBox *>(x->cellWidget(0, 1)))
                gruppen = x;
        QVERIFY(gruppen && gruppen->rowCount() == 8);
        waehle(qobject_cast<QComboBox *>(gruppen->cellWidget(0, 1)), 0); // „–“
        QCOMPARE(ajsGruppeVon(ajs(), 1), -1);
        for (QPushButton *k : d.findChildren<QPushButton *>())
            if (k->text() == QStringLiteral("Abwechselnd vorschlagen"))
                k->click();
        QVERIFY(ajsGruppeVon(ajs(), 1) >= 0);
        qobject_cast<QCheckBox *>(gruppen->cellWidget(1, 2))->click();
        QVERIFY(ajsAusgefallen(ajs(), 2) && !ajsAusgefallen(ajs(), 1));
        QVERIFY(d.vermerke().back().find("ausgefallen") != std::string::npos);
        QVERIFY(!d.festlegungStand()->text().isEmpty());

        auto *fassung = d.findChild<QComboBox *>(QStringLiteral("ajsFassung"));
        QVERIFY(fassung && fassung->count() > 1);
        const int andere = fassung->currentIndex() == 0 ? 1 : 0;
        const std::string neu = fassung->itemData(andere).toString().toStdString();
        waehle(fassung, andere);
        QCOMPARE(ajs().regeln.fassung, neu);
    }

    // AJS mit Kreuzen: Die Zahl der Kreuze wirkt sofort; das Füllen der Maske gilt nicht als Änderung.
    void kreuzeUeberDieMaske()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        v.turniere[0].runden[0].zuQualifizieren = 6;
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        QVERIFY(ajsMitSkating(v.turniere[0].runden[0].ajs.regeln));
        for (int id : v.turniere[0].wertungsrichterIds) // sonst stünde bei einer Änderung kein Vermerk
            setzeAjsWerte(v.turniere[0].runden[0].ajs, 0, 201, id, std::vector<int>(ajsSpalten(v.turniere[0].runden[0].ajs, 0).size(), 800));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        auto *kreuze = d.findChild<QSpinBox *>(QStringLiteral("ajsKreuze"));
        QVERIFY(kreuze);
        QCOMPARE(kreuze->value(), 6);
        QVERIFY(d.vermerke().empty());
        kreuze->setValue(5);
        QCOMPARE(d.turnier().runden[0].zuQualifizieren, 5);
        QCOMPARE(d.vermerke().size(), std::size_t(1));
    }

    void tippenOhneAbsturz()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf && wdsf->regeln.ajs.vorhanden);
        Veranstaltung v = beispiel();
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf, nullptr, "3.0"));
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
        // Leeren einer Zelle
        d.tippe(4, 1, QString());
        QCOMPARE(ajsWertung(d.turnier().runden[0].ajs, 0, 205, 1)->wert1, -1);
    }

    // AJS 24, Halbfinale: Fassung und Zahl der Werte wählbar, Gleichstand an der Grenze entscheidet der Wertungsrichter.
    void skatingGrenze()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        v.turniere[0].wertungsrichterIds.pop_back(); // ungerade
        v.turniere[0].runden[0].zuQualifizieren = 6;
        normalisiere(v.turniere[0]);
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        const auto runde = [&d]() -> const Runde & { return d.turnier().runden[0]; };
        QCOMPARE(runde().ajs.regeln.fassung, std::string("24"));
        QCOMPARE(runde().ajs.kriterien, 1); // World Open, Halbfinale
        QVERIFY(d.setzeFassung("3.0") && runde().ajs.regeln.verfahren == "ajs-3");
        QVERIFY(d.setzeFassung("24"));
        d.setzeKriterien(2);
        QCOMPARE(runde().ajs.kriterien, 2);
        QVERIFY(QString::fromStdString(d.vermerke().back()).contains(QStringLiteral("abweichend von der Vorgabe 1")));
        d.waehleZettel(1, 0);
        QCOMPARE(d.erfassung()->columnCount(), 3);
        QCOMPARE(d.erfassung()->horizontalHeaderItem(1)->text(), QStringLiteral("TQ+PS"));
        // Platz 6 und 7 gleich in der ersten Spalte, die zweite ist eindeutig.
        const int erste[] = {90, 89, 88, 87, 86, 85, 85, 80};
        for (int z = 0; z < 8; ++z) {
            d.tippe(z, 1, QString::number(erste[z]));
            d.tippe(z, 2, QString::number(90 - z));
        }
        QCOMPARE(d.erfassung()->item(5, 1)->text(), QStringLiteral("8,5"));
        QCOMPARE(d.erfassung()->item(0, 2)->text(), QStringLiteral("9,0"));
        d.tippe(0, 1, QStringLiteral("875")); // kein Zehntelwert
        QVERIFY(!d.erfassung()->item(0, 1)->toolTip().isEmpty());
        QCOMPARE(ajsWert(ajsWertung(runde().ajs, 0, 201, 1), 0), 900);
        d.tippe(0, 1, QStringLiteral("9,0"));
        QCOMPARE(ajsUnklareWerte(d.turnier(), runde(), 1, 0).size(), std::size_t(1));
        QVERIFY(d.fortschritt()->text().startsWith(QStringLiteral("0 von"))); // ausgefüllt, aber nicht entschieden
        QVERIFY(!d.waehleAnGrenze(0, {201}));
        QVERIFY(d.waehleAnGrenze(0, {207}));
        QCOMPARE(ajsWert(ajsWertung(runde().ajs, 0, 207, 1), 0), 860);
        QCOMPARE(ajsWert(ajsWertung(runde().ajs, 0, 206, 1), 0), 850);
        QVERIFY(ajsUnklareWerte(d.turnier(), runde(), 1, 0).empty());
        d.zeigeErfassungsstand();
        // Mit Wertungen steht die Fassung fest.
        QVERIFY(!d.setzeFassung("3.0"));
        d.setzeKriterien(4);
        QCOMPARE(runde().ajs.kriterien, 2);
    }

    // AJS 24, Finale: kein Wert doppelt; der Solotanz hat vier Spalten.
    void skatingFinale()
    {
        meldeTestRegelwerkeAn();
        const Regelwerk *wdsf = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(wdsf);
        Veranstaltung v = beispiel();
        v.turniere[0].runden[0].art = Rundenart::Endrunde;
        QVERIFY(stelleRundeAufAjsUm(v.turniere[0], 0, *wdsf));
        AjsRundenDialog d(v, v.turniere[0], 0, *wdsf);
        const AjsRunde &a = d.turnier().runden[0].ajs;
        d.waehleZettel(1, 1);
        QCOMPARE(d.erfassung()->columnCount(), 5);
        d.waehleZettel(1, 0);
        QCOMPARE(d.erfassung()->columnCount(), 3);
        d.tippe(0, 1, QStringLiteral("90"));
        d.tippe(1, 1, QStringLiteral("90"));
        QVERIFY(d.erfassung()->item(1, 1)->toolTip().contains(QStringLiteral("201")));
        QCOMPARE(ajsWert(ajsWertung(a, 0, 202, 1), 0), -1);
        d.tippe(1, 2, QStringLiteral("90")); // anderes Kriterium, dort ist der Wert frei
        QCOMPARE(ajsWert(ajsWertung(a, 0, 202, 1), 1), 900);
        // Wird der erste geändert, gilt der zweite von selbst.
        d.tippe(0, 1, QStringLiteral("91"));
        QCOMPARE(ajsWert(ajsWertung(a, 0, 202, 1), 0), 900);
        QVERIFY(d.erfassung()->item(1, 1)->toolTip().isEmpty());
        // Weit neben den übrigen: Hinweis, der Wert gilt trotzdem.
        d.tippe(2, 1, QStringLiteral("89"));
        d.tippe(3, 1, QStringLiteral("2"));
        QVERIFY(d.erfassungStand()->text().contains(QStringLiteral("Nr. 204")));
        QCOMPARE(ajsWert(ajsWertung(a, 0, 204, 1), 0), 200);
    }
};

QTEST_MAIN(TstAjsDialog)
#include "tst_ajsdialog.moc"
