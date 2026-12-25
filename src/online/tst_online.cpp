// Übertragung an das Online-Tool: Inhalt, Reihenfolge, Störungen, Schutz des
// Schlüssels. Gegenstelle ist der Nachbau (onlineempfaenger). Daten erfunden.
#include "daten/speicher.h"
#include "kern/zeitplan.h"
#include "online/onlineempfaenger.h"
#include "online/onlineplan.h"
#include "online/onlinesender.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

#include <ctime>

using namespace tz;

namespace {

const std::string kTag = "2027-03-13";
std::string um(const char *z) { return kTag + "T" + z + ":00"; }

Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.kennung = "abc";
    v.titel = "Winterball";
    v.flaechen.resize(1);
    v.flaechen[0].id = 1;
    v.flaechen[0].kuerzel = "A";
    for (const char *titel : {"Eintanzen", "Show", "Pause"}) {
        Zeitplanposition p;
        p.art = Positionsart::FreierBlock;
        p.titel = titel;
        p.dauer = 1800;
        fuegePositionEin(v, p, kTag, 1, 0);
    }
    v.zeitplan.tage[0].beginn = "10:00";
    return v;
}
QJsonObject block(const QJsonObject &o, int i) { return o["bloecke"][i].toObject(); }

} // namespace

class TstOnline : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
#ifdef Q_OS_WIN
        qputenv("TZ", "CET-1CEST"); // die Laufzeit kennt keine IANA-Namen und nähme UTC
        _tzset();
#else
        qputenv("TZ", "Europe/Berlin");
