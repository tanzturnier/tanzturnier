// Zeitplan im Saal: Programm (kern/programm.h), /api/zeitplan, Bild „Zeitplan“
// des Saalmonitors und Meldungen vom Tablet. Alle Daten sind erfunden.
#include "daten/speicher.h"
#include "kern/programm.h"
#include "server/monitorfolge.h"
#include "server/webserver.h"
#include "server/zeitplananzeige.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QTcpServer>
#include <QTest>
#include <QUrlQuery>

#include <memory>

using namespace tz;

namespace {

const std::string kTag = "2027-03-13";
std::string um(const char *zeit) { return kTag + "T" + zeit + ":00"; }

// Drei freie Blöcke auf Fläche A (10:00, 10:30, 11:00), einer auf B; dazu Tag 2.
Veranstaltung veranstaltung()
{
    Veranstaltung v;
    v.titel = "Winterball";
    v.flaechen.resize(2);
    v.flaechen[0].id = 1;
    v.flaechen[0].kuerzel = "A";
    v.flaechen[1].id = 2;
    v.flaechen[1].kuerzel = "B";
    const auto block = [&](const std::string &tag, int flaeche, const char *titel) {
        Zeitplanposition p;
        p.art = Positionsart::FreierBlock;
        p.titel = titel;
        p.dauer = 1800;
        return fuegePositionEin(v, p, tag, flaeche, 0);
    };
    block(kTag, 1, "Eintanzen"); // 1
    block(kTag, 1, "Show");      // 2
    block(kTag, 1, "Pause");     // 3
    block(kTag, 2, "Ehrung");    // 4
    block("2027-03-14", 1, "Matinee");
    for (Zeitplantag &t : v.zeitplan.tage)
        t.beginn = "10:00";
    return v;
}

struct Antwort {
    int status = 0;
    QByteArray koerper, typ;
    QJsonObject json() const { return QJsonDocument::fromJson(koerper).object(); }
};
Antwort rufe(quint16 port, const QString &pfad, const QByteArray &sitzung = {}, const QJsonObject *post = nullptr)
{
    QNetworkAccessManager m;
    m.setProxy(QNetworkProxy::NoProxy);
    QNetworkRequest r(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(pfad)));
    if (!sitzung.isEmpty())
        r.setRawHeader("Authorization", "Bearer " + sitzung);
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    std::unique_ptr<QNetworkReply> a(post ? m.post(r, QJsonDocument(*post).toJson()) : m.get(r));
    if (!QTest::qWaitFor([&] { return a->isFinished(); }, 5000))
        return {};
    return {a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), a->readAll(),
            a->header(QNetworkRequest::ContentTypeHeader).toByteArray()};
}
quint16 freierPort()
{
    for (int i = 0; i < 50; ++i) {
        QTcpServer a, b;
        if (a.listen(QHostAddress::Any, 0) && a.serverPort() < 65535 && b.listen(QHostAddress::Any, a.serverPort() + 1))
            return a.serverPort();
    }
    return 0;
}

const QByteArray kPng = QByteArray::fromHex("89504e470d0a1a0a") + "Rest";

} // namespace

class TstZeitplananzeige : public QObject {
    Q_OBJECT
private slots:
    void nurVeroeffentlichtes()
    {
        Veranstaltung v = veranstaltung();
        QVERIFY(programmtag(v, um("09:00")).empty());
        QVERIFY(berechneProgramm(v, kTag, um("09:00")).tag.empty());
        const QJsonObject leer = zeitplanAnzeige(v, {}, QString::fromStdString(um("09:00")), {}, {});
        QVERIFY(leer["flaechen"].toArray().isEmpty() && !leer["texte"].toObject()["leer"].toString().isEmpty());

        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        // Später eingefügt: vor dem Tag nicht öffentlich, am Tag schon.
        Zeitplanposition neu;
        neu.art = Positionsart::FreierBlock;
        neu.titel = "Neu";
        neu.dauer = 600;
        QVERIFY(fuegePositionEin(v, neu, kTag, 1, 0) > 0);
        QCOMPARE(berechneProgramm(v, kTag, "2027-03-12T20:00:00").flaechen[0].punkte.size(), std::size_t(3));
        QCOMPARE(berechneProgramm(v, kTag, um("09:00")).flaechen[0].punkte.size(), std::size_t(4));
    }

    void tagDerAnzeige()
    {
        Veranstaltung v = veranstaltung();
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        QCOMPARE(programmtag(v, "2027-03-01T09:00:00"), kTag);
        QCOMPARE(programmtag(v, um("23:00")), kTag);
        QCOMPARE(programmtag(v, "2027-03-14T02:00:00"), kTag); // die Nacht gehört zum Abend davor
        QCOMPARE(programmtag(v, "2027-03-14T06:00:00"), std::string("2027-03-14"));
        QCOMPARE(programmtag(v, "2027-04-01T09:00:00"), std::string("2027-03-14"));
        // Vor und nach dem Tag gelten die veröffentlichten Zeiten, keine Prognose.
        const Programm vorher = berechneProgramm(v, kTag, "2027-03-01T23:00:00");
        QVERIFY(!vorher.prognose && !vorher.flaechen[0].verspaetungBekannt);
        QCOMPARE(vorher.flaechen[0].punkte[0].start, um("10:00"));
        const Programm danach = berechneProgramm(v, kTag, "2027-03-14T09:00:00");
        QVERIFY(!danach.prognose && danach.flaechen[0].punkte[0].stand == Prognosezeit::Stand::Beendet);
    }

