// Bericht nach einer Übernahme aus ESV oder WDSF: eine Zeile je Punkt, Einzelheiten auf Wunsch.
#include "importbericht.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTest>

using namespace tz;

class TstImportbericht : public QObject {
    Q_OBJECT
private slots:
    void hinweiseWerdenZusammengefasst()
    {
        // Gleichlautende einmal, wenige direkt
        const QList<Importpunkt> wenige = punkteAusHinweisen({"A", "A", "A", "A", "B"});
        QVERIFY(wenige.size() == 2 && wenige[0].text == "A" && wenige[1].text == "B" && wenige[0].einzelheiten.isEmpty());
        // Viele oder lange: Anzahl oben, Wortlaut darunter
        const QList<Importpunkt> viele = punkteAusHinweisen({"A", "B", "C", "D"});
        QVERIFY(viele.size() == 1 && viele[0].text.contains(QLatin1Char('4')) && viele[0].einzelheiten.size() == 4);
        QCOMPARE(punkteAusHinweisen({QString(500, QLatin1Char('x'))}).value(0).einzelheiten.size(), 1);
        QVERIFY(punkteAusHinweisen({}).isEmpty());
    }

    void einzelheitenZugeklappt()
    {
        ImportberichtDialog d(QStringLiteral("Titel"), QStringLiteral("98 Turniere."),
                              {{QStringLiteral("9 Turniere <b>prüfen</b>"), {QStringLiteral("Solo A"), QStringLiteral("Solo B")}}, {QStringLiteral("Nicht final."), {}}});
        d.show();
        QVERIFY(d.einzelheiten()->isHidden() && !d.einzelheitenKnopf()->isHidden());
        QVERIFY(d.punkte()->text().contains(QStringLiteral("&lt;b&gt;"))); // fremder Text bleibt Text
        const int zu = d.height();
        d.einzelheitenKnopf()->click();
        QVERIFY(!d.einzelheiten()->isHidden() && d.height() > zu);
        QVERIFY(d.einzelheiten()->toPlainText().contains(QStringLiteral("Solo B")) && !d.einzelheiten()->toPlainText().contains(QStringLiteral("final")));
        d.einzelheitenKnopf()->click();
        QVERIFY(d.einzelheiten()->isHidden());

        ImportberichtDialog leer(QStringLiteral("Titel"), QStringLiteral("19 Turniere."), {});
        QVERIFY(leer.punkte()->isHidden() && leer.einzelheitenKnopf()->isHidden());
    }
};

QTEST_MAIN(TstImportbericht)
#include "tst_importbericht.moc"