#endif
    }

    void inhalt()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(onlinePlan(v, "2027-03-01T12:00:00").isEmpty()); // Entwurf bleibt im Haus
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        findePosition(v.zeitplan, 3)->nichtVor = "11:30";
        QJsonObject o = onlinePlan(v, "2027-03-01T12:00:00");
        QCOMPARE(pruefeOnlinePlan(o), QString());
        QCOMPARE(o["bloecke"].toArray().size(), 3);
        QCOMPARE(block(o, 0)["geplant"].toString(), QStringLiteral("2027-03-13T10:00:00+01:00"));
        QCOMPARE(block(o, 0)["dauer"].toInt(), 1800);
        QCOMPARE(block(o, 0)["textEn"].toString(), QStringLiteral("Practice"));
        QCOMPARE(block(o, 0)["stand"].toString(), QStringLiteral("kommt"));
        QVERIFY(!block(o, 0).contains("istBeginn"));
        QCOMPARE(block(o, 2)["nichtVor"].toString(), QStringLiteral("2027-03-13T11:30:00+01:00"));

        // Start des nächsten beendet den laufenden.
        QVERIFY(startePosition(v, 1, um("10:05")));
        QVERIFY(startePosition(v, 2, um("10:40")));
        o = onlinePlan(v, QString::fromStdString(um("10:41")));
        QCOMPARE(pruefeOnlinePlan(o), QString());
        QCOMPARE(block(o, 0)["stand"].toString(), QStringLiteral("beendet"));
        QCOMPARE(block(o, 0)["istBeginn"].toString(), QStringLiteral("2027-03-13T10:05:00+01:00"));
        QCOMPARE(block(o, 0)["istEnde"].toString(), QStringLiteral("2027-03-13T10:40:00+01:00"));
        QCOMPARE(block(o, 1)["stand"].toString(), QStringLiteral("laeuft"));
        QVERIFY(!block(o, 1).contains("istEnde"));
        // Die Uhr allein ändert nichts, auch nicht bei Überziehung.
        QCOMPARE(onlinePlan(v, QString::fromStdString(um("11:25"))), o);

        // Am nächsten Tag ist alles vorbei, die Ist-Zeiten bleiben.
        o = onlinePlan(v, "2027-03-14T12:00:00");
        QCOMPARE(pruefeOnlinePlan(o), QString());
        for (int i = 0; i < 3; ++i)
            QCOMPARE(block(o, i)["stand"].toString(), QStringLiteral("beendet"));
        QCOMPARE(block(o, 0)["istBeginn"].toString(), QStringLiteral("2027-03-13T10:05:00+01:00"));
        QVERIFY(!block(o, 2).contains("istBeginn")); // nie begonnen
        QCOMPARE(onlinePlan(v, "2027-03-20T12:00:00"), o);
    }

    void adresse()
    {
        QCOMPARE(onlineAdresse("plan.example.org").toString(), QStringLiteral("https://plan.example.org/api/turnierprogramm/zeitplan"));
        QCOMPARE(onlineAdresse(" https://example.org/plan/ ").toString(), QStringLiteral("https://example.org/plan/api/turnierprogramm/zeitplan"));
        QVERIFY(onlineAdresse("http://localhost:8095").isValid());
        for (const char *s : {"", "http://example.org", "http://localhost.example.org", "ftp://example.org", "https://a:b@example.org",
                              "https://example.org/?x=1", "https://"}) {
            QString grund;
            QVERIFY2(!onlineAdresse(QString::fromLatin1(s), &grund).isValid() && !grund.isEmpty(), s);
        }
    }

    void uebertragung()
    {
        Veranstaltung v = veranstaltung();
        OnlineEmpfaenger e("geheim", "Winterball online");
        QVERIFY(e.starte(0));
        bool haupt = true;
        QDateTime uhr(QDate(2027, 3, 13), QTime(10, 0));
        OnlineSender s(v);
        s.setzeAbstaende(10, {30, 60});
        s.setzeErlaubnis([&] { return haupt; });
        s.setzeUhr([&] { return uhr; });
        const QString adresse = QStringLiteral("http://localhost:%1").arg(e.port());

        s.aenderung(); // aus: nichts
        QTest::qWait(50);
        QCOMPARE(e.anfragen, 0);
        s.setzeZugang({true, adresse, "geheim"});
        QTest::qWait(50);
        QCOMPARE(e.anfragen, 0); // Entwurf
        QCOMPARE(s.stand(), OnlineSender::Stand::Wartet);

        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        s.aenderung();
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Aktuell);
        QCOMPARE(e.angenommen, 1);
        s.aenderung(); // nichts Neues
        QTest::qWait(50);
        QCOMPARE(e.anfragen, 1);

        startePosition(v, 1, um("10:00"));
        s.aenderung();
        QTRY_COMPARE(e.angenommen, 2);
        QCOMPARE(block(e.stand, 0)["stand"].toString(), QStringLiteral("laeuft"));
        nimmStartZurueck(v, 1);
        s.aenderung();
        QTRY_COMPARE(e.angenommen, 3);
        QCOMPARE(block(e.stand, 0)["stand"].toString(), QStringLiteral("kommt"));

        // Arbeitsplatz sendet nicht.
        haupt = false;
        startePosition(v, 1, um("10:00"));
        s.aenderung();
        QTest::qWait(50);
        QCOMPARE(e.angenommen, 3);
        haupt = true;

        // Störung: weiter versuchen, danach der neueste Stand, nicht jeder Zwischenstand.
        e.antworteMit = 503;
        s.aenderung();
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Fehler);
        startePosition(v, 2, um("10:30"));
        s.aenderung();
        QTest::qWait(150);
        QCOMPARE(e.angenommen, 3);
        e.antworteMit = 0;
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Aktuell);
        QCOMPARE(e.angenommen, 4);
        QCOMPARE(block(e.stand, 1)["kennung"].toString(), QStringLiteral("2"));
        QCOMPARE(block(e.stand, 1)["stand"].toString(), QStringLiteral("laeuft"));

        // Falscher Schlüssel: nicht weiter anklopfen, der Schlüssel steht in keiner Meldung.
        const int vorher = e.anfragen;
        s.setzeZugang({true, adresse, "falsch-4711"});
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Fehler);
        QTest::qWait(150);
        QCOMPARE(e.anfragen, vorher + 1);
        QVERIFY(!s.text().contains("4711"));

        // Kopie unter neuer Kennung überschreibt den Stand der alten nicht.
        s.setzeZugang({true, adresse, "geheim"});
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Aktuell);
        const int davor = e.anfragen;
        v.kennung = "kopie";
        startePosition(v, 3, um("11:00"));
        s.aenderung();
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Fehler);
        QCOMPARE(e.anfragen, davor);

        s.setzeZugang({});
        QCOMPARE(s.stand(), OnlineSender::Stand::Aus);
    }

    void serverWeg()
    {
        Veranstaltung v = veranstaltung();
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        quint16 port = 0;
        {
            OnlineEmpfaenger e("x", "y");
            QVERIFY(e.starte(0));
            port = e.port();
        }
        OnlineSender s(v);
        s.setzeAbstaende(10, {30});
        s.setzeZugang({true, QStringLiteral("http://localhost:%1").arg(port), "geheim"});
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Fehler);
        OnlineEmpfaenger e("geheim", "y"); // wieder da
        QVERIFY(e.starte(port));
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Aktuell);
    }

    void keineWeiterleitung()
    {
        Veranstaltung v = veranstaltung();
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        OnlineEmpfaenger ziel("geheim", "Ziel");
        QVERIFY(ziel.starte(0));
        HttpServer um;
        const QByteArray wohin = "http://localhost:" + QByteArray::number(ziel.port()) + "/api/turnierprogramm/zeitplan";
        const auto weiter = [&] {
            HttpAntwort r(HttpStatus::TemporaryRedirect);
            r.setzeKopf("Location", wohin);
            return r;
        };
        for (HttpMethode m : {HttpMethode::Get, HttpMethode::Put})
            um.route("/api/turnierprogramm/zeitplan", m, weiter);
        QVERIFY(um.oeffne(QHostAddress::LocalHost, 0));
        OnlineSender s(v);
        s.setzeAbstaende(10, {30});
        s.setzeZugang({true, QStringLiteral("http://localhost:%1").arg(um.port()), "geheim"});
        QTRY_COMPARE(s.stand(), OnlineSender::Stand::Fehler);
        QTest::qWait(100);
        QCOMPARE(ziel.anfragen, 0);
        QVERIFY(s.text().contains("leitet weiter"));
    }

    void verbindungPruefen()
    {
        Veranstaltung v = veranstaltung();
        OnlineEmpfaenger e("geheim", "Winterball online");
        QVERIFY(e.starte(0));
        const QString adresse = QStringLiteral("http://localhost:%1").arg(e.port());
        OnlineSender s(v);
        QSignalSpy spy(&s, &OnlineSender::geprueft);
        s.pruefeVerbindung({false, adresse, "geheim"});
        QTRY_COMPARE(spy.size(), 1);
        QVERIFY(spy[0][0].toBool() && spy[0][1].toString().contains("Winterball online"));
        s.pruefeVerbindung({false, adresse, "falsch"});
        QTRY_COMPARE(spy.size(), 2);
        QVERIFY(!spy[1][0].toBool());
        QCOMPARE(e.angenommen, 0); // Prüfen überträgt nichts
    }
};

QTEST_GUILESS_MAIN(TstOnline)
#include "tst_online.moc"
