// Anzeige der Webseiten in der Statuszeile: je Lage Text, Hinweis und Farbe.
#include "webstand.h"

#include <QDir>
#include <QLocale>
#include <QTest>

using namespace tz;

Q_DECLARE_METATYPE(tz::Weblage)

class TestWebstand : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany)); }

    void nichtsAnzuzeigen()
    {
        const QDate heute(2027, 3, 1);
        QVERIFY(!webanzeige({}, heute));
        QVERIFY(!webanzeige({.ergebnis = "exportiert"}, heute));                   // von Hand in den Ordner
        QVERIFY(!webanzeige({.hochladen = true}, heute));                          // noch nie hochgeladen
        QVERIFY(webanzeige({.hochladen = true, .ergebnis = "x"}, heute));          // von Hand hochgeladen
        QVERIFY(webanzeige({.live = true}, heute));
    }

    void texte_data()
    {
        const QDateTime vorhin(QDate(2027, 3, 1), QTime(14, 5));
        const QDateTime gestern(QDate(2027, 2, 28), QTime(21, 30));
        const QString gesternText = QLocale().toString(gestern, QLocale::ShortFormat);
        QVERIFY(gesternText.contains(QStringLiteral("28.02.27")));
        QTest::addColumn<Weblage>("lage");
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("fehler");
        const auto zeile = [](const char *name, const Weblage &l, const QString &text, bool fehler) { QTest::newRow(name) << l << text << fehler; };
        zeile("läuft", {.live = true, .laeuft = true, .andereDatei = true, .ok = false}, "Webseiten: werden aktualisiert …", false);
        zeile("angehalten", {.live = true, .hochladen = true, .andereDatei = true, .imNetz = vorhin}, "Webseiten: angehalten (andere Datei)", false);
        zeile("andere Datei, von Hand", {.hochladen = true, .andereDatei = true, .imNetz = vorhin, .ergebnis = "x"}, "Im Netz: Stand 14:05", false);
        zeile("Ordner gescheitert", {.live = true, .ok = false, .zuletztOk = vorhin}, "Webseiten: nicht aktualisiert!", true);
        zeile("nie im Netz", {.live = true, .hochladen = true, .ok = false, .zuletztOk = vorhin}, "Webseiten: nicht im Netz!", true);
        zeile("alter Stand im Netz", {.live = true, .hochladen = true, .ok = false, .imNetz = vorhin}, "Webseiten: im Netz noch Stand 14:05!", true);
        zeile("noch nicht hochgeladen", {.live = true, .hochladen = true, .zuletztOk = vorhin}, "Webseiten: noch nicht im Netz", false);
        zeile("noch kein Export", {.live = true, .imNetz = vorhin}, "Webseiten: noch kein Export", false);
        zeile("im Netz", {.live = true, .hochladen = true, .imNetz = vorhin}, "Im Netz: Stand 14:05", false);
        zeile("im Ordner, gestern", {.live = true, .zuletztOk = gestern}, "Webseiten: Stand " + gesternText, false);
    }
    void texte()
    {
        QFETCH(Weblage, lage);
        const auto a = webanzeige(lage, QDate(2027, 3, 1));
        QVERIFY(a);
        QTEST(a->text, "text");
        QTEST(a->fehler, "fehler");
    }

    void hinweis()
    {
        Weblage l{.live = true, .andereDatei = false, .bisherigeDatei = "/a/b.json", .ergebnis = "Alles geschrieben."};
        QCOMPARE(webanzeige(l, {})->hinweis, QStringLiteral("Alles geschrieben."));
        l.andereDatei = true;
        QCOMPARE(webanzeige(l, {})->hinweis, QStringLiteral("Bisher kamen die Webseiten aus %1. Aus dieser Datei gehen sie erst nach „Jetzt aktualisieren“ ins Netz.")
                                                 .arg(QDir::toNativeSeparators(l.bisherigeDatei)));
    }
};

QTEST_GUILESS_MAIN(TestWebstand)
#include "tst_webstand.moc"
