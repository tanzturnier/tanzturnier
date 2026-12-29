// Kürzere Fassungen von Namen (src/kern/namensform.*). Alle Namen sind ERFUNDEN.
#include "kern/namensform.h"
#include "kern/stammdaten.h"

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

    void paare_data()
    {
        QTest::addColumn<QStringList>("namen"); // Vorname, Nachname, Vorname, Nachname
        QTest::addColumn<QStringList>("erwartet");
        QTest::newRow("Zusatz und Doppelname")
            << QStringList{"Jan-Ole", "von der Beispielau", "Änne Marie", "Probst-Musterfeld"}
            << QStringList{"J.-O. von der Beispielau / Ä. M. Probst-Musterfeld", "von der Beispielau / Probst-Musterfeld",
                           "von der Beispielau / Probst-M.", "von der B. / Probst-M."};
        QTest::newRow("kurze Namen") << QStringList{"Anna", "Muster", "Berta", "Probe"} << QStringList{"A. Muster / B. Probe", "Muster / Probe"};
        QTest::newRow("gleiche Nachnamen") << QStringList{"Jan", "Muster", "Mia", "Muster"} << QStringList{"J. Muster / M. Muster"};
        QTest::newRow("gleicher Doppelname")
            << QStringList{"Jan", "Muster-Beispiel", "Mia", "Muster-Beispiel"}
            << QStringList{"J. Muster-Beispiel / M. Muster-Beispiel", "J. Muster-B. / M. Muster-B."};
        // Erst durch das Kappen gleich: dort wieder mit Initialen.
        QTest::newRow("gekappt gleich")
            << QStringList{"Jan", "Beispielhausen", "Mia", "Beispielhauser"}
            << QStringList{"J. Beispielhausen / M. Beispielhauser", "Beispielhausen / Beispielhauser", "J. Beispielh. / M. Beispielh."};
        QTest::newRow("zwei Nachnamen, große Zusätze")
            << QStringList{"Luis", "Probando Ejemplo", "Ana", "De La Muestra"}
            << QStringList{"L. Probando Ejemplo / A. De La Muestra", "Probando Ejemplo / De La Muestra", "Probando E. / De La Muestra",
                           "Probando. / De La Mue."};
        QTest::newRow("Umlaute zählen einfach")
            << QStringList{"Özge", "Grünewäld", "Jörg", "Übungsmüller"}
            << QStringList{"Ö. Grünewäld / J. Übungsmüller", "Grünewäld / Übungsmüller", "Grünewäld / Übungsmül."};
        QTest::newRow("langer Zusatz") << QStringList{"Jan", "von und zu Musterberg", "Mia", "Li"}
                                       << QStringList{"J. von und zu Musterberg / M. Li", "von und zu Musterberg / Li", "von und zu M. / Li"};
        // Fehlt ein Teil des Namens, bleibt der andere stehen.
        QTest::newRow("unvollständig") << QStringList{"", "Muster", "Berta", ""} << QStringList();
        QTest::newRow("nur Partner") << QStringList{"Anna", "Muster", "", ""} << QStringList{"A. Muster", "Muster"};
        QTest::newRow("nur Partnerin") << QStringList{"", "", "Berta", "Beispiel"} << QStringList{"B. Beispiel", "Beispiel"};
        QTest::newRow("leer") << QStringList{"", "", "", ""} << QStringList();
    }
    void paare()
    {
        QFETCH(QStringList, namen);
        QFETCH(QStringList, erwartet);
        const auto n = [&](int i) { return namen.at(i).toStdString(); };
        QStringList ist;
        for (const std::string &x : kurznamen(paar({n(0), n(1), "", ""}, {n(2), n(3), "", ""})))
            ist << QString::fromStdString(x);
        QCOMPARE(ist, erwartet);
    }

    void einzel()
    {
        Starter s = paar({"Anna", "Muster-Beispiel", "", ""}, {"Berta", "Beispiel", "", ""});
        s.art = StarterArt::Einzel;
        QCOMPARE(kurznamen(s), (Fassungen{"A. Muster-Beispiel", "Muster-Beispiel", "Muster-B."}));
        QCOMPARE(schmalerName(s), std::string("Muster-Beispiel"));
    }

    void teams()
    {
        QCOMPARE(kurznamen(team("TSC Beispielstadt e. V. A")), (Fassungen{"TSC Beispielstadt A"}));
        QCOMPARE(kurznamen(team("TSC Beispielstadt e.V. B")), (Fassungen{"TSC Beispielstadt B"}));
        QCOMPARE(kurznamen(team("TSC Beispielstadt A")), Fassungen());
        QCOMPARE(schmalerName(team("TSC Beispielstadt e. V. A")), std::string("TSC Beispielstadt e. V. A"));
        Starter ohneNamen = paar({"Anna", "Muster", "", ""}, {"Berta", "Beispiel", "", ""});
        ohneNamen.art = StarterArt::Team;
        QCOMPARE(kurznamen(ohneNamen), (Fassungen{"A. Muster / B. Beispiel", "Muster / Beispiel"}));
    }

    void eigenerKurzname()
    {
        Starter t = team("1. TSC Rot-Weiß Beispielstadt e. V. A");
        t.kurzname = "RW Beispielstadt A";
        QCOMPARE(kurznamen(t), (Fassungen{"RW Beispielstadt A"}));
        QCOMPARE(schmalerName(t), std::string("RW Beispielstadt A"));
        Starter p = paar({"Jan", "Muster", "", ""}, {"Mia", "Muster", "", ""});
        QCOMPARE(schmalerName(p), std::string("J. Muster / M. Muster"));
        p.kurzname = "Jan / Mia Muster";
        QCOMPARE(kurznamen(p), (Fassungen{"Jan / Mia Muster"}));
        p.kurzname = anzeigename(p);
        QCOMPARE(kurznamen(p), Fassungen());
    }
};

QTEST_APPLESS_MAIN(TestNamensform)
#include "tst_namensform.moc"
