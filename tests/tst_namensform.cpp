// Kürzere Fassungen von Namen (src/kern/namensform.*). Alle Namen sind ERFUNDEN.
#include "kern/namensform.h"

#include <QtTest>

using namespace tz;
using Fassungen = std::vector<std::string>;

namespace {

Starter paar(const Person &a, const Person &b)
{
    Starter s;
    s.partner = a;
    s.partnerin = b;
    return s;
}

Starter team(const std::string &name)
{
    Starter s;
    s.art = StarterArt::Team;
    s.teamname = name;
    return s;
}

} // namespace

class TestNamensform : public QObject
{
    Q_OBJECT
private slots:
    void initialen_data()
    {
        QTest::addColumn<QString>("vorname");
        QTest::addColumn<QString>("erwartet");
        QTest::newRow("einfach") << "Anna" << "A.";
        QTest::newRow("Bindestrich") << "Anna-Maria" << "A.-M.";
        QTest::newRow("zwei Vornamen") << "Anna Maria" << "A. M.";
        QTest::newRow("Leerraum") << "  Anna \t Maria " << "A. M.";
        QTest::newRow("Umlaut") << "Özlem" << "Ö.";
        QTest::newRow("zerlegter Umlaut") << QStringLiteral("O\u0308zlem") << QStringLiteral("O\u0308.");
        QTest::newRow("kyrillisch") << "Юлия" << "Ю.";
        QTest::newRow("leer") << "" << "";
    }
    void initialen()
    {
        QFETCH(QString, vorname);
        QFETCH(QString, erwartet);
        QCOMPARE(QString::fromStdString(tz::initialen(vorname.toStdString())), erwartet);
    }

    void paare()
    {
        QCOMPARE(kurznamen(paar({"Jan-Ole", "von der Beispielau", "", ""}, {"Änne Marie", "Probst-Musterfeld", "", ""})),
                 (Fassungen{"J.-O. von der Beispielau / Ä. M. Probst-Musterfeld", "von der Beispielau / Probst-Musterfeld"}));
        // Fehlt ein Teil des Namens, bleibt der andere stehen.
        QCOMPARE(kurznamen(paar({"", "Muster", "", ""}, {"Berta", "", "", ""})), (Fassungen{"Muster / Berta", "Muster / Berta"}));
        QCOMPARE(kurznamen(paar({"Anna", "Muster", "", ""}, {})), (Fassungen{"A. Muster", "Muster"}));
        QCOMPARE(kurznamen(paar({}, {"Berta", "Beispiel", "", ""})), (Fassungen{"B. Beispiel", "Beispiel"}));
    }

    void einzel()
    {
        Starter s = paar({"Anna", "Muster", "", ""}, {"Berta", "Beispiel", "", ""});
        s.art = StarterArt::Einzel;
        QCOMPARE(kurznamen(s), (Fassungen{"A. Muster", "Muster"}));
    }

    void teams()
    {
        QCOMPARE(kurznamen(team("TSC Beispielstadt e. V. A")), (Fassungen{"TSC Beispielstadt A"}));
        QCOMPARE(kurznamen(team("TSC Beispielstadt e.V. B")), (Fassungen{"TSC Beispielstadt B"}));
        QCOMPARE(kurznamen(team("TSC Beispielstadt A")), Fassungen());
        Starter ohneNamen = paar({"Anna", "Muster", "", ""}, {"Berta", "Beispiel", "", ""});
        ohneNamen.art = StarterArt::Team;
        QCOMPARE(kurznamen(ohneNamen), (Fassungen{"A. Muster / B. Beispiel", "Muster / Beispiel"}));
    }
};

QTEST_APPLESS_MAIN(TestNamensform)
#include "tst_namensform.moc"