    void anzeige()
    {
        Veranstaltung v = veranstaltung();
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        v.zeitplan.hinweise = {{"Alt", "", um("10:00")}, {"Eintanzen ab 14 Uhr", "Practice from 2 pm", um("14:00")}, {"Garderobe zu", "", ""}};
        QVERIFY(startePosition(v, 1, um("10:12")));
        QVERIFY(startePosition(v, 2, um("10:45")));
        const auto hole = [&](const char *q, const char *zeit = "10:50") {
            return zeitplanAnzeige(v, QUrlQuery(QString::fromLatin1(q)), QString::fromStdString(um(zeit)), kPng, {kPng, kPng});
        };
        const QJsonObject de = hole("");
        QCOMPARE(de["flaechen"].toArray().size(), 2);
        const QJsonObject a = de["flaechen"][0].toObject();
        QCOMPARE(a["name"].toString(), QStringLiteral("Fläche A"));
        QCOMPARE(a["verspaetung"].toString(), QStringLiteral("15 min später"));
        QVERIFY(a["spaet"].toBool());
        const QJsonArray p = a["punkte"].toArray();
        QCOMPARE(p.size(), 2); // Erledigtes ist verschwunden
        QCOMPARE(p[0]["stand"].toString(), QStringLiteral("laeuft"));
        QCOMPARE(p[1]["zeit"].toString(), QStringLiteral("11:15"));
        QCOMPARE(p[1]["geplant"].toString(), QStringLiteral("11:00"));
        QCOMPARE(de["hinweise"].toArray(), (QJsonArray{"Eintanzen ab 14 Uhr", "Garderobe zu"}));
        QVERIFY(de["logo"].toString().startsWith(QStringLiteral("/api/zeitplan/logo?k=")));
        QCOMPARE(de["sponsoren"].toArray().size(), 2);

        const QJsonObject en = hole("flaeche=1&sprache=en&uhr=0&logo=0");
        QCOMPARE(en["flaechen"].toArray().size(), 1);
        QCOMPARE(en["flaechen"][0]["name"].toString(), QStringLiteral("Floor A"));
        QCOMPARE(en["flaechen"][0]["punkte"][1]["text"].toString(), QStringLiteral("Break"));
        QCOMPARE(en["hinweise"].toArray(), (QJsonArray{"Practice from 2 pm", "Garderobe zu"}));
        QVERIFY(!en["uhr"].toBool() && !en.contains("logo") && en["sponsoren"].toArray().isEmpty());

        // Gleicher Inhalt, gleiche Version; Unfug in der Adresse schadet nicht.
        QCOMPARE(hole("")["version"], de["version"]);
        QVERIFY(hole("", "11:30")["version"] != de["version"]);
        QCOMPARE(hole("flaeche=999&sprache=xx&zeilen=-4")["version"], de["version"]);
    }

    void hinweiseGespeichert()
    {
        Veranstaltung v = veranstaltung(), w;
        v.zeitplan.hinweise = {{"Eintanzen ab 14 Uhr", "Practice", um("14:00")}, {"Garderobe zu", "", ""}};
        QVERIFY(ausJson(nachJson(v), w));
        QVERIFY(w.zeitplan == v.zeitplan);
    }

    void rundennamen()
    {
        QCOMPARE(programmrundenName("zwischenrunde-2", false, true), std::string("Intermediate round 2"));
        QCOMPARE(programmrundenName("endrunde", false, true), std::string("Final"));
        QCOMPARE(programmrundenName("vorrunde", false, false), std::string("Vorrunde"));
    }

    void saalmonitor()
    {
        Veranstaltung v = veranstaltung();
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        QVERIFY(monitorfolge(v, {}, um("09:00")).bildschirme.empty()); // nur auf Wunsch
        const Monitorauswahl a = monitorauswahlAus(QUrlQuery(QStringLiteral("listen=zeitplan")));
        QVERIFY(a.zeitplan && !a.titel);
        const Monitorfolge f = monitorfolge(v, a, um("10:40"));
        QCOMPARE(f.bildschirme.size(), std::size_t(2));
        QCOMPARE(f.bildschirme[0].turnier, std::string("Fläche A"));
        QCOMPARE(monitorJson(f)["bildschirme"][0]["bloecke"][0]["text"].toString(), QStringLiteral("Eintanzen"));
        // Weiterrückende Zeiten beginnen die Rotation nicht von vorn.
        const Monitorfolge spaeter = monitorfolge(v, a, um("10:55"));
        QVERIFY(monitorJson(spaeter) != monitorJson(f));
        QCOMPARE(monitorVersion(spaeter), monitorVersion(f));
        QVERIFY(monitorfolge(v, a, "2027-03-12T09:00:00").bildschirme[0].untertitel == "am 13.03.");
    }

