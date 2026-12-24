// Sprache der Oberfläche: Laden, Formate, Platzhalter der Übersetzungen.
#include "sprache.h"

#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QRegularExpression>
#include <QTest>
#include <QXmlStreamReader>

using namespace tz;

class TstSprache : public QObject {
    Q_OBJECT
private slots:
    void init() { qunsetenv("TANZTURNIER_SPRACHE"); }
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void umgebungGehtVor()
    {
        qputenv("TANZTURNIER_SPRACHE", "en");
        QCOMPARE(gewaehlteSprache(), Oberflaechensprache::Englisch);
        qputenv("TANZTURNIER_SPRACHE", "de");
        QCOMPARE(gewaehlteSprache(), Oberflaechensprache::Deutsch);
    }

    void texteUndFormate()
    {
        const auto datei = [] { return QCoreApplication::translate("tz::Hauptfenster", "&Datei"); };
        const QDate d(2027, 3, 6);
        richteSpracheEin(Oberflaechensprache::Deutsch);
        QCOMPARE(datei(), QStringLiteral("&Datei"));
        QCOMPARE(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")), QStringLiteral("dd.MM.yyyy HH:mm"));
        QCOMPARE(QLocale().language(), QLocale::German);
        QCOMPARE(anzeigeLocale().toString(1.5, 'f', 1), QStringLiteral("1,5"));

        QVERIFY(englischVerfuegbar());
        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(aktiveSprache(), Oberflaechensprache::Englisch);
        QCOMPARE(datei(), QStringLiteral("&File"));
        QCOMPARE(QLocale().language(), QLocale::English);
        QCOMPARE(anzeigeLocale().toString(1.5, 'f', 1), QStringLiteral("1.5"));
        QCOMPARE(anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM."))), QStringLiteral("Saturday, 6 Mar"));
        QCOMPARE(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")), QStringLiteral("d MMM yyyy HH:mm"));
        // Noch nicht übersetzt: der deutsche Text bleibt stehen.
        QCOMPARE(QCoreApplication::translate("tz::Hauptfenster", "gibt es nicht"), QStringLiteral("gibt es nicht"));
    }

    // Jede fertige Übersetzung nennt dieselben Platzhalter (%1 …) wie das Original.
    void platzhalter()
    {
        QFile f(QStringLiteral(TZ_TS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto marken = [](const QString &t) {
            static const QRegularExpression re(QStringLiteral("%(L?\\d+|n)"));
            QStringList l;
            for (auto it = re.globalMatch(t); it.hasNext();)
                l << it.next().captured();
            l.sort();
            l.removeDuplicates();
            return l;
        };
        QXmlStreamReader x(&f);
        QString quelle;
        int fertig = 0;
        while (!x.atEnd()) {
            x.readNext();
            if (x.isStartElement() && x.name() == QLatin1String("source")) {
                quelle = x.readElementText();
            } else if (x.isStartElement() && x.name() == QLatin1String("translation")
                       && !x.attributes().hasAttribute(QStringLiteral("type"))) {
                const QString ziel = x.readElementText(QXmlStreamReader::IncludeChildElements);
                QVERIFY2(!ziel.trimmed().isEmpty(), qPrintable(quelle));
                QVERIFY2(marken(quelle) == marken(ziel), qPrintable(quelle + QStringLiteral(" → ") + ziel));
                ++fertig;
            }
        }
        QVERIFY2(!x.hasError(), qPrintable(x.errorString()));
        QVERIFY(fertig > 0);
    }
};

QTEST_MAIN(TstSprache)
#include "tst_sprache.moc"