    void bildtypen()
    {
        QCOMPARE(bildtyp(kPng), QByteArray("image/png"));
        QCOMPARE(bildtyp("\xff\xd8\xff\xe0"), QByteArray("image/jpeg"));
        QVERIFY(bildtyp("<svg xmlns='http://www.w3.org/2000/svg'/>").isEmpty());
        QVERIFY(bildtyp({}).isEmpty());
    }

    void webserver()
    {
        Veranstaltung v = veranstaltung();
        Turnier t;
        t.id = 1;
        t.datum = kTag;
        t.flaecheId = 2;
        t.ablauf.schritt = Ablaufschritt::Endrundenergebnis;
        t.siegerehrungIst.start = um("10:00");
        v.turniere = {t};
        Zeitplanposition ehrung;
        ehrung.art = Positionsart::Siegerehrung;
        ehrung.turnierId = 1;
        QVERIFY(fuegePositionEin(v, ehrung, kTag, 2, 0) != 0);
        veroeffentlicheZeitplan(v, "2027-03-01T12:00:00");
        Webserver s;
        s.setzeUhr([] { return QDateTime(QDate(2027, 3, 13), QTime(10, 5)); });
        const quint16 port = freierPort();
        QVERIFY(s.starte(port));
        s.setzeVeranstaltung(v);
        s.setzeAnzeigebilder(kPng, {"kein Bild", kPng});
        QCOMPARE(rufe(port, "/zeitplan").status, 200);
        QCOMPARE(rufe(port, "/zeitplan.js").status, 200);
        const QJsonObject o = rufe(port, "/api/zeitplan").json();
        QCOMPARE(o["serverzeit"].toString(), QStringLiteral("2027-03-13T10:05:00"));
        QCOMPARE(o["sponsoren"].toArray().size(), 1); // Unbrauchbares fällt weg
        const Antwort logo = rufe(port, "/api/zeitplan/logo");
        QCOMPARE(logo.koerper, kPng);
        QCOMPARE(logo.typ, QByteArray("image/png"));
        QCOMPARE(rufe(port, "/api/zeitplan/sponsor/0").status, 200);
        QCOMPARE(rufe(port, "/api/zeitplan/sponsor/1").status, 404);
        QCOMPARE(rufe(port, "/api/zeitplan/sponsor/-1").status, 404);

        // Melden: nur mit Sitzung, nur wenn der Turnierrechner es annimmt.
        const QJsonObject eins{{"position", 1}};
        int gerufen = 0;
        QCOMPARE(rufe(port, "/api/leitung/zeitplan").status, 401);
        s.leitung().setzeCode(QStringLiteral("TESTCODE"));
        const QJsonObject code{{"code", "TESTCODE"}, {"geraet", "Test"}};
        const QByteArray sitzung = rufe(port, "/api/kopplung/leitung", {}, &code).json()["sitzung"].toString().toLatin1();
        QVERIFY(!sitzung.isEmpty());
        QCOMPARE(rufe(port, "/api/leitung/zeitplan/start", sitzung, &eins).status, 409); // nur Anzeige
        QVERIFY(!rufe(port, "/api/leitung/turnier/1", sitzung).json().contains("block"));
        s.starteBlock = [&](int id, bool zurueck) {
            ++gerufen;
            return id == 1 && !zurueck ? QString() : QStringLiteral("geht nicht");
        };
        QCOMPARE(rufe(port, "/api/leitung/zeitplan/start", {}, &eins).status, 401);
        QCOMPARE(rufe(port, "/api/leitung/zeitplan/start", "falsch", &eins).status, 401);
        QCOMPARE(gerufen, 0);
        QVERIFY(rufe(port, "/api/leitung/turnier/1", sitzung).json()["block"].isObject()); // jetzt zum Melden
        QCOMPARE(rufe(port, "/api/leitung/zeitplan/start", sitzung, &eins).status, 200);
        const Antwort nein = rufe(port, "/api/leitung/zeitplan/zurueck", sitzung, &eins);
        QCOMPARE(nein.status, 409);
        QCOMPARE(nein.json()["grund"].toString(), QStringLiteral("geht nicht"));
        QCOMPARE(gerufen, 2);
        const QJsonObject plan = rufe(port, "/api/leitung/zeitplan", sitzung).json();
        QVERIFY(plan["flaechen"][0]["punkte"][0]["startbar"].toBool());
        QVERIFY(!plan["flaechen"][0]["punkte"][0]["ruecknehmbar"].toBool());
    }
};

QTEST_GUILESS_MAIN(TstZeitplananzeige)
#include "tst_zeitplananzeige.moc"
