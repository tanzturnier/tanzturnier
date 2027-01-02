// WDSF-API: Leser der Antworten, Schutz des Tokens, Seiten, Abstände,
// Störungen, Hochladen von Ergebnissen. Gegenstelle ist der Nachbau (wdsfattrappe). Daten erfunden.
#include "wdsf/wdsfattrappe.h"
#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "kern/aufstellung.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/regelfassung.h"
#include "kern/ablauf.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/verfahren.h"
#include "testregelwerk.h"
#include "wdsf/wdsfaufzeichnung.h"
#include "wdsf/wdsfbestand.h"
#include "wdsf/wdsfclient.h"
#include "wdsf/wdsfimport.h"
#include "wdsf/wdsfjson.h"
#include "wdsf/wdsfoffizielle.h"
#include "wdsf/wdsfupload.h"

#include <QRegularExpression>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {

const QByteArray kToken = "geheim-123";

struct Aufbau {
    WdsfAttrappe api{kToken};
    WdsfClient client;
    Aufbau()
    {
        QVERIFY(api.starte());
        QVERIFY(client.setzeBasis(QUrl(api.basis())));
        client.setzeToken(QString::fromLatin1(kToken));
        client.setzeAbstaende(0, 0, 0, 0, 5000); // Tests warten nicht auf die Abstände der WDSF
    }
};

// Ruft auf und wartet auf die Antwort.
template <typename T, typename F>
WdsfErgebnis<T> hole(F aufruf)
{
    WdsfErgebnis<T> e;
    bool da = false;
    aufruf([&](const WdsfErgebnis<T> &r) {
        e = r;
        da = true;
    });
    [&] { QTRY_VERIFY_WITH_TIMEOUT(da, 10000); }();
    return e;
}

// Gegenstelle, die Abfragen beantwortet (Verbindung bleibt offen) und nach jeder Meldung ohne Antwort schließt.
struct Abbrecher : QTcpServer {
    int meldungen = 0;
    QByteArray antwort = "[]", typ = "application/json";
    Abbrecher()
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                auto puffer = std::make_shared<QByteArray>();
                connect(s, &QTcpSocket::readyRead, this, [this, s, puffer] {
                    *puffer += s->readAll();
                    const qsizetype ende = puffer->indexOf("\r\n\r\n");
                    if (ende < 0)
                        return;
                    const auto m = QRegularExpression(QStringLiteral("content-length: *(\\d+)"), QRegularExpression::CaseInsensitiveOption)
                                       .match(QString::fromLatin1(puffer->left(ende)));
                    if (puffer->size() < ende + 4 + m.captured(1).toInt())
                        return;
                    const bool get = puffer->startsWith("GET ");
                    puffer->clear();
                    if (!get) {
                        ++meldungen;
                        s->disconnectFromHost();
                        return;
                    }
                    s->write("HTTP/1.1 200 OK\r\nContent-Type: " + typ + "\r\nContent-Length: " + QByteArray::number(antwort.size()) + "\r\n\r\n" + antwort);
                });
            }
        });
    }
};

} // namespace

class TstWdsf : public QObject {
    Q_OBJECT
private slots:
    // Umlaute: ausgeschrieben, ohne Punkte oder echt sind derselbe Name; andere Nachnamen fallen weiter auf
    void umlauteImNamensvergleich()
    {
        const auto passt = [](const char *wdsf, const char *hier) {
            WdsfPerson p;
            p.nachname = QString::fromUtf8(wdsf);
            return wdsfNamePasst(p, QString::fromUtf8(hier));
        };
        QVERIFY(passt("Oesterle", "Jörg Österle"));
        QVERIFY(passt("Osterle", "Jörg Österle"));
        QVERIFY(passt("Österle", "Joerg Oesterle"));
        QVERIFY(passt("Grossmann", "Dr. Uwe Großmann"));
        QVERIFY(passt("Mueller-Weiss", "Ute Müller-Weiß"));
        QVERIFY(passt("MUELLER", "Ute Müller"));
        QVERIFY(passt("Soerensen", "Lars Sørensen"));
        QVERIFY(!passt("Beispiel", "Ute Müller"));
        QVERIFY(!passt("Moeller", "Ute Müller"));

        WdsfBestand b;
        WdsfPaar p;
        p.id = QStringLiteral("rls-1");
        p.vornameHerr = QStringLiteral("Juergen");
        p.nachnameHerr = QStringLiteral("Voss");
        p.vornameDame = QStringLiteral("Kaethe");
        p.nachnameDame = QStringLiteral("Mueller");
        b.paare << p;
        b.indiziere();
        QCOMPARE(b.paareMitNamen(QStringLiteral("Jürgen"), QStringLiteral("Voß"), QStringLiteral("Käthe"), QStringLiteral("Müller")).size(), 1);
        QCOMPARE(b.suchePaare(QStringLiteral("Müller")).size(), 1);
    }

    void aufzeichnung()
    {
        QTemporaryDir tmp;
        const QString ordner = tmp.filePath(QStringLiteral("antworten"));
        const auto dateien = [&](const QString &muster) { return QDir(ordner).entryList({muster}, QDir::Files); };
        Aufbau a;
        QVERIFY(hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); }).ok());
        QVERIFY(!QDir(ordner).exists()); // Vorgabe: aus
        a.client.setzeAufzeichnung(ordner);
        const auto p = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QVERIFY(p.ok());
        const QStringList l = dateien(QStringLiteral("*"));
        QCOMPARE(l.size(), 1);
        QVERIFY2(l[0].endsWith(QStringLiteral("_person-10000001_200.json")), qPrintable(l[0]));
        QFile f(QDir(ordner).filePath(l[0]));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(liesWdsfPerson(f.readAll()).name, p.wert.name);
#ifndef Q_OS_WIN
        QVERIFY(!(f.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
#endif
        // Listen nennen den Wettbewerb, jede Seite ist eine eigene Datei; Wiederholtes steht daneben
        QVERIFY(hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4711, r); }).ok());
        QVERIFY(hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4711, r); }).ok());
        QCOMPARE(dateien(QStringLiteral("*_participant-competitionId-4711_200.json")).size(), 2);
        QVERIFY(hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe({}, r); }).ok());
        QCOMPARE(dateien(QStringLiteral("*_competition-Page-0_200.json")).size(), 1);
        QCOMPARE(dateien(QStringLiteral("*_competition-Page-1_200.json")).size(), 1);

        // Gesamtlisten nicht, Gesendetes nicht
        const auto vorher = dateien(QStringLiteral("*")).size();
        QVERIFY(hole<QList<WdsfPerson>>([&](auto r) { a.client.personenExport({}, r); }).ok());
        QVERIFY(hole<QList<WdsfPaar>>([&](auto r) { a.client.paareExport(r); }).ok());
        a.client.setzeSchreibenErlaubt(true);
        WdsfNeuerTeilnehmer neu;
        neu.wettbewerb = 4711;
        neu.paarId = QStringLiteral("rls-77");
        (void)hole<int>([&](auto r) { a.client.sendeTeilnehmer(neu, r); });
        QCOMPARE(a.api.geschrieben.size(), 1);
        QCOMPARE(dateien(QStringLiteral("*")).size(), vorher);

        // Fehlerantworten kommen mit, auch die eines Exports und ein 429, das wiederholt wird
        a.api.antworteMit = 500;
        QVERIFY(!hole<QList<WdsfPaar>>([&](auto r) { a.client.paareExport(r); }).ok());
        QCOMPARE(dateien(QStringLiteral("*_couple-export_500.json")).size(), 1);
        a.api.antworteMit = 0;
        a.api.antworte429 = 1;
        QVERIFY(hole<WdsfPerson>([&](auto r) { a.client.person(10000002, r); }).ok());
        QCOMPARE(dateien(QStringLiteral("*_person-10000002_429.json")).size(), 1);
        QCOMPARE(dateien(QStringLiteral("*_person-10000002_200.json")).size(), 1);
    }

    void aufzeichnungOhneGesamtlisten()
    {
        const auto darf = [](const char *pfad, const char *filter, int code = 200) {
            return wdsfAntwortAufzeichenbar(QString::fromLatin1(pfad), QUrlQuery(QString::fromLatin1(filter)), code);
        };
        QVERIFY(!darf("/person/export", ""));
        QVERIFY(!darf("/person/export", "name=Muster"));
        QVERIFY(!darf("/couple/export", ""));
        QVERIFY(!darf("/person", "page=0&pageSize=100"));
        QVERIFY(!darf("/couple", "country=Germany&page=3")); // Land allein: fast alle
        QVERIFY(darf("/person", "name=Muster&page=0"));
        QVERIFY(darf("/couple", "min=10000001"));
        QVERIFY(darf("/person/10000001", ""));
        QVERIFY(darf("/couple/rls-1", ""));
        QVERIFY(darf("/person/export", "", 403));
        QVERIFY(!darf("/person/1", "", 0)); // keine Antwort
        // Der Name aus einer Suche gehört nicht in den Dateinamen
        QCOMPARE(wdsfAntwortBezeichnung(QStringLiteral("/person"), QUrlQuery(QStringLiteral("name=Muster&page=1&pageSize=100"))), QStringLiteral("/person-page-1"));
    }

    void aufzeichnungOhneToken()
    {
        // Ein Server, der das Token in Antwort und Fehlermeldung wiederholt.
        const QByteArray token = "ab+c/9==";
        int code = 200;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [s, &code] {
                s->readAll();
                const QByteArray rumpf = R"({"message":"ab+c/9== ab\u002Bc\/9\u003D="})";
                s->write("HTTP/1.1 " + QByteArray::number(code) + " X\r\nContent-Length: " + QByteArray::number(rumpf.size()) + "\r\nConnection: close\r\n\r\n" + rumpf);
                s->disconnectFromHost();
            });
        });
        for (const int c : {200, 401}) {
            code = c;
            QTemporaryDir tmp;
            WdsfClient client;
            QVERIFY(client.setzeBasis(QUrl(QStringLiteral("http://127.0.0.1:%1/api/2").arg(server.serverPort()))));
            client.setzeToken(QString::fromLatin1(token));
            client.setzeAufzeichnung(tmp.path());
            (void)hole<WdsfPerson>([&](auto r) { client.person(1, r); });
            const QStringList l = QDir(tmp.path()).entryList(QDir::Files);
            QCOMPARE(l.size(), 1);
            QVERIFY2(l[0].endsWith(QStringLiteral("_person-1_%1.json").arg(c)), qPrintable(l[0]));
            QFile f(tmp.filePath(l[0]));
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), QByteArray("{\"message\":\"*** ***\"}"));
        }
    }

    void zahlenUndDatum()
    {
        QCOMPARE(wdsfZahl(QJsonValue(12)), 12);
        QCOMPARE(wdsfZahl(QJsonValue(QStringLiteral("12"))), 12);
        QCOMPARE(wdsfZahl(QJsonValue()), 0);
        QCOMPARE(wdsfZahl(QJsonValue(QStringLiteral("x"))), 0);
        QCOMPARE(wdsfZahl(QJsonValue(1e300)), 0);
        QCOMPARE(wdsfDatum(QJsonValue(QStringLiteral("2027-03-13T00:00:00"))), QDate(2027, 3, 13));
        QCOMPARE(wdsfDatum(QJsonValue(QStringLiteral("2027-03-13"))), QDate(2027, 3, 13));
        QVERIFY(!wdsfDatum(QJsonValue()).isValid());
    }

    void formWirdGeprueft()
    {
        bool ok = true;
        QVERIFY(liesWdsfLaender("{\"name\":\"GER\"}", &ok).isEmpty());
        QVERIFY(!ok); // Objekt statt Liste
        liesWdsfWettbewerb("[]", &ok);
        QVERIFY(!ok);
        liesWdsfLaender("<html>Wartung</html>", &ok);
        QVERIFY(!ok);
        QCOMPARE(liesWdsfLaender("[]", &ok).size(), 0);
        QVERIFY(ok);
        // Fremde Namen: keine Zeilenumbrüche oder Steuerzeichen in Listen und Ausdrucken
        const auto l = liesWdsfLaender("[{\"name\":\"G\\nE\\tR \"}]", &ok);
        QCOMPARE(l.at(0).name, QStringLiteral("G E R"));
    }

    void status()
    {
        const WdsfStatus s = liesWdsfStatus("{\"code\":\"409\",\"messageId\":1013,\"message\":\"Already registered.\"}");
        QCOMPARE(s.code, 409);
        QCOMPARE(s.nummer, 1013);
        QCOMPARE(s.text, QStringLiteral("Already registered."));
        QCOMPARE(liesWdsfStatus("").nummer, 0);
    }

    void stammlisten()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 3);
        QCOMPARE(l.wert.at(1).name, QStringLiteral("GER"));
        QCOMPARE(l.wert.at(1).iso2, QStringLiteral("DE"));
        QVERIFY(l.wert.at(1).mitgliedsverband && !l.wert.at(2).mitgliedsverband);
        // Eine Stunde gemerkt: der zweite Abruf fragt nicht
        QVERIFY(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).ok());
        QCOMPARE(a.api.anfragen, QStringList{"/country"});
        // Neues Token: Gemerktes gilt nicht mehr
        a.client.setzeToken(QString::fromLatin1(kToken));
        hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(a.api.anfragen.size(), 2);

        const auto g = hole<QList<WdsfAltersgruppe>>([&](auto r) { a.client.altersgruppen(r); });
        QVERIFY(g.ok());
        QCOMPARE(g.wert.at(0).name, QStringLiteral("Youth"));
        QCOMPARE(g.wert.at(0).bisAlter, 18);
        QCOMPARE(g.wert.at(0).geborenAb, QDate(2009, 1, 1));
        QCOMPARE(g.wert.at(0).darfStartenIn, (QStringList{"Adult", "Under 21"}));
        QVERIFY(g.wert.at(0).fuerPaar && !g.wert.at(0).fuerTeam);
        QCOMPARE(a.api.ohneAccept, 0);
    }

    void wettbewerb()
    {
        Aufbau a;
        const auto w = hole<WdsfWettbewerb>([&](auto r) { a.client.wettbewerb(1001, r); });
        QVERIFY(w.ok());
        QCOMPARE(w.wert.id, 1001);
        QCOMPARE(w.wert.disziplin, QStringLiteral("Latin"));
        QCOMPARE(w.wert.datum, QDate(2027, 3, 13));
        QCOMPARE(w.wert.koeffizient, 1.25);
        QCOMPARE(w.wert.gruppe, 5);
        QCOMPARE(w.wert.art, QStringLiteral("WORLD OPEN NS")); // heißt im Einzelabruf „type“
        QCOMPARE(w.wert.geaendert.toUTC().toString(Qt::ISODate), QStringLiteral("2027-01-02T03:04:05Z"));
        const auto fehlt = hole<WdsfWettbewerb>([&](auto r) { a.client.wettbewerb(5, r); });
        QCOMPARE(fehlt.fehler.art, WdsfFehler::Art::NichtGefunden);
        QCOMPARE(fehlt.fehler.nummer, 3000);
    }

    // Eine ganze Veranstaltung: Gruppe suchen, ihre Wettbewerbe holen.
    void veranstaltung()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfGruppe>>(
            [&](auto r) { a.client.gruppen(QStringLiteral("Musterstadt"), QDate(2027, 3, 1), QDate(2027, 3, 31), r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 1);
        QCOMPARE(l.wert.at(0).von, QDate(2027, 3, 13));
        QCOMPARE(a.api.anfragen.at(0), QStringLiteral("/group?Location=Musterstadt&FromDate=2027-03-01&ToDate=2027-03-31"));
        const auto g = hole<WdsfGruppe>([&](auto r) { a.client.gruppe(l.wert.at(0).id, r); });
        QCOMPARE(g.wert.ort, QStringLiteral("Musterstadt"));
        QCOMPARE(g.wert.bis, QDate(2027, 3, 14));
        QCOMPARE(g.wert.wettbewerbe, (QList<int>{1000, 1001}));
        WdsfWettbewerbFilter f;
        f.gruppe = g.wert.id;
        const auto w = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe(f, r); });
        QCOMPARE(w.wert.size(), 2);
        QVERIFY(a.api.anfragen.at(2).startsWith(QStringLiteral("/competition?GroupId=5&")));
    }

    void seiten_data()
    {
        QTest::addColumn<int>("zaehlung");
        QTest::addColumn<int>("anzahl");
        QTest::addColumn<int>("groessteSeite");
        for (int z = 0; z < 3; ++z)
            for (int n : {0, 1, 37, 100, 250})
                for (int g : {100, 40})
                    QTest::addRow("zaehlung %d, %d Einträge, Seite höchstens %d", z, n, g) << z << n << g;
    }
    // Jeder Eintrag genau einmal, gleich wie die API Seiten zählt und begrenzt.
    void seiten()
    {
        QFETCH(int, zaehlung);
        QFETCH(int, anzahl);
        QFETCH(int, groessteSeite);
        Aufbau a;
        a.api.seiten = static_cast<WdsfAttrappe::Seiten>(zaehlung);
        a.api.wettbewerbe = anzahl;
        a.api.groessteSeite = groessteSeite;
        const auto e = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe({}, r); });
        QVERIFY2(e.ok(), qPrintable(e.fehler.text));
        QCOMPARE(e.wert.size(), anzahl);
        QSet<int> ids;
        for (const WdsfWettbewerb &w : e.wert)
            ids.insert(w.id);
        QCOMPARE(ids.size(), anzahl);
        QVERIFY(a.api.anfragen.size() <= anzahl / groessteSeite + 3);
    }

    void wettbewerbsfilter()
    {
        Aufbau a;
        WdsfWettbewerbFilter f;
        f.von = QDate(2027, 3, 1);
        f.bis = QDate(2027, 3, 31);
        f.ort = QStringLiteral("Müster & Stadt+1");
        f.status = {QStringLiteral("Registering"), QStringLiteral("InProgress")};
        f.weltrangliste = true;
        const auto e = hole<QList<WdsfWettbewerb>>([&](auto r) { a.client.wettbewerbe(f, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 3);
        QCOMPARE(e.wert.at(0).art, QStringLiteral("International Open"));
        // Sonderzeichen kommen ganz an, Status wird wiederholt
        QCOMPARE(a.api.anfragen.at(0),
                 QStringLiteral("/competition?From=2027-03-01&To=2027-03-31&Location=Müster & Stadt+1&WorldRanking=true"
                                "&Status=Registering&Status=InProgress&Page=0&PageSize=100"));
    }

    void startliste()
    {
        Aufbau a;
        const auto l = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4711, r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 2);
        QCOMPARE(l.wert.at(0).art, WdsfTeilnehmerart::Paar);
        QCOMPARE(l.wert.at(0).startnummer, 12);
        QCOMPARE(l.wert.at(0).status, QStringLiteral("Present"));
        QCOMPARE(l.wert.at(1).id, 502); // als Text geliefert
        QCOMPARE(l.wert.at(1).startnummer, 0);
        const auto t = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(4712, r); });
        QCOMPARE(t.wert.at(0).art, WdsfTeilnehmerart::Team);
        QCOMPARE(t.wert.at(0).teamart, QStringLiteral("Formation"));
        // Ohne Wettbewerb lehnt die WDSF ab; die Nummer der Meldung kommt durch
        const auto ohne = hole<QList<WdsfTeilnehmer>>([&](auto r) { a.client.teilnehmerliste(0, r); });
        QCOMPARE(ohne.fehler.art, WdsfFehler::Art::Abgewiesen);
        QCOMPARE(ohne.fehler.nummer, 1000);
        QVERIFY(ohne.fehler.text.contains(QStringLiteral("1000")));
    }

    void teilnehmerMitWertungen()
    {
        Aufbau a;
        const auto e = hole<WdsfTeilnehmer>([&](auto r) { a.client.teilnehmer(501, r); });
        QVERIFY(e.ok());
        const WdsfTeilnehmer &t = e.wert;
        QCOMPARE(t.paarId, QStringLiteral("rls-1234"));
        QCOMPARE(t.platz, 3);
        QCOMPARE(t.basispunkte, 312.5);
        QCOMPARE(t.wettbewerb, 4711);
        QCOMPARE(t.athleten.size(), 2);
        QCOMPARE(t.athleten.at(1).min, 10000002);
        QCOMPARE(t.athleten.at(0).geburtsjahr, 1999);
        QCOMPARE(t.trainerliste.size(), 1);
        QVERIFY(t.trainerliste.at(0).gesperrt);
        QCOMPARE(t.runden.size(), 2);
        QCOMPARE(t.runden.at(0).name, QStringLiteral("1"));
        QCOMPARE(t.runden.at(0).weiter, 24);
        QCOMPARE(t.runden.at(0).kreuzeVerlangt, 0);
        const auto &kreuze = t.runden.at(0).taenze.at(0).wertungen;
        QCOMPARE(kreuze.size(), 2);
        QCOMPARE(kreuze.at(1).art, QStringLiteral("mark"));
        QCOMPARE(kreuze.at(1).wertungsrichter, 9002);
        QVERIFY(kreuze.at(1).gesetzt && !kreuze.at(0).gesetzt);
        const WdsfTanz &finale = t.runden.at(1).taenze.at(0);
        QVERIFY(finale.gruppentanz);
        QCOMPARE(t.runden.at(1).maxAbweichung, 1.5);
        QCOMPARE(finale.wertungen.at(0).platz, 3);
        QVERIFY(finale.wertungen.at(0).komponenten.isEmpty());
        const WdsfWertung &p = finale.wertungen.at(2);
        QCOMPARE(p.art, QStringLiteral("onScaleSkating"));
        QCOMPARE(p.komponenten.value("tq"), 8.5);
        QCOMPARE(p.komponenten.value("mm"), 9.25); // als Text geliefert
        QCOMPARE(p.komponenten.size(), 5);         // tq, mm, ps, cp, reduction
    }

    void offizielle()
    {
        Aufbau a;
        const auto kurz = hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielle(4711, r); });
        QCOMPARE(kurz.wert.size(), 4);
        QVERIFY(kurz.wert.at(1).aufgabe.isEmpty());
        a.api.anfragen.clear();
        const auto e = hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielleGanz(4711, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 4);
        QCOMPARE(e.wert.at(0).aufgabe, QStringLiteral("Chairman"));
        QVERIFY(e.wert.at(0).kennung.isEmpty());
        QCOMPARE(e.wert.at(2).aufgabe, QStringLiteral("Adjudicator"));
        QCOMPARE(e.wert.at(2).kennung, QStringLiteral("B"));
        QCOMPARE(e.wert.at(2).min, 10090002);
        QCOMPARE(e.wert.at(2).id, 9002);
        QCOMPARE(a.api.anfragen.size(), 5);
    }

    void personenUndPaare()
    {
        Aufbau a;
        const auto p = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QVERIFY(p.ok());
        QCOMPARE(p.wert.min, 10000001);
        QCOMPARE(p.wert.name, QStringLiteral("Max Muster"));
        QCOMPARE(p.wert.rufname, QStringLiteral("Maxi"));
        QCOMPARE(p.wert.lizenzen.size(), 2);
        QCOMPARE(p.wert.lizenzen.at(0).status, QStringLiteral("Active"));
        QCOMPARE(p.wert.lizenzen.at(0).gueltigBis, QDate(2027, 12, 31));
        QCOMPARE(p.wert.lizenzen.at(0).meisterschaftGesperrtBis, QDate(2027, 6, 30));
        QVERIFY(!p.wert.lizenzen.at(0).ranglisteGesperrtBis.isValid());
        QCOMPARE(p.wert.lizenzen.at(0).disziplinen, (QStringList{"Latin", "Standard"}));
        QCOMPARE(p.wert.lizenzen.at(1).art, QStringLiteral("Adjudicator"));
        // Unbekannte MIN: Die WDSF antwortet mit 409 und einer Meldung
        const auto fehlt = hole<WdsfPerson>([&](auto r) { a.client.person(5, r); });
        QCOMPARE(fehlt.fehler.art, WdsfFehler::Art::Abgewiesen);
        QCOMPARE(fehlt.fehler.nummer, 9000);

        WdsfPersonenFilter f;
        f.name = QStringLiteral("Muster");
        f.phonetisch = true;
        f.art = QStringLiteral("Adjudicator");
        const auto l = hole<QList<WdsfPerson>>([&](auto r) { a.client.personen(f, r); });
        QVERIFY(l.ok());
        QCOMPARE(l.wert.size(), 1);
        QCOMPARE(l.wert.at(0).name, QStringLiteral("Muster, Max"));
        QVERIFY(l.wert.at(0).vorname.isEmpty());
        QCOMPARE(l.wert.at(0).aktivesPaar, QStringLiteral("rls-1234"));
        QVERIFY(a.api.anfragen.at(2).startsWith(QStringLiteral("/person?name=Muster&type=Adjudicator&phonetic=true&page=0")));

        const auto ex = hole<QList<WdsfPerson>>([&](auto r) { a.client.personenExport({}, r); });
        QCOMPARE(ex.wert.size(), 2);
        QCOMPARE(ex.wert.at(1).nachname, QStringLiteral("Beispiel"));
        QCOMPARE(ex.wert.at(1).lizenzen.size(), 2);

        const auto paar = hole<WdsfPaar>([&](auto r) { a.client.paar(QStringLiteral("rls-1234"), r); });
        QVERIFY(paar.ok());
        QCOMPARE(paar.wert.id, QStringLiteral("rls-1234"));
        QCOMPARE(paar.wert.minHerr, 10000001);
        QCOMPARE(paar.wert.minDame, 10000002);
        QCOMPARE(paar.wert.altersgruppe, QStringLiteral("Adult"));
        QCOMPARE(paar.wert.ranglisteGesperrtBis, QDate(2027, 5, 1));
        WdsfPaarFilter pf;
        pf.min = QStringLiteral("10000001+10000002");
        const auto paare = hole<QList<WdsfPaar>>([&](auto r) { a.client.paare(pf, r); });
        QCOMPARE(paare.wert.at(0).altersgruppe, QStringLiteral("Adult"));
        QVERIFY(a.api.anfragen.last().startsWith(QStringLiteral("/couple?min=10000001+10000002&")));
        const auto pex = hole<QList<WdsfPaar>>([&](auto r) { a.client.paareExport(r); });
        QCOMPARE(pex.wert.at(0).name, QStringLiteral("Max Muster - Erika Beispiel"));
        QCOMPARE(pex.wert.at(0).nachnameDame, QStringLiteral("Beispiel"));
        QCOMPARE(pex.wert.at(0).minDame, 10000002);
        QCOMPARE(pex.wert.at(0).altersgruppe, QStringLiteral("Adult"));

        const auto team = hole<WdsfTeam>([&](auto r) { a.client.team(301, r); });
        QCOMPARE(team.wert.mitglieder.at(0).min, 10000001);
        QCOMPARE(team.wert.mitglieder.at(0).gueltigBis, QDate(2027, 12, 31));
        QCOMPARE(hole<QList<WdsfTeam>>([&](auto r) { a.client.teams(QStringLiteral("TSC"), {}, r); }).wert.size(), 1);
    }

    void ranglisteUndStartpruefung()
    {
        Aufbau a;
        WdsfRanglistenFilter f{QStringLiteral("Adult"), QStringLiteral("Latin"), QStringLiteral("General"), {}, QDate(2027, 1, 1), 50, {}};
        const auto e = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste(f, r); });
        QVERIFY(e.ok());
        QCOMPARE(e.wert.size(), 2);
        QCOMPARE(e.wert.at(0).punkte, 1840);
        QCOMPARE(e.wert.at(0).paarId, QStringLiteral("rls-1234"));
        QCOMPARE(e.wert.at(1).minDame, 10000004);
        QCOMPARE(a.api.anfragen.at(0), QStringLiteral("/ranking?ageGroup=Adult&discipline=Latin&division=General&date=2027-01-01&limit=50"));
        f.disziplin = QStringLiteral("Breaking");
        const auto einzel = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste(f, r); });
        QCOMPARE(einzel.wert.at(0).art, WdsfTeilnehmerart::Einzel);
        QCOMPARE(einzel.wert.at(0).min, 10000009);
        const auto ohne = hole<QList<WdsfRanglistenplatz>>([&](auto r) { a.client.rangliste({}, r); });
        QCOMPARE(ohne.fehler.nummer, 9700);

        const auto s = hole<QList<WdsfStartpruefung>>([&](auto r) { a.client.startpruefung({10000001, 10000002}, {4711, 4712}, r); });
        QVERIFY(s.ok());
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("/age/CheckForCompetition/10000001,10000002/4711,4712"));
        QVERIFY(s.wert.at(0).erlaubt && !s.wert.at(1).erlaubt);
        QVERIFY(!s.wert.at(1).grund.isEmpty());
    }

    // --- Schutz des Tokens -------------------------------------------------

    void ohneTokenGehtNichtsHinaus()
    {
        Aufbau a;
        a.client.setzeToken(QStringLiteral("  "));
        QVERIFY(!a.client.hatToken());
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::KeinToken);
        QVERIFY(a.api.anfragen.isEmpty());
    }

    void falschesToken()
    {
        Aufbau a;
        a.client.setzeToken(QStringLiteral("falsch-456"));
        const auto e = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Token);
        QCOMPARE(e.fehler.http, 401);
        QVERIFY(!e.fehler.text.contains(QStringLiteral("falsch-456")));
        bool ok = true;
        QString text;
        a.client.pruefeVerbindung([&](bool o, const QString &t) {
            ok = o;
            text = t;
        });
        QTRY_VERIFY(!text.isEmpty());
        QVERIFY(!ok);
        a.client.setzeToken(QString::fromLatin1(kToken));
        text.clear();
        a.client.pruefeVerbindung([&](bool o, const QString &t) {
            ok = o;
            text = t;
        });
        QTRY_VERIFY(!text.isEmpty());
        QVERIFY(ok);
    }

    void adresse()
    {
        QCOMPARE(wdsfBasis().toString(), QStringLiteral("https://api.wdsf.org/api/2"));
        QCOMPARE(wdsfBasis(QStringLiteral("api.example.org/api/2/")).toString(), QStringLiteral("https://api.example.org/api/2"));
        QString grund;
        QVERIFY(!wdsfBasis(QStringLiteral("http://api.example.org/api/2"), &grund).isValid()); // Token ginge offen durchs Netz
        QVERIFY(!grund.isEmpty());
        QVERIFY(!wdsfBasis(QStringLiteral("https://nutzer:kennwort@api.example.org")).isValid());
        QVERIFY(wdsfBasis(QStringLiteral("http://127.0.0.1:8096/api/2")).isValid());
        WdsfClient c;
        QVERIFY(!c.setzeBasis(QUrl(QStringLiteral("http://api.example.org/api/2"))));
    }

    void weiterleitungWirdNichtBefolgt()
    {
        Aufbau a;
        a.api.leiteWeiter = true;
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Antwort);
        QCOMPARE(a.api.fremd, 0); // das Token ist nicht beim Ziel angekommen
    }

    // --- Störungen und Abstände -------------------------------------------

    void zuVieleAnfragen()
    {
        Aufbau a;
        a.api.antworte429 = 2;
        a.api.retryAfter = 0;
        const auto e = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QVERIFY(e.ok()); // nach der genannten Wartezeit wiederholt
        QCOMPARE(a.api.anfragen.size(), 3);
        // Hört es nicht auf, wird nicht endlos wiederholt
        a.client.setzeToken(QString::fromLatin1(kToken));
        a.api.antworte429 = 100;
        const auto f = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(f.fehler.art, WdsfFehler::Art::ZuVieleAnfragen);
        QCOMPARE(f.fehler.nummer, 10100);
        QCOMPARE(a.api.anfragen.size(), 6);
        // Verlangt die WDSF mehr Geduld als erlaubt, sofort melden statt hängen
        a.api.retryAfter = 3600;
        const int vorher = a.api.anfragen.size();
        const auto g = hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); });
        QCOMPARE(g.fehler.art, WdsfFehler::Art::ZuVieleAnfragen);
        QCOMPARE(a.api.anfragen.size(), vorher + 1);
    }

    void serverfehlerUndUnlesbares()
    {
        Aufbau a;
        a.api.antworteMit = 500;
        const auto e = hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); });
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Server);
        QCOMPARE(e.fehler.nummer, 10001);
        a.api.antworteMit = 403;
        QCOMPARE(hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); }).fehler.art, WdsfFehler::Art::Verboten);
        a.api.antworteMit = 0;
        // Antwortet etwas anderes als die API (hier: der Nachbau unter falschem Pfad)
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://localhost:%1/gibtesnicht").arg(a.api.port()))));
        a.client.setzeToken(QString::fromLatin1(kToken));
        QCOMPARE(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).fehler.art, WdsfFehler::Art::NichtGefunden);
        // Niemand hört
        a.api.~WdsfAttrappe();
        new (&a.api) WdsfAttrappe(kToken);
        QCOMPARE(hole<QList<WdsfLand>>([&](auto r) { a.client.laender(r); }).fehler.art, WdsfFehler::Art::Netz);
    }

    void abstaendeUndReihenfolge()
    {
        Aufbau a;
        a.client.setzeAbstaende(3000, 0, 0, 0, 5000); // reichlich: emuliert auf Windows für ARM dauern die Abrufe länger
        QStringList fertig;
        QElapsedTimer uhr;
        uhr.start();
        qint64 zweiterExport = 0;
        a.client.paareExport([&](const auto &) { fertig << "export1"; });
        a.client.paareExport([&](const auto &) {
            fertig << "export2";
            zweiterExport = uhr.elapsed();
        });
        // Ein anderer Export und Einzelabrufe warten nicht auf den gebremsten
        a.client.personenExport({}, [&](const auto &) { fertig << "personen"; });
        a.client.person(10000001, [&](const auto &) { fertig << "person"; });
        QCOMPARE(a.client.wartend(), 4);
        QTRY_COMPARE_WITH_TIMEOUT(fertig.size(), 4, 15000);
        QCOMPARE(fertig, (QStringList{"export1", "personen", "person", "export2"}));
        QVERIFY2(zweiterExport >= 2900, qPrintable(QString::number(zweiterExport)));
        QCOMPARE(a.client.wartend(), 0);
    }

    void abbrechen()
    {
        Aufbau a;
        int antworten = 0;
        for (int i = 0; i < 5; ++i)
            a.client.person(10000001 + i, [&](const auto &) { ++antworten; });
        a.client.abbrechen();
        QCOMPARE(a.client.wartend(), 0);
        QTest::qWait(200);
        QCOMPARE(antworten, 0);
        // Danach geht es normal weiter
        QVERIFY(hole<WdsfPerson>([&](auto r) { a.client.person(10000001, r); }).ok());
        // Ein Rückruf darf den Client löschen
        auto *c = new WdsfClient;
        c->setzeBasis(QUrl(a.api.basis()));
        c->setzeToken(QString::fromLatin1(kToken));
        bool da = false;
        c->person(10000001, [&](const auto &) {
            delete c;
            da = true;
        });
        QTRY_VERIFY(da);
    }
    // --- Veranstaltung übernehmen (wdsfimport.h) ---------------------------------
    void begriffeDerWdsf()
    {
        QCOMPARE(wdsfTurnierart(QStringLiteral("LATIN")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("Ten Dance")), QStringLiteral("Kombination"));
        // Fremde Disziplinen behalten ihren Namen als Turnierart; nur ohne Disziplin geht nichts.
        QCOMPARE(wdsfTurnierart(QStringLiteral("BREAKING")), QStringLiteral("Breaking"));
        QVERIFY(!wdsfDisziplinBekannt(QStringLiteral("BREAKING")) && wdsfTurnierart(QString()).isEmpty());
        QCOMPARE(wdsfTurnierart(QStringLiteral("SALSA SHINE")), QStringLiteral("Salsa Shine"));
        QCOMPARE(wdsfWettbewerbsart(QStringLiteral("TEN DANCE")), QStringLiteral("Einzel"));
        // Professional Division und Rising Star tanzen dieselben Tänze.
        QCOMPARE(wdsfTurnierart(QStringLiteral("PD STANDARD")), QStringLiteral("Standard"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("PD TEN DANCE")), QStringLiteral("Kombination"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("RISING STAR LATIN")), QStringLiteral("Latein"));
        QVERIFY(wdsfDisziplinBekannt(QStringLiteral("PD LATIN")));
        QCOMPARE(wdsfTurnierart(QStringLiteral("FORMATION LATIN")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("Formation Standard")), QStringLiteral("Standard"));
        QCOMPARE(wdsfWettbewerbsart(QStringLiteral("FORMATION LATIN")), QStringLiteral("Formation"));
        QCOMPARE(wdsfWettbewerbsart(QStringLiteral("LATIN")), QStringLiteral("Einzel"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("SOLO LATIN")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("Solo Standard")), QStringLiteral("Standard"));
        QCOMPARE(wdsfWettbewerbsart(QStringLiteral("SOLO LATIN")), QStringLiteral("Einzel"));
        QVERIFY(wdsfSolo(QStringLiteral("SOLO LATIN")));
        QVERIFY(!wdsfSolo(QStringLiteral("LATIN")));
        // Wettbewerbe über einen einzelnen Tanz, für Solo und für Paare (Athen 2027).
        QCOMPARE(wdsfEinzeltanz(QStringLiteral("SOLo JIVE")), QStringLiteral("Jive"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("SOLO CHA CHA CHA")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("PASO DOBLE")), QStringLiteral("Latein"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("SOLO WALTZ")), QStringLiteral("Standard"));
        QCOMPARE(wdsfEinzeltanz(QStringLiteral("SOLO WALTZ")), QStringLiteral("Langsamer Walzer"));
        QCOMPARE(wdsfTurnierart(QStringLiteral("TANGO")), QStringLiteral("Standard"));
        QVERIFY(wdsfSolo(QStringLiteral("SOLO TANGO")) && !wdsfSolo(QStringLiteral("SAMBA")));
        QVERIFY(wdsfEinzeltanz(QStringLiteral("SOLO LATIN")).isEmpty() && wdsfEinzeltanz(QStringLiteral("BREAKING")).isEmpty());
        {
            WdsfVeranstaltungsdaten alle;
            WdsfWettbewerbsdaten samba;
            samba.wettbewerb.id = 70338;
            samba.wettbewerb.name = QStringLiteral("1 Dance Basic Solo Samba Female Youth in Athens - Greece on 23/01/2027");
            samba.wettbewerb.disziplin = QStringLiteral("SOLO SAMBA");
            samba.wettbewerb.altersgruppe = QStringLiteral("YOUTH");
            samba.wettbewerb.art = QStringLiteral("CUSTOM");
            samba.wettbewerb.datum = QDate(2027, 1, 23);
            WdsfWettbewerbsdaten tango = samba;
            tango.wettbewerb.id = 70339;
            tango.wettbewerb.name.clear();
            tango.wettbewerb.disziplin = QStringLiteral("TANGO");
            alle.wettbewerbe = {samba, tango};
            const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Athen"));
            QCOMPARE(v.turniere.size(), size_t(2));
            QCOMPARE(v.turniere[0].taenze, (std::vector<std::string>{"Samba"}));
            QCOMPARE(v.turniere[0].turnierart, std::string("Latein"));
            QCOMPARE(v.turniere[0].titel, std::string("1 Dance Basic Solo Samba Female Youth"));
            QCOMPARE(v.turniere[1].taenze, (std::vector<std::string>{"Tango"}));
            QCOMPARE(v.turniere[1].turnierart, std::string("Standard"));
            QCOMPARE(v.turniere[1].titel, std::string("Tango Youth"));
            // Fremde Disziplin und Professional Division
            WdsfWettbewerbsdaten shine = samba, pd = samba;
            shine.wettbewerb.name = QStringLiteral("WDSF Open Salsa Shine Solo Female Juvenile in Alicante - Spain on 09/10/2026");
            shine.wettbewerb.disziplin = QStringLiteral("SALSA SHINE");
            pd.wettbewerb.name = QStringLiteral("WDSF World Championship PD Standard Adult in Leipzig - Germany on 10/10/2026");
            pd.wettbewerb.disziplin = QStringLiteral("PD STANDARD");
            pd.wettbewerb.art = QStringLiteral("WORLD CHAMPIONSHIP");
            pd.wettbewerb.altersgruppe = QStringLiteral("ADULT");
            WdsfWettbewerbsdaten team = samba; // Bühnendisziplin mit Teams: an Altersgruppe und Name erkennbar
            team.wettbewerb.name = QStringLiteral("WDSF Open Jazz Dance Small Team Juvenile in Istanbul - Türkiye on 12/11/2026");
            team.wettbewerb.disziplin = QStringLiteral("JAZZ");
            team.wettbewerb.altersgruppe = QStringLiteral("JUVENILE T");
            alle.wettbewerbe = {shine, pd, team};
            WdsfImportbericht b;
            const Veranstaltung w = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
            QCOMPARE(w.turniere.size(), size_t(3));
            QCOMPARE(w.turniere[2].wettbewerbsart, std::string("Stage Small Team"));
            QCOMPARE(w.turniere[2].turnierart, std::string("Jazz"));
            QCOMPARE(w.turniere[2].taenze, (std::vector<std::string>{"Vortrag"}));
            QCOMPARE(w.turniere[0].wettbewerbsart, std::string("Caribbean Shine Solo weiblich"));
            QCOMPARE(w.turniere[0].turnierart, std::string("Salsa Shine"));
            QCOMPARE(w.turniere[0].taenze, (std::vector<std::string>{"Salsa Shine"}));
            QCOMPARE(w.turniere[0].titel, std::string("WDSF Open Salsa Shine Solo Female Juvenile"));
            QCOMPARE(w.turniere[1].turnierart, std::string("Standard"));
            QCOMPARE(w.turniere[1].taenze.size(), size_t(5));
            QCOMPARE(w.turniere[1].titel, std::string("WDSF World Championship PD Standard Adult"));
            QCOMPARE(w.turniere[1].wettbewerbsart, std::string("Einzel"));
            QCOMPARE(w.turniere[1].turnierform, std::string("WDSF PD WM"));
            QCOMPARE(w.turniere[1].startgruppe, std::string("PD Adult"));
            QVERIFY2(!b.hinweise.join(' ').contains(QStringLiteral("Salsa Shine")), qPrintable(b.hinweise.join(' ')));
            // Was das Regelwerk nicht führt, bleibt erkennbar und steht im Bericht.
            WdsfWettbewerbsdaten fremd = samba;
            fremd.wettbewerb.name = QStringLiteral("WDSF Open Pole Dance Adult in Wien - Austria on 09/10/2027");
            fremd.wettbewerb.disziplin = QStringLiteral("POLE DANCE");
            alle.wettbewerbe = {fremd};
            const Veranstaltung x = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
            QCOMPARE(x.turniere[0].wettbewerbsart, std::string("Einzel"));
            QCOMPARE(x.turniere[0].turnierart, std::string("Pole Dance"));
            QVERIFY2(b.hinweise.join(' ').contains(QStringLiteral("Pole Dance")), qPrintable(b.hinweise.join(' ')));
            // Befund WR-4: Eine Turnierform, die das Regelwerk nicht führt, steht einmal im Bericht und vor dem Start.
            WdsfWettbewerbsdaten form = pd;
            form.wettbewerb.disziplin = QStringLiteral("LATIN");
            form.wettbewerb.name = QStringLiteral("WDSF Festival Latin Adult in Wien - Austria on 09/10/2027");
            form.wettbewerb.art = QStringLiteral("FESTIVAL CUP");
            WdsfWettbewerbsdaten form2 = form;
            form2.wettbewerb.id = form.wettbewerb.id + 1;
            alle.wettbewerbe = {form, form2};
            const Veranstaltung y = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
            QCOMPARE(b.hinweise.filter(QStringLiteral("Die Turnierform „WDSF Festival Cup“")).size(), 1);
            Ablaufkontext k;
            k.wettbewerbsart = regelnDesTurniers(y, y.turniere[0]).wettbewerbsart(y.turniere[0].wettbewerbsart);
            const auto genannt = [&k](const Veranstaltung &q) {
                const auto l = starthinweise(q, q.turniere[0], k);
                return std::any_of(l.begin(), l.end(), [](const Starthinweis &h) { return h.text.find("kennt das Regelwerk nicht") != std::string::npos; });
            };
            QVERIFY(genannt(y));
            // Bekannte Formen bleiben ohne Hinweis.
            form.wettbewerb.art = QStringLiteral("OPEN");
            alle.wettbewerbe = {form};
            const Veranstaltung z = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
            QVERIFY(b.hinweise.filter(QStringLiteral("Die Turnierform")).isEmpty() && !genannt(z));
        }
        QCOMPARE(wdsfStartgruppe(QStringLiteral("JUNIOR II")), QStringLiteral("Junior II"));
        QCOMPARE(wdsfStartgruppe(QStringLiteral("UNDER 21")), QStringLiteral("Under 21"));
        // Zusammengelegte Gruppen wie in der Regeldatei, sonst gilt die Gruppe als nicht geführt.
        QCOMPARE(wdsfStartgruppe(QStringLiteral("JUVENILE I/II")), QStringLiteral("Juvenile I/II"));
        QCOMPARE(wdsfStartgruppe(QStringLiteral("JUNIOR I/II")), QStringLiteral("Junior I/II"));
        QCOMPARE(wdsfStartgruppe(QStringLiteral("PD MASTER CLASS I")), QStringLiteral("PD Master Class I"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("OPEN")), QStringLiteral("WDSF Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("WORLD OPEN NS")), QStringLiteral("WDSF World Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("International Open")), QStringLiteral("WDSF International Open"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("WORLD CHAMPIONSHIP")), QStringLiteral("WDSF WM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("EUROPE CHAMPIONSHIP")), QStringLiteral("WDSF KM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("BALK CHAMPIONSHIP")), QStringLiteral("WDSF SubKM"));
        QCOMPARE(wdsfTurnierform(QStringLiteral("EUROPE CUP")), QStringLiteral("WDSF Continental Cup"));
        // Unbekanntes bleibt als WDSF-Turnier erkennbar.
        QCOMPARE(wdsfTurnierform(QStringLiteral("DSE CHILDREN GP")), QStringLiteral("WDSF Dse Children Gp"));
    }

    // Disziplin und Name des Wettbewerbs → Wettbewerbsart und Turnierart der Fassung 2027.
    void artenDerWdsf_data()
    {
        QTest::addColumn<QString>("disziplin");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("art");
        QTest::addColumn<QString>("turnierart");
        const auto z = [](const char *d, const char *n, const char *a, const char *t) {
            QTest::addRow("%s / %s", d, n) << QString::fromUtf8(d) << QString::fromUtf8(n) << QString::fromUtf8(a) << QString::fromUtf8(t);
        };
        z("LATIN", "WDSF Open Latin Adult", "", ""); // Paare und Formation laufen über wdsfWettbewerbsart
        z("FORMATION LATIN", "WDSF World Championship Formation Latin Adult", "", "");
        z("SOLO LATIN", "WDSF Open Solo Latin Female Junior I", "SoloWeiblich", "Latein");
        z("SOLO STANDARD", "WDSF Open Solo Standard Male Junior I", "SoloMaennlich", "Standard");
        z("SOLO LATIN", "WDSF Open Solo Latin Junior I", "", "");
        z("SYNCHRO LATIN", "WDSF Open Synchro Latin Duo Female Youth", "Synchro Duo weiblich", "Latein");
        z("SYNCHRO STANDARD", "WDSF Open Synchro Standard Small Team Youth", "Synchro Small Team", "Standard");
        z("SYNCHRO LATIN", "WDSF Open Synchro Latin Trio Mix Youth", "Synchro Trio mix", "Latein");
        z("CHOREOGRAPHIC LATIN", "WDSF Open Choreographic Latin Big Team", "Choreographic Big Team", "Latein");
        z("SHOWDANCE STANDARD", "WDSF World Championship Showdance Standard Adult", "ShowDance", "Standard");
        z("SHOWDANCE LATIN", "WDSF World Championship Showdance Latin Adult", "ShowDance", "Latein");
        z("CARIBBEAN SHOW DANCE", "WDSF Open Caribbean Show Dance Adult", "Caribbean Show Dance", "Caribbean Show Dance");
        z("CARIBBEAN SHOW DANCE", "WDSF Open Caribbean Show Dance Small Team Adult", "Caribbean Show Dance Small Team", "Caribbean Show Dance");
        z("SHOW DANCE", "WDSF Open Show Dance Duo Adult", "Stage Show Dance Duo", "Show Dance");
        z("SALSA", "WDSF Open Salsa on 1 Adult", "Caribbean Einzeltanz", "Salsa on 1");
        z("SALSA ONE", "WDSF Open Salsa One Adult", "Caribbean Einzeltanz", "Salsa on 1");
        z("SALSA TWO", "WDSF Open Salsa Two Adult", "Caribbean Einzeltanz", "Salsa on 2");
        z("SHOW DANCE STAGE", "WDSF Open Show Dance Stage Small Team Adult", "Stage Show Dance Small Team", "Show Dance");
        z("SALSA", "WDSF Open Salsa Adult", "", ""); // auf 1 oder auf 2?
        z("BACHATA", "WDSF Open Bachata Adult", "Caribbean Einzeltanz", "Bachata");
        z("BACHATA SHINE", "WDSF Open Bachata Shine Solo Male Adult", "Caribbean Shine Solo männlich", "Bachata Shine");
        z("CARIBBEAN DANCES", "WDSF Open Caribbean Dances Adult", "Caribbean Dances", "Caribbean Dances");
        z("RUEDA DE CASINO", "WDSF Open Rueda de Casino Small Team", "Rueda de Casino Small Team", "Rueda de Casino");
        z("JAZZ", "WDSF Open Jazz Dance Small Team Juvenile", "Stage Small Team", "Jazz");
        z("TAP", "WDSF Open Tap Duo Adult", "Stage Duo", "Tap");
        z("HIP HOP", "WDSF Open Hip Hop Choreography Duo Adult", "Hip Hop Choreography Duo", "Hip Hop Choreography");
        z("HIP HOP", "WDSF Open Hip Hop Freestyle Solo Adult", "Hip Hop Freestyle", "Hip Hop Freestyle");
        z("BREAKING", "WDSF Open Breaking Adult", "Breaking", "Breaking");
        z("DISCO DANCE", "WDSF Open Disco Dance Solo Female Adult", "Disco Dance Solo", "Disco Dance");
        z("DISCO DANCE FREESTYLE", "WDSF Open Disco Dance Freestyle Solo Adult", "Acrobatic Disco Dance Solo", "Acrobatic Disco Dance");
        z("DISCO SLOW", "WDSF Open Disco Slow Duo Youth", "Disco Slow Duo", "Disco Slow");
        z("TECHNO", "WDSF Open Techno Solo Male Adult", "Techno Solo männlich", "Techno");
        z("TECHNO", "WDSF Open Techno Small Team Adult", "Street Small Team", "Techno");
        z("FLAMENCO", "WDSF Open Flamenco Duo Adult", "Flamenco Duo", "Flamenco");
        z("FLAMENCO", "WDSF Open Flamenco Solo Triple Dance Adult", "Flamenco Solo Triple Dance", "Flamenco");
        z("FLAMENCO", "WDSF Open Flamenco Trio Adult", "Folklore Trio", "Flamenco");
        z("SMOOTH", "WDSF Open Smooth Adult", "Einzel", "Smooth");
        z("POLE DANCE", "WDSF Open Pole Dance Adult", "", "");
    }
    void artenDerWdsf()
    {
        QFETCH(QString, disziplin);
        QFETCH(QString, name);
        QFETCH(QString, art);
        QFETCH(QString, turnierart);
        const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(r);
        WdsfWettbewerb w;
        w.disziplin = disziplin;
        w.name = name + QStringLiteral(" in Musterstadt - Latin on 09/10/2027"); // der Ort zählt nicht mit
        const WdsfArt a = wdsfArtDesWettbewerbs(w, *r);
        QCOMPARE(QString::fromStdString(a.wettbewerbsart), art);
        QCOMPARE(QString::fromStdString(a.turnierart), turnierart);
        // Die Fassung 2026 kennt die neuen Arten nicht.
        if (const Regelwerk *alt = findeRegelwerk(Verband::WDSF, "2026"); alt && art.startsWith(QStringLiteral("Stage")))
            QVERIFY(wdsfArtDesWettbewerbs(w, *alt).wettbewerbsart.empty());
    }

    void formenUndGruppenDerWdsf()
    {
        const Regelwerk *r = findeRegelwerk(Verband::WDSF, "2027");
        QVERIFY(r);
        const auto f = [&](const char *disziplin, const char *art, const char *gruppe, const char *name = "") {
            WdsfWettbewerb w;
            w.disziplin = QLatin1String(disziplin);
            w.art = QLatin1String(art);
            w.altersgruppe = QLatin1String(gruppe);
            w.name = QLatin1String(name);
            const auto [form, startgruppe] = wdsfFormUndGruppe(w, *r);
            return QString::fromStdString(form + " / " + startgruppe);
        };
        QCOMPARE(f("LATIN", "OPEN", "ADULT"), QStringLiteral("WDSF Open / Adult"));
        QCOMPARE(f("LATIN", "OPEN WORLD CHAMPIONSHIP", "SENIOR III"), QStringLiteral("WDSF Open WM / Senior III"));
        QCOMPARE(f("LATIN", "OPEN EUROPE CHAMPIONSHIP", "SENIOR III"), QStringLiteral("WDSF Open KM / Senior III"));
        QCOMPARE(f("LATIN", "EUROPEAN CHAMPIONSHIP", "ADULT"), QStringLiteral("WDSF KM / Adult"));
        QCOMPARE(f("LATIN", "BALK CHAMPIONSHIP", "ADULT"), QStringLiteral("WDSF SubKM / Adult"));
        QCOMPARE(f("RISING STAR LATIN", "OPEN", "ADULT"), QStringLiteral("WDSF Open Rising Stars / Adult"));
        QCOMPARE(f("PD LATIN", "WORLD CHAMPIONSHIP", "ADULT"), QStringLiteral("WDSF PD WM / PD Adult"));
        QCOMPARE(f("PD LATIN", "OPEN", "ADULT"), QStringLiteral("WDSF PD Open / PD Adult"));
        QCOMPARE(f("PD STANDARD", "OPEN", "MASTER CLASS I"), QStringLiteral("WDSF PD Open Master Class / PD Master Class I"));
        QCOMPARE(f("PD LATIN", "OPEN", "ADULT", "WDSF Open PD Rising Star Latin Adult"), QStringLiteral("WDSF PD Open Rising Star / PD Adult"));
        // Befund WR-4: Caribbean Rules 1.56.1 nennen die Cups „Open World Cup“ und „Open Continental Cup“.
        QCOMPARE(f("SALSA", "OPEN WORLD CUP", "ADULT"), QStringLiteral("WDSF World Cup / Adult"));
        QCOMPARE(f("SALSA", "OPEN EUROPEAN CUP", "ADULT"), QStringLiteral("WDSF Continental Cup / Adult"));
        QCOMPARE(f("PD LATIN", "CUSTOM", "ADULT"), QStringLiteral("WDSF Custom / PD Adult"));
    }

    // R4-WR-2: Das Einladungsturnier der Formationen heißt im Regelwerk anders als das der Paare und läuft mit Kreuzen und
    // Plätzen (WDSF Competition Rules F.7). Der Import setzte die Form der Paare, es galt die absolute Wertung.
    void einladungsturnierDerFormationen()
    {
        for (const char *fassung : {"2026", "2027"}) {
            const Regelwerk *r = findeRegelwerk(Verband::WDSF, fassung);
            if (!r)
                continue;
            WdsfWettbewerb w;
            w.disziplin = QStringLiteral("FORMATION LATIN");
            w.art = QStringLiteral("INTERNATIONAL INVITATIONAL");
            w.altersgruppe = QStringLiteral("ADULT");
            const Wettbewerbsart *a = r->wettbewerbsart("Formation");
            if (a && a->turnierform("WDSF Invitational"))
                QCOMPARE(QString::fromStdString(wdsfFormUndGruppe(w, *r).first), QStringLiteral("WDSF Invitational"));
            w.disziplin = QStringLiteral("LATIN"); // Paare wie bisher
            QCOMPARE(QString::fromStdString(wdsfFormUndGruppe(w, *r).first), QStringLiteral("WDSF International Invitational"));
        }
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(8, 7, QStringLiteral("FORMATION LATIN"));
        d.wettbewerb.art = QStringLiteral("INTERNATIONAL INVITATIONAL");
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.turnierform, std::string("WDSF Invitational"));
        for (Meldung &m : t.meldungen)
            m.anwesenheit = Anwesenheit::Anwesend;
        std::string fehler;
        QVERIFY2(legeErsteRundeAn(t, false, regelnDesTurniers(v, t), &fehler), fehler.c_str());
        QVERIFY(!istAjsRunde(t.runden.at(0)));
    }

    void veranstaltungAusDaten()
    {
        WdsfVeranstaltungsdaten d;
        d.gruppe.ort = QStringLiteral("Musterstadt");
        d.gruppe.land = QStringLiteral("Germany");
        d.gruppe.von = QDate(2027, 3, 13);
        const auto paar = [](int nr, const QString &id, int min) {
            WdsfTeilnehmer t;
            t.startnummer = nr;
            t.paarId = id;
            t.land = QStringLiteral("Germany");
            t.name = QStringLiteral("Paar ") + id;
            t.athleten = {WdsfAthlet{min, QStringLiteral("Max"), QStringLiteral("Muster"), {}, 0, {}},
                          WdsfAthlet{min + 1, QStringLiteral("Erika"), QStringLiteral("Beispiel"), {}, 0, {}}};
            return t;
        };
        const auto richter = [](int id, const QString &aufgabe, const QString &buchstabe) {
            WdsfOffizieller o;
            o.id = id;
            o.min = 10090000 + id;
            o.name = QStringLiteral("Person %1").arg(id);
            o.land = QStringLiteral("Germany");
            o.aufgabe = aufgabe;
            o.kennung = buchstabe;
            return o;
        };
        WdsfWettbewerbsdaten latein, standard, breaking;
        latein.wettbewerb.id = 65310;
        latein.wettbewerb.name = QStringLiteral("Open Latin Adult");
        latein.wettbewerb.disziplin = QStringLiteral("LATIN");
        latein.wettbewerb.altersgruppe = QStringLiteral("ADULT");
        latein.wettbewerb.art = QStringLiteral("OPEN");
        latein.wettbewerb.datum = QDate(2027, 3, 14);
        // Die Buchstaben kommen ungeordnet; die Chairperson ist kein Wertungsrichter.
        latein.offizielle = {richter(2, QStringLiteral("Adjudicator"), QStringLiteral("B")), richter(9, QStringLiteral("Chairman"), {}),
                             richter(1, QStringLiteral("Adjudicator"), QStringLiteral("A"))};
        WdsfTeilnehmer doppelt = paar(7, QStringLiteral("c"), 300); // Startnummer 7 gibt es schon
        WdsfTeilnehmer team;
        team.art = WdsfTeilnehmerart::Team;
        team.name = QStringLiteral("TSC Beispiel A");
        WdsfTeilnehmer entschuldigt = paar(9, QStringLiteral("d"), 400);
        entschuldigt.status = QStringLiteral("Excused");
        latein.teilnehmer = {paar(7, QStringLiteral("a"), 100), paar(8, QStringLiteral("b"), 200), doppelt, team, entschuldigt};
        standard.wettbewerb = latein.wettbewerb;
        standard.wettbewerb.id = 65311;
        standard.wettbewerb.disziplin = QStringLiteral("STANDARD");
        standard.wettbewerb.datum = QDate(2027, 3, 13);
        standard.offizielle = {richter(1, QStringLiteral("Adjudicator"), QStringLiteral("C")), richter(3, QStringLiteral("Adjudicator"), QStringLiteral("A"))};
        standard.teilnehmer = {paar(7, QStringLiteral("b"), 200)}; // dasselbe Paar, andere Nummer
        breaking.wettbewerb.name = QStringLiteral("Breaking B-Boys");
        breaking.wettbewerb.disziplin = QString(); // ohne Disziplin nicht übernehmbar
        d.wettbewerbe = {latein, standard, breaking};

        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(d, QStringLiteral(" Musterstadt Open "), &b,
                                                     [](const QString &land) { return land == QLatin1String("Germany") ? QStringLiteral("GER") : QString(); });
        QCOMPARE(v.titel, std::string("Musterstadt Open"));
        QCOMPARE(v.datumVon, std::string("2027-03-13"));
        QCOMPARE(v.datumBis, std::string("2027-03-14"));
        QCOMPARE(v.turnierstaette.ort, std::string("Musterstadt"));
        QCOMPARE(v.ausrichter.nation, std::string("GER")); // Rückmeldung vom 2026-12-31: Das Land steht in den Einblendungen neben dem Ort
        QCOMPARE(v.startnummernModus, StartnummernModus::JeTurnier);
        QCOMPARE(v.turniere.size(), size_t(2));
        const Turnier &st = v.turniere[0], &la = v.turniere[1]; // nach Datum
        QCOMPARE(st.turnierart, std::string("Standard"));
        QCOMPARE(la.turnierart, std::string("Latein"));
        QCOMPARE(la.turnierform, std::string("WDSF Open"));
        QCOMPARE(la.startgruppe, std::string("Adult"));
        QCOMPARE(la.wdsfNummer, std::string("65310"));
        QVERIFY(la.turnierNummer.empty()); // bleibt frei für die Nummer des DTV
        QCOMPARE(wdsfWettbewerbsnummer(la), 65310);
        QCOMPARE(la.zulassung, std::string("WDSF"));
        QCOMPARE(la.taenze.size(), size_t(5));
        QCOMPARE(la.taenze.front(), std::string("Samba"));
        QCOMPARE(la.datum, std::string("2027-03-14"));

        // Wertungsrichter: einmal je Person, je Turnier in der Reihenfolge der Buchstaben.
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
        QCOMPARE(la.wertungsrichterIds.size(), size_t(2));
        const Wertungsrichter *a = findeWertungsrichter(v, la.wertungsrichterIds[0]);
        QCOMPARE(a->name, std::string("Person 1"));
        QCOMPARE(a->wdsfId, std::string("10090001"));
        QVERIFY(a->verbandsId.empty()); // die DTV-ID bleibt frei
        QCOMPARE(a->verein.nation, std::string("GER"));
        QCOMPARE(st.wertungsrichterIds.size(), size_t(2));
        QCOMPARE(findeWertungsrichter(v, st.wertungsrichterIds[0])->name, std::string("Person 3"));
        QCOMPARE(v.funktionaere.size(), size_t(1));
        QCOMPARE(v.funktionaere[0].funktion, std::string("Chairperson"));
        QCOMPARE(la.rollen.chairmanId, v.funktionaere[0].id);
        QCOMPARE(st.rollen.chairmanId, 0);

        // Paare: b startet in beiden Turnieren und ist ein Starter.
        QCOMPARE(v.starter.size(), size_t(4));
        QCOMPARE(b.paare, 4);
        QCOMPARE(b.meldungen, 5);
        QCOMPARE(b.turniere, 2);
        QCOMPARE(la.meldungen.size(), size_t(4));
        const Starter *sb = starterMitNummer(v, la, 8);
        QVERIFY(sb);
        QCOMPARE(sb->partner.nachname, std::string("Muster"));
        QCOMPARE(sb->partner.wdsfId, std::string("200"));
        QCOMPARE(sb->partnerin.wdsfId, std::string("201"));
        QCOMPARE(sb->wdsfKennung, std::string("b"));
        QCOMPARE(sb->verein.nation, std::string("GER"));
        QCOMPARE(starterMitNummer(v, st, 7), sb);
        QCOMPARE(starterMitNummer(v, la, 7)->wdsfKennung, std::string("a"));
        QCOMPARE(findeMeldung(const_cast<Turnier &>(la), 9)->anwesenheit, Anwesenheit::FehltEntschuldigt);
        // Doppelte Startnummer: das Paar ist gemeldet, mit anderer Nummer, und der Bericht sagt es.
        const QString alles = b.hinweise.join(QLatin1Char('|'));
        QVERIFY2(alles.contains(QStringLiteral("Startnummer 7")), qPrintable(alles));
        QVERIFY(alles.contains(QStringLiteral("TSC Beispiel A")));
        QVERIFY(alles.contains(QStringLiteral("Breaking B-Boys")));
        QVERIFY(alles.contains(QStringLiteral("Person 1 A (C)"))); // Person 1: zuerst Standard (C), dann Latein (A)
    }

    // Formation: zum Teilnehmer kommt der Abruf des Teams; scheitert er, bleibt die Übernahme bei den Namen der Meldung.
    void teamsLaden()
    {
        Aufbau a;
        a.api.teilnehmer[901] = QJsonObject{{"id", 901}, {"competitionId", 4799}, {"art", "team"}, {"number", 3}, {"name", "TSC Beispiel A"},
                                            {"team", "TSC Beispiel A"}, {"teamId", 301}, {"country", "GER"}, {"status", "Present"},
                                            {"athletes", QJsonArray{QJsonObject{{"min", 10000001}, {"name", "Max"}, {"surname", "Muster"}}}}};
        WdsfWettbewerb w;
        w.id = 4799;
        w.disziplin = QStringLiteral("FORMATION LATIN");
        w.altersgruppe = QStringLiteral("ADULT");
        w.art = QStringLiteral("WORLD CHAMPIONSHIP");
        w.datum = QDate(2027, 3, 6);
        WdsfVeranstaltungslader lader(a.client);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        lader.ladeDaten({}, {w});
        QVERIFY(fertig.wait(10000));
        const auto daten = fertig.first().first().value<WdsfVeranstaltungsdaten>();
        QCOMPARE(daten.wettbewerbe.at(0).teilnehmer.at(0).mitglieder.size(), 1);
        const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("WM"), nullptr);
        QCOMPARE(v.starter.size(), size_t(1));
        QCOMPARE(v.starter[0].aufstellung.size(), size_t(1));
        QCOMPARE(aktiverText(v.starter[0].aufstellung[0]), std::string("Muster, Max / Germany (m)"));
    }

    // Startnummer und Status fehlen im Einzelabruf: Dann gelten die der Teilnehmerliste.
    void laderErgaenztAusDerListe()
    {
        Aufbau a;
        a.api.listen["participants.couple"] = QJsonArray{QJsonObject{{"id", 77}, {"number", 42}, {"name", "Aus Liste"}, {"status", "Present"}}};
        a.api.teilnehmer[77] = QJsonObject{{"id", 77}, {"competitionId", 4711}};
        WdsfWettbewerb w;
        w.id = 4711;
        w.disziplin = QStringLiteral("LATIN");
        WdsfVeranstaltungslader lader(a.client);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        lader.ladeDaten({}, {w});
        QVERIFY(fertig.wait(10000));
        const WdsfTeilnehmer p = fertig.first().first().value<WdsfVeranstaltungsdaten>().wettbewerbe.at(0).teilnehmer.at(0);
        QCOMPARE(p.startnummer, 42);
        QCOMPARE(p.name, QStringLiteral("Aus Liste"));
        QCOMPARE(p.status, QStringLiteral("Present"));
    }

    void veranstaltungLaden()
    {
        Aufbau a;
        WdsfVeranstaltungslader lader(a.client);
        const auto gruppen = hole<QList<WdsfGruppe>>([&](auto r) { a.client.gruppen(QStringLiteral("Musterstadt"), QDate(2027, 3, 1), QDate(2027, 3, 31), r); });
        QVERIFY(gruppen.ok());
        QCOMPARE(gruppen.wert.size(), 1);

        QSignalSpy liste(&lader, &WdsfVeranstaltungslader::wettbewerbeGeladen);
        lader.ladeWettbewerbe(gruppen.wert.first());
        QVERIFY(liste.wait(5000));
        const auto wettbewerbe = liste.first().first().value<QList<WdsfWettbewerb>>();
        QCOMPARE(wettbewerbe.size(), 2);
        QVERIFY(a.api.anfragen.last().contains(QStringLiteral("GroupId=5")));

        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        QSignalSpy schritte(&lader, &WdsfVeranstaltungslader::fortschritt);
        QSignalSpy fehler(&lader, &WdsfVeranstaltungslader::fehlgeschlagen);
        lader.ladeDaten(gruppen.wert.first(), wettbewerbe);
        QVERIFY(fertig.wait(10000));
        QCOMPARE(fehler.size(), 0);
        QCOMPARE(fertig.size(), 1);
        QCOMPARE(schritte.last().at(0).toInt(), schritte.last().at(1).toInt());
        QCOMPARE(schritte.last().at(1).toInt(), 8); // je Wettbewerb Offizielle, Liste, zwei Paare
        auto daten = fertig.first().first().value<WdsfVeranstaltungsdaten>();

        // In Deutschland geht die ESV vor: aus der WDSF entsteht dort kein Turnier.
        WdsfImportbericht inDeutschland;
        QVERIFY(veranstaltungAusWdsf(daten, QStringLiteral("Musterstadt"), &inDeutschland).turniere.empty());
        QCOMPARE(inDeutschland.hinweise.size(), 2);
        QVERIFY(inDeutschland.hinweise.first().contains(QStringLiteral("Aus der ESV")));
        // Ausdrücklich bestätigt entsteht es doch, gilt aber nicht als aus der ESV: kein Hochladen dorthin.
        const Veranstaltung trotzdem = veranstaltungAusWdsf(daten, QStringLiteral("Musterstadt"), nullptr, {}, true);
        QCOMPARE(trotzdem.turniere.size(), std::size_t(2));
        QVERIFY(!trotzdem.starter.empty());
        for (const Turnier &t : trotzdem.turniere)
            QVERIFY(!t.ausEsv && !t.meldungen.empty());
        for (WdsfWettbewerbsdaten &w : daten.wettbewerbe)
            w.wettbewerb.land = QStringLiteral("AUT");

        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(daten, QStringLiteral("Musterstadt"), &b);
        QCOMPARE(v.turniere.size(), size_t(2));
        QCOMPARE(v.turniere[0].turnierform, std::string("WDSF International Open"));
        QCOMPARE(v.wertungsrichter.size(), size_t(3));
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("A"));
        QVERIFY(v.turniere[0].rollen.chairmanId != 0);
        QCOMPARE(v.starter.size(), size_t(2)); // dieselben zwei Paare in beiden Wettbewerben
        QCOMPARE(b.meldungen, 4);
        const Starter *s = starterMitNummer(v, v.turniere[1], 12);
        QVERIFY(s);
        QCOMPARE(s->partner.vorname, std::string("Max"));
        QCOMPARE(s->partnerin.wdsfId, std::string("10000002"));
        // Ohne Startnummer bei der WDSF vergibt das Programm eine freie.
        for (const Meldung &m : v.turniere[0].meldungen)
            QVERIFY(m.startnummer > 0);
        // Nur gelesen.
        QVERIFY(a.api.fremd == 0);
    }

    void veranstaltungLadenScheitertEinmal()
    {
        Aufbau a;
        WdsfVeranstaltungslader lader(a.client);
        WdsfGruppe g;
        g.id = 5;
        WdsfWettbewerb w1, w2;
        w1.id = 1000;
        w2.id = 1001;
        a.api.antworteMit = 500;
        QSignalSpy fehler(&lader, &WdsfVeranstaltungslader::fehlgeschlagen);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        lader.ladeDaten(g, {w1, w2});
        QVERIFY(fehler.wait(5000));
        QTest::qWait(200);
        QCOMPARE(fehler.size(), 1); // nicht je Abruf eine Meldung
        QCOMPARE(fertig.size(), 0);
        QVERIFY(!fehler.first().first().toString().isEmpty());
    }
    // Partner eines kombinierten Turniers: Die Meldungen stehen im führenden. Der Abruf legt keine zweite Liste an, sondern
    // nennt die Paare mit dem richtigen Weg.
    void uebernahmeInPartnerturnier()
    {
        Veranstaltung v;
        for (int i = 1; i <= 2; ++i) {
            Turnier t;
            t.id = i;
            t.startgruppe = i == 1 ? "Adult" : "Youth";
            t.turnierart = "Latein";
            t.turnierform = "WDSF Open";
            v.turniere.push_back(t);
        }
        v.turniere[0].kombination.mitTurnierIds = {2};
        WdsfTeilnehmer t;
        t.startnummer = 12;
        t.paarId = QStringLiteral("a");
        t.land = QStringLiteral("Germany");
        t.name = QStringLiteral("Probe, Paul");
        t.athleten = {WdsfAthlet{200, QStringLiteral("Paul"), QStringLiteral("Probe"), {}, 0, {}}, WdsfAthlet{201, QStringLiteral("Erika"), QStringLiteral("Beispiel"), {}, 0, {}}};
        WdsfWettbewerbsdaten d;
        d.wettbewerb.id = 65311;
        d.teilnehmer = {t};
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, v.turniere[1], d, {}, b, [](const QString &) { return QStringLiteral("GER"); });
        QVERIFY(v.turniere[1].meldungen.empty() && v.turniere[0].meldungen.empty());
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("gemeinsam getanzt mit")) && text.contains(QStringLiteral("Probe, Paul")), qPrintable(text));
    }

    void uebernahmeInBestehendesTurnier()
    {
        const auto paar = [](int nr, const QString &id, int min, const QString &vor, const QString &nach) {
            WdsfTeilnehmer t;
            t.startnummer = nr;
            t.paarId = id;
            t.land = QStringLiteral("Germany");
            t.name = nach + QStringLiteral(", ") + vor;
            t.athleten = {WdsfAthlet{min, vor, nach, {}, 0, {}}, WdsfAthlet{min + 1, QStringLiteral("Erika"), QStringLiteral("Beispiel"), {}, 0, {}}};
            return t;
        };
        const auto offizieller = [](int id, const QString &aufgabe, const QString &buchstabe) {
            WdsfOffizieller o;
            o.id = id;
            o.min = 10090000 + id;
            o.name = QStringLiteral("Person %1").arg(id);
            o.land = QStringLiteral("Germany");
            o.aufgabe = aufgabe;
            o.kennung = buchstabe;
            return o;
        };
        const auto nation = [](const QString &land) { return land == QLatin1String("Germany") ? QStringLiteral("GER") : QString(); };

        // Bestand: ein Wertungsrichter, ein gemeldetes Paar mit MIN, ein Paar ohne MIN nur hier.
        Veranstaltung v;
        Wertungsrichter w;
        w.id = 1;
        w.kennung = "X";
        w.name = "person 1"; // andere Schreibweise; erkannt wird nur an der MIN
        w.wdsfId = "10090001";
        v.wertungsrichter.push_back(w);
        Starter alt;
        alt.id = 1;
        alt.partner = {"Max", "Muster", {}, {}};
        alt.partnerin = {"Erika", "Beispiel", {}, {}};
        Starter nurHier = alt;
        nurHier.id = 2;
        nurHier.partner.vorname = "Otto";
        alt.partner.wdsfId = "100";
        alt.partnerin.wdsfId = "101";
        v.starter = {alt, nurHier};
        Turnier t;
        t.id = 1;
        t.startgruppe = "Adult";
        t.turnierart = "Latein";
        t.turnierform = "WDSF Open";
        v.turniere.push_back(t);
        Turnier &turnier = v.turniere[0];
        melde(v, turnier, 1);
        melde(v, turnier, 2);
        QCOMPARE(meldungVon(turnier, 1)->startnummer, 10); // WDSF: zweistellig ab 10

        WdsfWettbewerbsdaten d;
        d.wettbewerb.id = 65310;
        d.offizielle = {offizieller(2, QStringLiteral("Adjudicator"), QStringLiteral("B")), offizieller(1, QStringLiteral("Adjudicator"), QStringLiteral("A")),
                        offizieller(9, QStringLiteral("Chairman"), {}), offizieller(10, QStringLiteral("DJ"), {})};
        d.teilnehmer = {paar(7, QStringLiteral("a"), 100, QStringLiteral("Max"), QStringLiteral("Muster")),
                        paar(8, QStringLiteral("b"), 200, QStringLiteral("Paul"), QStringLiteral("Probe"))};

        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, turnier, d, {}, b, nation);
        // Wertungsrichter: der bekannte ist wiedererkannt und ergänzt, sein Buchstabe bleibt.
        QCOMPARE(v.wertungsrichter.size(), size_t(2));
        QCOMPARE(b.wertungsrichterNeu, 1);
        QCOMPARE(v.wertungsrichter[0].wdsfId, std::string("10090001"));
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("X"));
        QCOMPARE(v.wertungsrichter[0].name, std::string("person 1"));
        QCOMPARE(v.wertungsrichter[1].kennung, std::string("B"));
        QVERIFY(b.gerichtGesetzt);
        QCOMPARE(turnier.wertungsrichterIds, (std::vector<int>{1, 2}));
        QCOMPARE(b.offizielleNeu, 2);
        QCOMPARE(turnier.rollen.chairmanId, v.funktionaere[0].id);
        QCOMPARE(turnier.rollen.musikIds, std::vector<int>{v.funktionaere[1].id});
        QCOMPARE(turnier.wdsfNummer, std::string("65310"));
        // Startliste: bekanntes Paar ergänzt und umnummeriert, neues gemeldet, das dritte bleibt.
        QCOMPARE(v.starter.size(), size_t(3));
        QCOMPARE(b.paare, 1);
        QCOMPARE(b.meldungen, 1);
        QCOMPARE(b.ergaenzt, 1);
        QCOMPARE(b.nummernGeaendert, 1);
        QCOMPARE(v.starter[0].partner.wdsfId, std::string("100"));
        QCOMPARE(v.starter[0].wdsfKennung, std::string("a"));
        QCOMPARE(v.starter[0].verein.nation, std::string("GER"));
        QCOMPARE(meldungVon(turnier, 1)->startnummer, 7);
        QCOMPARE(v.starter[0].globaleNummer, 7); // einheitliche Startnummern
        QCOMPARE(meldungVon(turnier, 3)->startnummer, 8);
        QCOMPARE(turnier.meldungen.size(), size_t(3));
        QString alles = b.hinweise.join(QLatin1Char('|'));
        QVERIFY2(alles.contains(QStringLiteral("Person 1 A (X)")), qPrintable(alles));
        QVERIFY2(alles.contains(QStringLiteral("nicht in der Startliste der WDSF: 11 ")), qPrintable(alles));

        // Zweiter Lauf: nichts Neues.
        WdsfImportbericht b2;
        uebernimmWdsfWettbewerb(v, turnier, d, {}, b2, nation);
        QCOMPARE(b2.paare + b2.meldungen + b2.wertungsrichterNeu + b2.offizielleNeu + b2.nummernGeaendert + b2.ergaenzt, 0);
        QVERIFY(!b2.gerichtGesetzt);
        QCOMPARE(v.starter.size(), size_t(3));
        QCOMPARE(v.wertungsrichter.size(), size_t(2));

        // Kombiniert und hier der Partner: Wer im führenden steht, wird nicht noch einmal gemeldet (Startgeld doppelt);
        // steht dort schon eine Runde, auch niemand sonst (tanzte nicht mit). Der Bericht nennt den Grund.
        {
            Veranstaltung vk = v;
            Turnier fuehrend;
            fuehrend.id = 2;
            fuehrend.kombination.mitTurnierIds = {1};
            fuehrend.meldungen = {vk.turniere[0].meldungen.front()};
            fuehrend.runden.resize(1);
            vk.turniere[0].meldungen.clear();
            vk.turniere.push_back(fuehrend);
            WdsfImportbericht bk;
            uebernimmWdsfWettbewerb(vk, vk.turniere[0], d, {}, bk, nation);
            QVERIFY(vk.turniere[0].meldungen.empty());
            const QString text = bk.hinweise.join(QLatin1Char('|'));
            QVERIFY2(text.contains(QStringLiteral("Schon gemeldet")) && text.contains(QStringLiteral("Paar nachmelden")), qPrintable(text));
        }

        // Die WDSF führt die Nummern im Ring vertauscht: alle angeglichen und genannt. Ein eingechecktes
        // Paar behält seine Nummer; wer sie bekommen sollte, bleibt ebenfalls und steht im Bericht.
        for (const bool eingecheckt : {false, true}) {
            Veranstaltung vt = v;
            Turnier &tt = vt.turniere[0];
            WdsfWettbewerbsdaten dt = d;
            dt.teilnehmer << paar(9, QStringLiteral("c"), 300, QStringLiteral("Rita"), QStringLiteral("Ring"));
            WdsfImportbericht bt;
            uebernimmWdsfWettbewerb(vt, tt, dt, {false, true, false}, bt, nation);
            const int dritter = vt.starter.back().id;
            QCOMPARE(meldungVon(tt, dritter)->startnummer, 9);
            dt.teilnehmer[0].startnummer = 8;
            dt.teilnehmer[1].startnummer = 9;
            dt.teilnehmer[2].startnummer = 7;
            if (eingecheckt)
                meldungVon(tt, 1)->anwesenheit = Anwesenheit::Anwesend; // hat Nr. 7
            WdsfImportbericht br;
            uebernimmWdsfWettbewerb(vt, tt, dt, {false, true, false}, br, nation);
            const QString text = br.hinweise.join(QLatin1Char('|'));
            QCOMPARE(br.nummernGeaendert, eingecheckt ? 0 : 3);
            QCOMPARE(meldungVon(tt, 1)->startnummer, eingecheckt ? 7 : 8);
            QCOMPARE(meldungVon(tt, 3)->startnummer, eingecheckt ? 8 : 9);
            QCOMPARE(meldungVon(tt, dritter)->startnummer, eingecheckt ? 9 : 7);
            QCOMPARE(text.count(QStringLiteral("nicht geändert")), eingecheckt ? 3 : 0);
            QCOMPARE(text.count(QStringLiteral(" → ")), eingecheckt ? 0 : 3);
        }

        // Erster Import: Beide Paare tanzen bisher nur ein anderes Turnier, die WDSF führt ihre Nummern
        // vertauscht. Ein Lauf genügt.
        {
            Veranstaltung w;
            w.startnummernModus = StartnummernModus::Einheitlich;
            for (int i : {1, 2}) {
                Starter s;
                s.id = i;
                s.partner = {"Tim", "Tausch" + std::to_string(i), {}, std::to_string(500 + 10 * i)};
                s.partnerin = {"Tina", "Tausch" + std::to_string(i), {}, std::to_string(501 + 10 * i)};
                w.starter.push_back(s);
            }
            w.turniere.resize(2);
            w.turniere[0].id = 1;
            w.turniere[1].id = 2;
            for (int i : {1, 2})
                w.turniere[0].meldungen.push_back({i, 20 + i, Meldestatus::Regulaer, Anwesenheit::Offen, 0, {}, Sonderstart::Keine});
            WdsfWettbewerbsdaten dw = d;
            dw.teilnehmer = {paar(22, QStringLiteral("t1"), 510, QStringLiteral("Tim"), QStringLiteral("Tausch1")),
                             paar(21, QStringLiteral("t2"), 520, QStringLiteral("Tim"), QStringLiteral("Tausch2"))};
            WdsfImportbericht bw;
            uebernimmWdsfWettbewerb(w, w.turniere[1], dw, {false, true}, bw, nation);
            const QString text = bw.hinweise.join(QLatin1Char('|'));
            QCOMPARE(w.starter.size(), size_t(2));
            for (const Turnier &x : w.turniere) {
                QCOMPARE(meldungVon(x, 1)->startnummer, 22);
                QCOMPARE(meldungVon(x, 2)->startnummer, 21);
            }
            QCOMPARE(bw.nummernGeaendert, 2);
            QVERIFY2(!text.contains(QStringLiteral("schon vergeben")) && text.contains(QStringLiteral("21 → 22")), qPrintable(text));
        }

        // Nur die Startliste: die Offiziellen bleiben unberührt.
        WdsfWettbewerbsdaten nurListe = d;
        nurListe.offizielle = {offizieller(5, QStringLiteral("Adjudicator"), QStringLiteral("A"))};
        WdsfImportbericht b3;
        uebernimmWdsfWettbewerb(v, turnier, nurListe, {false, true}, b3, nation);
        QCOMPARE(v.wertungsrichter.size(), size_t(2));
        QCOMPARE(turnier.wertungsrichterIds, (std::vector<int>{1, 2}));

        // Eingecheckt oder vierstellig: Die Nummer der WDSF gilt nicht, der Bericht sagt es.
        {
            Veranstaltung w = v;
            Turnier &wt = w.turniere.front();
            meldungVon(wt, 1)->anwesenheit = Anwesenheit::Anwesend;
            WdsfWettbewerbsdaten neu = nurListe;
            neu.teilnehmer = {paar(77, QStringLiteral("a"), 100, QStringLiteral("Max"), QStringLiteral("Muster")),
                              paar(2500, QStringLiteral("z"), 900, QStringLiteral("Vera"), QStringLiteral("Vierstellig"))};
            WdsfImportbericht bw;
            uebernimmWdsfWettbewerb(w, wt, neu, {false, true}, bw, nation);
            QCOMPARE(meldungVon(wt, 1)->startnummer, 7);
            QCOMPARE(bw.nummernGeaendert, 0);
            QVERIFY(wt.meldungen.back().startnummer <= 999);
            const QString text = bw.hinweise.join(QLatin1Char('|'));
            QVERIFY2(text.contains(QStringLiteral("Startnummer 77, im Programm 7; nicht geändert")), qPrintable(text));
            QVERIFY2(text.contains(QStringLiteral("Startnummer 2500 von")), qPrintable(text));
        }

        // Läuft das Turnier, ändert sich nichts mehr; der Bericht nennt die Abweichungen.
        turnier.runden.push_back(Runde{});
        WdsfWettbewerbsdaten spaet = d;
        spaet.offizielle = {offizieller(1, QStringLiteral("Adjudicator"), QStringLiteral("A")), offizieller(5, QStringLiteral("Adjudicator"), QStringLiteral("B")),
                            offizieller(8, QStringLiteral("Chairman"), {})};
        spaet.teilnehmer = {paar(17, QStringLiteral("a"), 100, QStringLiteral("Max"), QStringLiteral("Muster")),
                            paar(9, QStringLiteral("c"), 300, QStringLiteral("Nora"), QStringLiteral("Neu"))};
        WdsfImportbericht b4;
        const int chair = turnier.rollen.chairmanId;
        uebernimmWdsfWettbewerb(v, turnier, spaet, {}, b4, nation);
        QCOMPARE(v.wertungsrichter.size(), size_t(2));
        QCOMPARE(turnier.wertungsrichterIds, (std::vector<int>{1, 2}));
        QCOMPARE(turnier.rollen.chairmanId, chair);
        QCOMPARE(turnier.meldungen.size(), size_t(3));
        QCOMPARE(v.starter.size(), size_t(3));
        QCOMPARE(meldungVon(turnier, 1)->startnummer, 7);
        QCOMPARE(b4.meldungen + b4.paare + b4.nummernGeaendert, 0);
        alles = b4.hinweise.join(QLatin1Char('|'));
        QVERIFY2(alles.contains(QStringLiteral("das Wertungsgericht bleibt")), qPrintable(alles));
        QVERIFY(alles.contains(QStringLiteral("die Chairperson bleibt")));
        QVERIFY(alles.contains(QStringLiteral("nicht nachgemeldet: Neu, Nora")));
        QVERIFY(alles.contains(QStringLiteral("Startnummer 17, im Programm 7")));
    }

    void formationAusDaten()
    {
        // Wie die Formations-WM im Echtlauf: Liste mit „name“, Einzelabruf mit „team“ und „teamId“.
        bool ok = false;
        WdsfTeilnehmer team = liesWdsfTeilnehmer(R"({"teamId":1252,"team":"Grün-Gold-Club Bremen","country":"Germany","performanceName":"The last dance",
            "athletes":[{"name":"Marisa","surname":"Iglesias","min":10066710}],"id":2407049,"number":5,"status":"Present","rank":"1"})",
                                                 "application/vnd.worlddancesport.participant.team+json", &ok);
        QVERIFY(ok);
        QCOMPARE(team.art, WdsfTeilnehmerart::Team);
        QCOMPARE(team.name, QStringLiteral("Grün-Gold-Club Bremen"));
        QCOMPARE(team.paarId, QStringLiteral("1252"));
        WdsfTeilnehmer zweites = team;
        zweites.name = QStringLiteral("HSV Zwölfaxing A-Team");
        zweites.paarId = QStringLiteral("1153");
        zweites.land = QStringLiteral("Austria");
        zweites.startnummer = 2;
        zweites.auftrittsname.clear();

        WdsfVeranstaltungsdaten d;
        d.gruppe.ort = QStringLiteral("Bremen");
        WdsfWettbewerbsdaten wm;
        wm.wettbewerb.id = 68792;
        wm.wettbewerb.name = QStringLiteral("WDSF World Championship Formation Latin Adult");
        wm.wettbewerb.disziplin = QStringLiteral("FORMATION LATIN");
        wm.wettbewerb.altersgruppe = QStringLiteral("ADULT");
        wm.wettbewerb.art = QStringLiteral("WORLD CHAMPIONSHIP");
        wm.wettbewerb.status = QStringLiteral("Closed");
        wm.wettbewerb.datum = QDate(2026, 12, 19);
        QVERIFY(wdsfWettbewerbUebernehmbar(wm.wettbewerb));
        wm.teilnehmer = {team, zweites};
        d.wettbewerbe = {wm};
        WdsfImportbericht b;
        Veranstaltung v = veranstaltungAusWdsf(d, QStringLiteral("WM Formation"), &b);
        QCOMPARE(v.turniere.size(), size_t(1));
        const Turnier &t = v.turniere[0];
        QCOMPARE(t.wettbewerbsart, std::string("Formation"));
        QCOMPARE(t.turnierform, std::string("WDSF WM"));
        QCOMPARE(t.turnierart, std::string("Latein"));
        QCOMPARE(t.startgruppe, std::string("Adult"));
        QCOMPARE(t.taenze, (std::vector<std::string>{"Vortrag"}));
        QCOMPARE(v.starter.size(), size_t(2));
        QVERIFY2(b.hinweise.isEmpty(), qPrintable(b.hinweise.join(QLatin1Char('|'))));
        const Starter *s = starterMitNummer(v, t, 5);
        QVERIFY(s);
        QCOMPARE(s->art, StarterArt::Team);
        QCOMPARE(s->teamname, std::string("Grün-Gold-Club Bremen"));
        QCOMPARE(s->musikthema, std::string("The last dance"));
        QCOMPARE(s->wdsfKennung, std::string("1252"));
        QVERIFY(s->partner.nachname.empty());
        // Tänzerinnen und Tänzer der Meldung; wer davon tanzt, wird je Runde aufgestellt
        QCOMPARE(s->aufstellung.size(), size_t(1));
        QCOMPARE(s->aufstellung[0].person.nachname, std::string("Iglesias"));
        QCOMPARE(s->aufstellung[0].person.wdsfId, std::string("10066710"));
        QVERIFY(!s->aufstellung[0].startet && aktiveBearbeitbar(*s));
        QVERIFY(starterMitNummer(v, t, 2));

        // Zweiter Lauf ins bestehende Turnier: Teams wiedererkannt, Thema nachgetragen.
        WdsfTeilnehmer mitThema = zweites;
        mitThema.auftrittsname = QStringLiteral("Phoenix");
        wm.teilnehmer = {team, mitThema};
        WdsfImportbericht b2;
        uebernimmWdsfWettbewerb(v, v.turniere[0], wm, {}, b2);
        QCOMPARE(v.starter.size(), size_t(2));
        QCOMPARE(b2.meldungen, 0);
        QCOMPARE(b2.ergaenzt, 1);
        QCOMPARE(starterMitNummer(v, v.turniere[0], 2)->musikthema, std::string("Phoenix"));
        QCOMPARE(starterMitNummer(v, v.turniere[0], 2)->aufstellung.size(), size_t(1)); // nicht doppelt

        // Geschlecht und Nationalität kommen aus dem Abruf des Teams. Nennt die Meldung niemanden, gelten dessen aktive Mitglieder.
        const QList<WdsfTeammitglied> mitglieder{{10066710, QStringLiteral("Iglesias, Marisa"), QStringLiteral("Germany"), {}, QStringLiteral("Female"), QStringLiteral("Active"), {}},
                                                 {10000002, QStringLiteral("Erik Muster"), QStringLiteral("Austria"), {}, QStringLiteral("Male"), QStringLiteral("Active"), {}},
                                                 {10000003, QStringLiteral("Alt, Anna"), QStringLiteral("Austria"), {}, QStringLiteral("Female"), QStringLiteral("Retired"), {}}};
        WdsfTeilnehmer mitTeam = team;
        mitTeam.mitglieder = mitglieder;
        mitThema.mitglieder = mitglieder;
        mitThema.athleten.clear();
        wm.teilnehmer = {mitTeam, mitThema};
        WdsfImportbericht b3;
        uebernimmWdsfWettbewerb(v, v.turniere[0], wm, {}, b3);
        QCOMPARE(b3.ergaenzt, 2);
        const Starter *eins = starterMitNummer(v, v.turniere[0], 5), *zwei = starterMitNummer(v, v.turniere[0], 2);
        QCOMPARE(eins->aufstellung.size(), size_t(1));
        QCOMPARE(eins->aufstellung[0].geschlecht, std::string("w"));
        QCOMPARE(eins->aufstellung[0].nationalitaet, std::string("Germany")); // Kürzel nur mit Ländertabelle
        QCOMPARE(zwei->aufstellung.size(), size_t(2));
        QCOMPARE(zwei->aufstellung[1].person.nachname, std::string("Muster"));
        QCOMPARE(zwei->aufstellung[1].person.vorname, std::string("Erik"));
    }

    // --- Ergebnisse -------------------------------------------------------------

    // Wettbewerb mit `n` Paaren und `wr` Wertungsrichtern; Offizielle 100+k, Teilnehmer 200+i, Startnummer 11+i.
    static WdsfWettbewerbsdaten ergebnisdaten(int n, int wr, const QString &disziplin = QStringLiteral("LATIN"))
    {
        WdsfWettbewerbsdaten d;
        d.wettbewerb.id = 4711;
        d.wettbewerb.disziplin = disziplin;
        d.wettbewerb.altersgruppe = QStringLiteral("ADULT");
        d.wettbewerb.art = disziplin.startsWith(QLatin1String("FORMATION")) ? QStringLiteral("WORLD CHAMPIONSHIP") : QStringLiteral("OPEN");
        d.wettbewerb.datum = QDate(2027, 3, 6);
        for (int k = 0; k < wr; ++k) {
            WdsfOffizieller o;
            o.id = 100 + k;
            o.name = QStringLiteral("Richter %1").arg(k);
            o.aufgabe = QStringLiteral("Adjudicator");
            o.kennung = QString(QChar('A' + k));
            o.min = 10000100 + k;
            d.offizielle << o;
        }
        for (int i = 0; i < n; ++i) {
            WdsfTeilnehmer p;
            p.id = 200 + i;
            p.startnummer = 11 + i;
            p.status = QStringLiteral("Present");
            if (disziplin.startsWith(QLatin1String("FORMATION"))) {
                p.art = WdsfTeilnehmerart::Team;
                p.name = QStringLiteral("Team %1").arg(i);
                p.paarId = QStringLiteral("team-%1").arg(i);
                p.land = QStringLiteral("Germany");
            } else {
                p.paarId = QStringLiteral("rls-%1").arg(i);
                p.athleten = {WdsfAthlet{10000300 + i, QStringLiteral("Herr"), QStringLiteral("Nummer%1").arg(i), {}, 0, {}},
                              WdsfAthlet{10000400 + i, QStringLiteral("Dame"), QStringLiteral("Nummer%1").arg(i), {}, 0, {}}};
            }
            d.teilnehmer << p;
        }
        return d;
    }
    static const QStringList &latein()
    {
        static const QStringList l{QStringLiteral("SAMBA"), QStringLiteral("CHA CHA CHA"), QStringLiteral("RUMBA"), QStringLiteral("PASO DOBLE"),
                                   QStringLiteral("JIVE")};
        return l;
    }
    // Kreuzrunde: Paar i bekommt von den ersten kreuze(i) Wertungsrichtern in jedem Tanz ein Kreuz.
    static void kreuzrunde(WdsfWettbewerbsdaten &d, const QString &name, const QList<int> &feld, const std::function<int(int)> &kreuze)
    {
        for (int i : feld) {
            WdsfRunde r;
            r.name = name;
            for (const QString &tanz : latein()) {
                WdsfTanz t;
                t.name = tanz;
                for (int k = 0; k < kreuze(i); ++k) {
                    WdsfWertung w;
                    w.art = QStringLiteral("mark");
                    w.wertungsrichter = 100 + k;
                    t.wertungen << w;
                }
                r.taenze << t;
            }
            d.teilnehmer[i].runden << r;
        }
    }
    // Endrunde: alle Wertungsrichter setzen Paar feld[j] auf Platz j+1.
    static void endrunde(WdsfWettbewerbsdaten &d, const QList<int> &feld)
    {
        for (int j = 0; j < feld.size(); ++j) {
            WdsfRunde r;
            r.name = QStringLiteral("F");
            for (const QString &tanz : latein()) {
                WdsfTanz t;
                t.name = tanz;
                for (const WdsfOffizieller &o : d.offizielle) {
                    WdsfWertung w;
                    w.art = QStringLiteral("final");
                    w.wertungsrichter = o.id;
                    w.platz = j + 1;
                    t.wertungen << w;
                }
                r.taenze << t;
            }
            d.teilnehmer[feld[j]].runden << r;
            d.teilnehmer[feld[j]].platz = j + 1;
        }
    }
    static void meldeRegelwerkAn()
    {
        QFile f(QStringLiteral(TZ_REGELWERK_ORDNER "/wdsf-2027.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        Regelwerk r;
        QString fehler;
        QVERIFY2(ladeRegelwerk(f.readAll(), r, &fehler), qPrintable(fehler));
        registriereRegelwerk(r);
    }

    void ergebnisseKreuzeUndEndrunde()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        // Runde 1: die ersten sechs mit allen Kreuzen, die übrigen mit einem; dann die Endrunde.
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        for (int i = 6; i < 9; ++i)
            d.teilnehmer[i].platz = 7;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        QCOMPARE(v.turniere.size(), size_t(1));
        const Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 2, qPrintable(b.hinweise.join('\n')));
        QCOMPARE(b.runden, 2);
        QCOMPARE(b.turniereMitErgebnissen, 1);
        const Runde &r1 = t.runden[0], &r2 = t.runden[1];
        QCOMPARE(r1.startnummern.size(), size_t(9));
        QCOMPARE(r1.schnitt, 6);
        QCOMPARE(r1.wertungen.size(), size_t(5));
        QCOMPARE(r1.wertungen[0][0], std::vector<int>(7, 1));                    // Startnummer 11: alle Kreuze
        QCOMPARE(r1.wertungen[4][8], (std::vector<int>{1, 0, 0, 0, 0, 0, 0})); // Startnummer 19: eines
        QCOMPARE(r1.erfassteZettel.size(), size_t(7));
        QCOMPARE(r2.art, Rundenart::Endrunde);
        QCOMPARE(r2.startnummern, (std::vector<int>{11, 12, 13, 14, 15, 16}));
        QCOMPARE(r2.wertungen[2][3], std::vector<int>(7, 1)); // Startnummer 14 gewinnt
        QCOMPARE(r2.wertungen[2][0], std::vector<int>(7, 2));
        // Der Ablauf steht an der letzten Runde; die Plätze stimmen mit der WDSF überein.
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(t.ablauf.runde, 1);
        QCOMPARE(b.plaetzeVerglichen, 9);
        QVERIFY2(b.plaetzeGleich == 9, qPrintable(b.hinweise.join('\n')));
        for (const Meldung &m : t.meldungen)
            QCOMPARE(m.anwesenheit, Anwesenheit::Anwesend);
    }

    // Gegenprüfung zu R2-TL-1: Weicht das Feld der WDSF vom errechneten ab, gilt das der WDSF. Eine Korrektur gab es nicht,
    // die Listen dürfen also keine behaupten.
    void abweichendesFeldOhneKorrekturhinweis()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 6}); // die WDSF führt Nr. 17 statt Nr. 16
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        const Turnier &t = v.turniere.at(0);
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{11, 12, 13, 14, 15, 17}));
        QVERIFY2(b.hinweise.join(u'\n').contains(QStringLiteral("weicht von dem ab")), qPrintable(b.hinweise.join(u'\n')));
        QCOMPARE(folgefeldWarnung(t, 0, regelnDesTurniers(v, t)), std::string());
    }

    void ergebnisseZwischendurch()
    {
        // Softwarewechsel: erst der Stand nach Runde 1, später derselbe Wettbewerb mit Endrunde.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        alle.wettbewerbe[0].teilnehmer = ergebnisdaten(9, 7).teilnehmer; // angelegt vor dem Turnier, ohne Runden
        Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"));
        Turnier &t = v.turniere[0];
        QVERIFY(t.runden.empty());

        WdsfUebernahme was;
        was.ergebnisse = true;
        WdsfImportbericht b1;
        uebernimmWdsf(v, t, d, was, b1, {}, "2027-03-06T15:00:00");
        QVERIFY2(t.runden.size() == 1, qPrintable(b1.hinweise.join('\n')));
        QCOMPARE(b1.meldungen, 0); // dieselben Paare, niemand doppelt
        QCOMPARE(t.meldungen.size(), size_t(9));
        QCOMPARE(t.ablauf.runde, 0);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Wertung);

        // Ohne „ersetzen“ bleiben vorhandene Runden unberührt.
        endrunde(d, {3, 0, 1, 2, 4, 5});
        WdsfImportbericht b2;
        uebernimmWdsf(v, t, d, was, b2, {}, "2027-03-06T16:00:00");
        QCOMPARE(t.runden.size(), size_t(1));
        QCOMPARE(b2.runden, 0);
        // Mit „ersetzen“ kommt der neue Stand.
        was.rundenErsetzen = true;
        WdsfImportbericht b3;
        uebernimmWdsf(v, t, d, was, b3, {}, "2027-03-06T16:00:00");
        QCOMPARE(b3.rundenVerworfen, 0); // Runde 1 ist bei der WDSF dieselbe geblieben
        QCOMPARE(b3.rundenUnveraendert, 1);
        QVERIFY2(t.runden.size() == 2, qPrintable(b3.hinweise.join('\n')));
        QCOMPARE(t.ablauf.runde, 1);

        // Ist das Turnier hier weiter als bei der WDSF, bleibt es stehen.
        WdsfWettbewerbsdaten alt = ergebnisdaten(9, 7);
        kreuzrunde(alt, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        const std::vector<Runde> vorher = t.runden;
        WdsfImportbericht b4;
        uebernimmWdsf(v, t, alt, was, b4, {}, "2027-03-06T17:00:00");
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(t.runden[1].wertungen, vorher[1].wertungen);
        QCOMPARE(b4.rundenVerworfen, 0);
        QVERIFY(b4.hinweise.join('\n').contains(QStringLiteral("bleiben")));
        // Hat die WDSF noch gar nichts, erst recht.
        WdsfImportbericht b5;
        uebernimmWdsf(v, t, ergebnisdaten(9, 7), was, b5, {}, "2027-03-06T17:00:00");
        QCOMPARE(t.runden.size(), size_t(2));
    }

    // Prüfrunde 3, R3-WS-1 und R3-WS-2: „WDSF aktualisieren“ verwarf eigene Eingaben nach dem Hochladen ohne Hinweis.
    void eigeneEingabenBleibenBeimAktualisieren()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten halb = ergebnisdaten(9, 7);
        kreuzrunde(halb, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        WdsfWettbewerbsdaten ganz = halb;
        endrunde(ganz, {3, 0, 1, 2, 4, 5});
        WdsfVeranstaltungsdaten leer;
        leer.wettbewerbe = {ergebnisdaten(9, 7)};
        Veranstaltung v = veranstaltungAusWdsf(leer, QStringLiteral("Probe"));
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false; // Vorgabe in „WDSF aktualisieren“
        const auto hole = [&](Veranstaltung &w, const WdsfWettbewerbsdaten &d) {
            WdsfImportbericht b;
            uebernimmWdsf(w, w.turniere[0], d, was, b, {}, "2027-03-06T20:00:00");
            return b;
        };
        // Hier unverändert: Neue Runden kommen ohne Weiteres, derselbe Stand auch.
        hole(v, halb);
        WdsfImportbericht b = hole(v, ganz);
        QCOMPARE(v.turniere[0].runden.size(), size_t(2));
        b = hole(v, ganz);
        QCOMPARE(b.rundenVerworfen, 0);
        QCOMPARE(b.rundenUnveraendert, 2);
        QVERIFY2(!b.hinweise.join(u'\n').contains(QStringLiteral("etwas anderes")), qPrintable(b.hinweise.join(u'\n')));
        const Veranstaltung stand = v;

        // Hier disqualifiziert, die WDSF weiß davon nichts.
        const int dq = v.turniere[0].runden[1].startnummern[1];
        v.turniere[0].runden[1].ausfaelle.push_back({dq, 0, Ausfallart::Disqualifikation, false, "Probe", {}});
        b = hole(v, ganz);
        QCOMPARE(b.rundenVerworfen, 0);
        QCOMPARE(v.turniere[0].runden[1].ausfaelle.size(), size_t(1));
        QVERIFY2(b.hinweise.join(u'\n').contains(QStringLiteral("nur hier ausgefallen oder disqualifiziert: Nr. %1").arg(dq)), qPrintable(b.hinweise.join(u'\n')));

        // Hier berichtigt: zwei Paare tauschen ihre Plätze.
        v = stand;
        Runde &r = v.turniere[0].runden[1];
        for (auto &tanz : r.wertungen)
            std::swap(tanz[0], tanz[1]);
        const auto eigene = r.wertungen;
        const int a = std::min(r.startnummern[0], r.startnummern[1]), c = std::max(r.startnummern[0], r.startnummern[1]);
        b = hole(v, ganz);
        QCOMPARE(b.rundenVerworfen, 0);
        QCOMPARE(v.turniere[0].runden[1].wertungen, eigene);
        QVERIFY2(b.hinweise.join(u'\n').contains(QStringLiteral("anderer Platz: Nr. %1, %2").arg(a).arg(c)), qPrintable(b.hinweise.join(u'\n')));

        // Ausdrücklich gewählt: Der Stand der WDSF gilt, der Bericht nennt die Nummern trotzdem.
        was.auchAbweichende = true;
        b = hole(v, ganz);
        QCOMPARE(b.rundenVerworfen, 1);
        QCOMPARE(v.turniere[0].runden[1].wertungen, stand.turniere[0].runden[1].wertungen);
        QVERIFY(b.hinweise.join(u'\n').contains(QStringLiteral("Es gilt jetzt der Stand der WDSF")));
    }

    // Gegenprüfung zur Prüfrunde 3, N1: „WDSF aktualisieren“ ersetzte auch unveränderte Runden und verlor, was nur hier steht.
    void nurHierErfasstesBleibtBeimAktualisieren()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten halb = ergebnisdaten(9, 7);
        kreuzrunde(halb, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        WdsfWettbewerbsdaten ganz = halb;
        endrunde(ganz, {3, 0, 1, 2, 4, 5});
        WdsfVeranstaltungsdaten leer;
        leer.wettbewerbe = {ergebnisdaten(9, 7)};
        Veranstaltung v = veranstaltungAusWdsf(leer, QStringLiteral("Probe"));
        Turnier &t = v.turniere[0];
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false;
        const auto hole = [&](const WdsfWettbewerbsdaten &d) {
            WdsfImportbericht b;
            uebernimmWdsf(v, t, d, was, b, {}, "2027-03-06T20:00:00");
            return b;
        };
        const auto trage = [&](Runde &r) {
            const int erster = r.startnummern.front(), letzter = r.startnummern.back();
            r.auslosung.herkunft = Losherkunft::Ausgelost;
            r.auslosung.gruppen = {{r.startnummern}};
            r.auslosung.jeTanz = false;
            r.schrittvermerke = {{erster, false}};
            r.verwarnungen = {{letzter, "Probe"}};
            r.aufstellungen = {{t.meldungen.front().starterId, {"A, B"}}, {t.meldungen.back().starterId, {"C, D"}}};
            r.istzeiten = {{"2027-03-06T10:00:00", "2027-03-06T10:20:00", false}};
            r.beendet = "2027-03-06T10:30:00";
        };
        const auto bild = [&] { return QJsonDocument(turnierNachJson(t)).toJson(); };
        hole(halb);
        trage(t.runden[0]);
        t.runden[0].schnitt = 6;
        t.runden[0].schnittBegruendung = "so entschieden";
        t.ablauf.vorkommnisse = "keine";

        // Nichts Neues: gar nichts ändert sich.
        QByteArray vorher = bild();
        WdsfImportbericht b = hole(halb);
        QCOMPARE(bild(), vorher);
        QCOMPARE(b.rundenVerworfen, 0);
        QCOMPARE(b.runden, 0);
        QCOMPARE(b.rundenUnveraendert, 1);

        // Endrunde dazu: Runde 1 bleibt, wie sie ist.
        const QJsonObject runde1 = turnierNachJson(t).value(QStringLiteral("runden")).toArray().at(0).toObject();
        b = hole(ganz);
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(turnierNachJson(t).value(QStringLiteral("runden")).toArray().at(0).toObject(), runde1);
        QCOMPARE(t.ablauf.runde, 1);

        // Auch nach dem Abschluss.
        trage(t.runden[1]);
        t.runden[1].aufstellungen.pop_back(); // Nr. 19 steht nicht in der Endrunde
        t.runden[1].lifts = {{t.runden[1].startnummern[1], "Samba", t.wertungsrichterIds[0]}};
        schliesseTurnierAb(t, "2027-03-06T12:00:00");
        vorher = bild();
        b = hole(ganz);
        QCOMPARE(bild(), vorher);

        // Die WDSF berichtigt ein Kreuz: Nur diese Runde ist neu, und was hier dazu steht, bleibt.
        WdsfWettbewerbsdaten berichtigt = ganz;
        berichtigt.teilnehmer[8].runden[0].taenze[0].wertungen.clear();
        was.auchAbweichende = true;
        b = hole(berichtigt);
        QCOMPARE(b.rundenVerworfen, 1);
        QCOMPARE(b.rundenUnveraendert, 1);
        QCOMPARE(t.runden[0].wertungen[0][8][0], 0);
        QCOMPARE(t.runden[0].schnittBegruendung, std::string("so entschieden"));
        QCOMPARE(t.runden[0].beendet, std::string("2027-03-06T10:30:00"));
        QCOMPARE(t.runden[0].auslosung.gruppen.size(), size_t(1));
        QCOMPARE(t.runden[0].aufstellungen.size(), size_t(2));
        QCOMPARE(t.runden[0].schrittvermerke.size(), size_t(1));
        QCOMPARE(t.runden[0].verwarnungen.size(), size_t(1));
        QCOMPARE(t.runden[0].istzeiten.size(), size_t(1));
        QCOMPARE(t.runden[1].lifts.size(), size_t(1));
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QVERIFY2(!b.hinweise.join(u'\n').contains(QStringLiteral("entfallen")), qPrintable(b.hinweise.join(u'\n')));

        // Anderes Feld in der Endrunde (Nr. 17 statt Nr. 16): Was nicht mehr passt, nennt der Bericht.
        WdsfWettbewerbsdaten anderes = halb;
        endrunde(anderes, {3, 0, 1, 2, 4, 6});
        const int verwarnt = t.runden[1].verwarnungen.at(0).startnummer;
        QCOMPARE(verwarnt, 16);
        b = hole(anderes);
        QVERIFY(t.runden[1].auslosung.gruppen.empty() && t.runden[1].verwarnungen.empty());
        QCOMPARE(t.runden[1].aufstellungen.size(), size_t(1));
        QCOMPARE(t.runden[1].schrittvermerke.size(), size_t(1));
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("entfallen: Auslosung, Verwarnung Nr. 16")), qPrintable(text));
    }

    // Gegenprüfung zur Prüfrunde 3, N2 und N6: Ein halbfertiger Stand der WDSF galt danach bei AJS 24 als eigene Eingabe, weil die
    // Kreuze aller Paare vom Feld abhängen. Umgekehrt fiel eine eigene Korrektur ohne Wirkung auf die Summe nicht auf.
    void halberStandIstKeineEigeneEingabe()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten ganz = ergebnisdaten(12, 9);
        for (int i = 0; i < 12; ++i) {
            WdsfRunde r;
            r.name = QStringLiteral("1");
            r.kreuzeVerlangt = 6;
            for (const QString &name : latein()) {
                WdsfTanz tanz;
                tanz.name = name;
                tanz.gruppentanz = true;
                for (const WdsfOffizieller &o : ganz.offizielle) {
                    WdsfWertung w;
                    w.art = QStringLiteral("onScaleSkating");
                    w.wertungsrichter = o.id;
                    for (const char *k : {"tq", "mm", "ps", "cp"})
                        w.komponenten.insert(QLatin1String(k), 9.5 - 0.2 * ((i + o.id) % 12));
                    tanz.wertungen << w;
                }
                r.taenze << tanz;
            }
            ganz.teilnehmer[i].runden << r;
        }
        const auto jedesZweite = [&](const std::function<void(WdsfTeilnehmer &)> &f) {
            WdsfWettbewerbsdaten d = ganz;
            for (int i = 1; i < 12; i += 2)
                f(d.teilnehmer[i]);
            return d;
        };
        const auto ohneWertungen = jedesZweite([](WdsfTeilnehmer &p) {
            for (WdsfTanz &tanz : p.runden[0].taenze)
                tanz.wertungen.clear();
        });
        const auto ohneRunde = jedesZweite([](WdsfTeilnehmer &p) { p.runden.clear(); });
        WdsfWettbewerbsdaten ohneTaenze = ganz;
        for (WdsfTeilnehmer &p : ohneTaenze.teilnehmer)
            p.runden[0].taenze.resize(2);
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false;
        const auto hole = [&](Veranstaltung &v, const WdsfWettbewerbsdaten &d) {
            WdsfImportbericht b;
            uebernimmWdsf(v, v.turniere[0], d, was, b, {}, "2027-03-06T20:00:00");
            return b.hinweise.join(u'\n');
        };
        for (const WdsfWettbewerbsdaten &halb : {ohneWertungen, ohneRunde, ohneTaenze}) {
            Veranstaltung v = ausDaten(halb);
            const Turnier &t = v.turniere[0];
            QVERIFY(t.runden.size() == 1 && istAjsRunde(t.runden[0]) && ajsMitSkating(t.runden[0].ajs.regeln));
            const QString text = hole(v, ganz);
            QVERIFY2(!text.contains(QStringLiteral("etwas anderes")), qPrintable(text));
            QCOMPARE(t.runden[0].ajs.wertungen.size(), size_t(12 * 9 * 5));
        }
        // Freilos: Im halben Stand steht das Paar ohne Wertungen in der Runde, im ganzen nicht mehr.
        {
            WdsfWettbewerbsdaten frei = ganz;
            for (WdsfTanz &tanz : frei.teilnehmer[0].runden[0].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
            WdsfWettbewerbsdaten halb = frei;
            for (int i = 0; i < 12; i += 2)
                for (WdsfTanz &tanz : halb.teilnehmer[i].runden[0].taenze)
                    tanz.wertungen.clear();
            Veranstaltung v = ausDaten(halb);
            QCOMPARE(v.turniere[0].runden.at(0).startnummern.size(), size_t(12));
            const QString text = hole(v, frei);
            QVERIFY2(!text.contains(QStringLiteral("etwas anderes")), qPrintable(text));
            QVERIFY2(v.turniere[0].runden.at(0).startnummern.size() == 11, qPrintable(text));
        }
        // Eigene Korrektur eines Werts, der über und unter dem Schnitt gleich bleibt: dieselben Kreuze, trotzdem nicht still ersetzt.
        Veranstaltung v = ausDaten(ganz);
        AjsEintrag &e = *std::ranges::max_element(v.turniere[0].runden[0].ajs.wertungen, {}, &AjsEintrag::wert1);
        e.wert1 += 10;
        const int wert = e.wert1, nr = e.startnummer;
        const QString text = hole(v, ganz);
        QVERIFY2(text.contains(QStringLiteral("andere Wertungen: Nr. %1").arg(nr)), qPrintable(text));
        QCOMPARE(std::ranges::max(v.turniere[0].runden[0].ajs.wertungen, {}, &AjsEintrag::wert1).wert1, wert);
    }

    // Prüfrunde 3, G-V6: Änderte die WDSF nur die erlaubte Abweichung, hieß es „nichts geändert“, und hier galt weiter die alte.
    void geaenderteToleranzDerWdsf()
    {
        meldeRegelwerkAn();
        const auto daten = [](double toleranz) {
            WdsfWettbewerbsdaten d = ergebnisdaten(6, 10);
            for (int i = 0; i < 6; ++i) {
                WdsfRunde r;
                r.name = QStringLiteral("F");
                r.maxAbweichung = toleranz;
                for (const QString &name : latein()) {
                    WdsfTanz tanz;
                    tanz.name = name;
                    tanz.gruppentanz = true;
                    for (int k = 0; k < 10; ++k) {
                        WdsfWertung w;
                        w.art = QStringLiteral("onScale3");
                        w.wertungsrichter = 100 + k;
                        w.komponenten.insert(k % 2 ? QStringLiteral("mm") : QStringLiteral("tq"), 9.5 - 0.5 * i);
                        tanz.wertungen << w;
                    }
                    r.taenze << tanz;
                }
                d.teilnehmer[i].runden << r;
            }
            return d;
        };
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false;
        const auto hole = [&](Veranstaltung &v, const WdsfWettbewerbsdaten &d) {
            WdsfImportbericht b;
            uebernimmWdsf(v, v.turniere[0], d, was, b, {}, "2027-03-06T20:00:00");
            return b;
        };
        Veranstaltung v = ausDaten(daten(1.2));
        const AjsRunde &a = v.turniere[0].runden.at(0).ajs;
        QCOMPARE(a.toleranz, 120);
        // Derselbe Stand, oder einer ohne Angabe: nichts Neues.
        for (double gleich : {1.2, 0.0}) {
            const WdsfImportbericht b = hole(v, daten(gleich));
            QCOMPARE(b.rundenUnveraendert, 1);
            QCOMPARE(b.rundenVerworfen, 0);
            QCOMPARE(a.toleranz, 120);
            const QString h = b.hinweise.join(u'\n');
            QVERIFY2(!h.contains(QStringLiteral("andere Toleranz")) && !h.contains(QStringLiteral("Es gilt jetzt")), qPrintable(h));
        }
        // Eine andere: Wer recht hat, entscheidet ein Mensch. Bis dahin bleibt die hiesige, und der Bericht nennt die Runde.
        WdsfImportbericht b = hole(v, daten(1.5));
        QCOMPARE(a.toleranz, 120);
        QVERIFY2(b.hinweise.join(u'\n').contains(QStringLiteral("andere Toleranz: Endrunde")), qPrintable(b.hinweise.join(u'\n')));
        was.auchAbweichende = true;
        b = hole(v, daten(1.5));
        QCOMPARE(a.toleranz, 150);
        QCOMPARE(b.rundenUnveraendert, 0);
        QCOMPARE(b.rundenVerworfen, 1);
        QVERIFY2(b.hinweise.join(u'\n').contains(QStringLiteral("Es gilt jetzt die Toleranz der WDSF, 1,5 statt 1,2.")), qPrintable(b.hinweise.join(u'\n')));
    }

    // Ebenso N2, Endrunde mit Plätzen: Fehlte bei der WDSF noch ein Teil der Wertungsrichter, ändern die nachgereichten die Plätze.
    void nachgereichteWertungenSindKeineEigeneEingabe()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten ganz = ergebnisdaten(6, 7);
        endrunde(ganz, {0, 1, 2, 3, 4, 5});
        WdsfWettbewerbsdaten halb = ganz;
        for (int i = 0; i < 2; ++i) // die ersten drei sehen es andersherum als die übrigen vier
            for (WdsfTanz &tanz : ganz.teilnehmer[i].runden[0].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    if (w.wertungsrichter >= 103)
                        w.platz = 2 - i;
        for (WdsfTeilnehmer &p : halb.teilnehmer)
            for (WdsfTanz &tanz : p.runden[0].taenze)
                tanz.wertungen.resize(3);
        Veranstaltung v = ausDaten(halb);
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false;
        WdsfImportbericht b;
        uebernimmWdsf(v, v.turniere[0], ganz, was, b, {}, "2027-03-06T20:00:00");
        QCOMPARE(b.rundenVerworfen, 1);
        QCOMPARE(v.turniere[0].runden[0].wertungen[0][0].size(), size_t(7));
    }

    void ergebnisseAbgeschlossen()
    {
        // Turniertag 2027-03-06. Vorbei und mit Endrunde: abgeschlossen, ohne erfundene Zeiten.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten halb = ergebnisdaten(9, 7);
        kreuzrunde(halb, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        WdsfWettbewerbsdaten ganz = halb;
        endrunde(ganz, {3, 0, 1, 2, 4, 5});
        WdsfVeranstaltungsdaten leer;
        leer.wettbewerbe = {ergebnisdaten(9, 7)};
        const Veranstaltung basis = veranstaltungAusWdsf(leer, QStringLiteral("Probe"));
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        const auto hole = [&](Veranstaltung &v, const WdsfWettbewerbsdaten &d, const char *jetzt) {
            WdsfImportbericht b;
            uebernimmWdsf(v, v.turniere[0], d, was, b, {}, jetzt);
            return b.abgeschlossen;
        };

        Veranstaltung v = basis;
        const Turnier &t = v.turniere[0];
        // Nur die Vorrunde: läuft, auch am Tag danach.
        QCOMPARE(hole(v, halb, "2027-03-07T09:00:00"), 0);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);

        // Am Turniertag: Ergebnis steht, der Abschluss (Freigabe im Saal) bleibt von Hand.
        v = basis;
        QCOMPARE(hole(v, ganz, "2027-03-06T20:00:00"), 0);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(anzeigestand(t).zustand, Turnierzustand::Abgeschlossen);

        // Von Hand abgeschlossen, dann noch einmal geholt: bleibt abgeschlossen, das Gericht steht.
        schliesseTurnierAb(v.turniere[0], "2027-03-06T20:30:00");
        QCOMPARE(hole(v, ganz, "2027-03-06T21:00:00"), 1);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QCOMPARE(t.ablauf.ende, std::string("2027-03-06T20:30:00"));
        QCOMPARE(t.wertungsrichterIds.size(), size_t(7));

        // Am Tag danach, und am selben Tag, sobald die WDSF den Wettbewerb geschlossen hat.
        v = basis;
        QCOMPARE(hole(v, ganz, "2027-03-07T09:00:00"), 1);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QCOMPARE(t.ablauf.schritt, Ablaufschritt::Turnierende);
        QVERIFY(t.ablauf.beginn.empty() && t.ablauf.ende.empty());
        v = basis;
        ganz.wettbewerb.status = QStringLiteral("Closed");
        QCOMPARE(hole(v, ganz, "2027-03-06T20:00:00"), 1);
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
    }

    void ergebnisseAbschlussGrenzen()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten ganz = ergebnisdaten(9, 7);
        kreuzrunde(ganz, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(ganz, {3, 0, 1, 2, 4, 5});
        WdsfVeranstaltungsdaten leer;
        leer.wettbewerbe = {ergebnisdaten(9, 7)};
        const Veranstaltung basis = veranstaltungAusWdsf(leer, QStringLiteral("Probe"));
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        Veranstaltung v = basis;
        const Turnier &t = v.turniere[0];
        const auto hole = [&](const WdsfWettbewerbsdaten &d, const char *jetzt) {
            WdsfImportbericht b;
            uebernimmWdsf(v, v.turniere[0], d, was, b, {}, jetzt);
            return b;
        };

        // Kurz nach Mitternacht läuft der Turniertag noch; der Bericht nennt den Abschluss von Hand.
        WdsfImportbericht b = hole(ganz, "2027-03-07T01:30:00");
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QVERIFY(b.hinweise.join('\n').contains(QStringLiteral("selbst abschließen")));
        // Die Zeit der Übernahme ist nicht der Beginn; eine früher eingetragene fällt beim Abschließen weg.
        QVERIFY(t.ablauf.beginn.empty());
        v.turniere[0].ablauf.beginn = "2027-05-01T10:00:00";
        hole(ganz, "2027-05-02T10:00:00");
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QVERIFY(t.ablauf.beginn.empty());

        // Im Finale fehlt eine Wertung: Das vorhandene Ergebnis bleibt, auch das abgeschlossene Turnier.
        WdsfWettbewerbsdaten luecke = ganz;
        luecke.teilnehmer[0].runden[1].taenze[2].wertungen.removeLast();
        const std::vector<Runde> vorher = t.runden;
        b = hole(luecke, "2027-05-03T10:00:00");
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QCOMPARE(t.runden.size(), vorher.size());
        QCOMPARE(t.runden[1].wertungen, vorher[1].wertungen);
        QCOMPARE(b.rundenVerworfen, 0);
        QCOMPARE(b.runden, 0);
        QCOMPARE(b.abgeschlossen, 0);
        QVERIFY2(b.hinweise.join('\n').contains(QStringLiteral("nicht vollständig übernehmen")), qPrintable(b.hinweise.join('\n')));

        QVERIFY2(!b.hinweise.join('\n').contains(QStringLiteral("bleibt offen")), qPrintable(b.hinweise.join('\n')));

        // Laufendes Turnier mit gewerteter Vorrunde, bei der WDSF fehlen inzwischen die Offiziellen: Die Kreuze bleiben.
        v = basis;
        WdsfWettbewerbsdaten halb = ergebnisdaten(9, 7);
        kreuzrunde(halb, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        hole(halb, "2027-03-06T15:00:00");
        QCOMPARE(t.runden.size(), size_t(1));
        const auto kreuze = t.runden[0].wertungen;
        WdsfWettbewerbsdaten ohneGericht = halb;
        ohneGericht.offizielle.clear();
        for (WdsfTeilnehmer &p : ohneGericht.teilnehmer)
            for (WdsfTanz &tanz : p.runden[0].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.wertungsrichter += 5000;
        b = hole(ohneGericht, "2027-03-06T15:30:00");
        QCOMPARE(t.runden[0].wertungen, kreuze);
        QCOMPARE(b.rundenVerworfen, 0);
        QVERIFY2(b.hinweise.join('\n').contains(QStringLiteral("Wertungsrichter fehlen")), qPrintable(b.hinweise.join('\n')));
        // Eine Korrektur bei der WDSF mit weniger Kreuzen kommt dagegen an.
        WdsfWettbewerbsdaten korrigiert = halb;
        korrigiert.teilnehmer[0].runden[0].taenze[0].wertungen.removeFirst();
        b = hole(korrigiert, "2027-03-06T15:40:00");
        QCOMPARE(b.rundenVerworfen, 1);
        QCOMPARE(t.runden[0].wertungen[0][0][0], 0);

        // Die WDSF hat einen Wertungsrichter samt Wertungen herausgenommen und das Finale vollständig: Das gilt, auch
        // gegen ein hier vorhandenes Ergebnis.
        WdsfWettbewerbsdaten ohneRichter = ganz;
        ohneRichter.offizielle.removeLast();
        for (WdsfTeilnehmer &p : ohneRichter.teilnehmer)
            for (WdsfRunde &r : p.runden)
                for (WdsfTanz &tanz : r.taenze)
                    tanz.wertungen.removeIf([](const WdsfWertung &w) { return w.wertungsrichter == 106; });
        for (const WdsfWettbewerbsdaten &vorherig : {halb, ganz}) {
            v = basis;
            hole(vorherig, "2027-03-06T15:00:00");
            b = hole(ohneRichter, "2027-05-03T10:00:00");
            QVERIFY2(b.rundenVerworfen > 0, qPrintable(b.hinweise.join('\n')));
            QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
            QCOMPARE(t.runden[1].wertungen[0][0].size(), size_t(6));
        }

        // Hier schon von Hand abgeschlossen: keine Aufforderung mehr, es zu tun.
        v = basis;
        hole(ganz, "2027-03-06T20:00:00");
        schliesseTurnierAb(v.turniere[0], "2027-03-06T20:30:00");
        b = hole(ganz, "2027-03-06T21:00:00");
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QVERIFY(!b.hinweise.join('\n').contains(QStringLiteral("selbst abschließen")));

        // Ohne vorhandenes Ergebnis: übernommen, offen, mit Grund.
        v = basis;
        b = hole(luecke, "2027-05-03T10:00:00");
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Laeuft);
        QCOMPARE(b.abgeschlossen, 0);
        QVERIFY2(b.hinweise.join('\n').contains(QStringLiteral("Kein vollständiges Endergebnis")), qPrintable(b.hinweise.join('\n')));

        // Ein Wertungsrichter fehlt in der Liste der Offiziellen: Der Bericht sagt es.
        WdsfVeranstaltungsdaten ohneEinen;
        WdsfWettbewerbsdaten sechs = ganz;
        sechs.offizielle.removeLast();
        ohneEinen.wettbewerbe = {sechs};
        WdsfImportbericht bs;
        veranstaltungAusWdsf(ohneEinen, QStringLiteral("Probe"), &bs);
        QVERIFY2(bs.hinweise.join('\n').contains(QStringLiteral("Liste der Offiziellen")), qPrintable(bs.hinweise.join('\n')));
    }

    void ergebnisseGesetztePaare()
    {
        // Freilos: in Runde 1 lauter „set“-Kreuze, das Paar tanzt erst Runde 2.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        for (WdsfTanz &tanz : d.teilnehmer[0].runden[0].taenze)
            for (WdsfWertung &w : tanz.wertungen)
                w.gesetzt = true;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"));
        const Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(1));
        QCOMPARE(t.runden[0].startnummern.size(), size_t(8));
        QVERIFY(!std::count(t.runden[0].startnummern.begin(), t.runden[0].startnummern.end(), 11));
        QCOMPARE(meldungVon(t, findeMeldung(t, 11)->starterId)->gesetztFuerRunde, 2);
    }

    void ergebnisseRedance()
    {
        // Wie im Echtlauf (World Open 2016): Paar 0 hat ein Freilos (in 1 und R gesetzt), aus Runde 1 kommen
        // vier direkt weiter (in R gesetzt), die übrigen sechs tanzen die Redance, zwei davon kommen weiter.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(11, 7);
        const auto setze = [&](int i, const QString &runde) {
            for (WdsfRunde &r : d.teilnehmer[i].runden)
                if (r.name == runde)
                    for (WdsfTanz &tanz : r.taenze)
                        for (WdsfWertung &w : tanz.wertungen)
                            w.gesetzt = true;
        };
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, [](int i) { return i <= 4 ? 7 : 11 - i; });
        setze(0, QStringLiteral("1"));
        kreuzrunde(d, QStringLiteral("2"), {0, 1, 2, 3, 4, 5, 6}, [](int i) { return i < 6 ? 7 : 2; });
        endrunde(d, {0, 1, 2, 3, 4, 5});
        // Die Redance steht in den Daten der WDSF hinter dem Finale.
        kreuzrunde(d, QStringLiteral("R"), {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, [](int i) { return i <= 4 ? 7 : i <= 6 ? 6 : 11 - i; });
        for (int i = 0; i <= 4; ++i)
            setze(i, QStringLiteral("R"));
        d.teilnehmer[6].platz = 7;
        d.teilnehmer[7].platz = 8;
        d.teilnehmer[8].platz = 9;
        d.teilnehmer[9].platz = 10;
        d.teilnehmer[10].platz = 11;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        const Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 4, qPrintable(b.hinweise.join('\n')));
        QCOMPARE(t.runden[0].startnummern.size(), size_t(10)); // ohne das Freilos
        QCOMPARE(t.runden[0].schnitt, 4);                      // direkt weiter
        QCOMPARE(t.runden[1].bezeichnung, std::string("Redance"));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{16, 17, 18, 19, 20, 21}));
        QCOMPARE(t.runden[1].schnitt, 2);
        QCOMPARE(t.runden[2].startnummern, (std::vector<int>{11, 12, 13, 14, 15, 16, 17}));
        QVERIFY(istHoffnungsrunde(t, 1));
        QCOMPARE(findeMeldung(t, 11)->gesetztFuerRunde, 2);
        QCOMPARE(findeMeldung(t, 12)->gesetztFuerRunde, 0); // direkt qualifiziert ist kein Freilos
        QCOMPARE(b.plaetzeVerglichen, 11);
        QVERIFY2(b.plaetzeGleich == 11, qPrintable(b.hinweise.join('\n')));
    }

    void ergebnisseFreilosZweiRunden()
    {
        // Sternregel mit zwei Stufen (Grand Slam 2019): Paar 0 ist in Runde 1 und 2 gesetzt, Paar 1 nur in Runde 1.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(10, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, [](int i) { return i < 8 ? 7 : 1; });
        kreuzrunde(d, QStringLiteral("2"), {0, 1, 2, 3, 4, 5, 6, 7}, [](int i) { return i < 6 ? 7 : 1; });
        for (const auto &[i, runde] : {std::pair{0, 0}, std::pair{0, 1}, std::pair{1, 0}})
            for (WdsfTanz &tanz : d.teilnehmer[i].runden[runde].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"));
        const Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(t.runden[0].startnummern.size(), size_t(8));
        QCOMPARE(t.runden[1].startnummern, (std::vector<int>{12, 13, 14, 15, 16, 17, 18}));
        QCOMPARE(findeMeldung(t, 11)->gesetztFuerRunde, 3);
        QCOMPARE(findeMeldung(t, 12)->gesetztFuerRunde, 2);
    }

    void bestandUndLizenzen()
    {
        WdsfBestand b;
        b.stand = QDateTime(QDate(2026, 12, 24), QTime(23, 31));
        const auto person = [&](int min, const QString &vor, const QString &nach, const QString &art, const QString &division = QStringLiteral("General")) {
            WdsfPerson p;
            p.min = min;
            p.vorname = vor;
            p.nachname = nach;
            p.name = vor + QLatin1Char(' ') + nach;
            WdsfLizenz l;
            l.art = art;
            l.division = division;
            p.lizenzen << l;
            b.personen << p;
        };
        const auto paar = [&](const QString &id, int h, int d) {
            WdsfPaar p;
            p.id = id;
            p.minHerr = h;
            p.minDame = d;
            p.vornameHerr = b.personen[b.personen.size() - 2].vorname;
            p.nachnameHerr = b.personen[b.personen.size() - 2].nachname;
            p.vornameDame = b.personen.last().vorname;
            p.nachnameDame = b.personen.last().nachname;
            p.name = p.vornameHerr + QStringLiteral(" - ") + p.vornameDame;
            b.paare << p;
        };
        person(101, QStringLiteral("Max"), QStringLiteral("Muster"), QStringLiteral("Athlete"));
        person(102, QStringLiteral("Erika"), QStringLiteral("Beispiel"), QStringLiteral("Athlete"));
        paar(QStringLiteral("rls-1"), 101, 102);
        person(201, QStringLiteral("José"), QStringLiteral("Núñez"), QStringLiteral("Athlete"));
        person(202, QStringLiteral("Zoë"), QStringLiteral("Šimek"), QStringLiteral("Athlete"));
        paar(QStringLiteral("rls-2"), 201, 202);
        person(302, QStringLiteral("Dana"), QStringLiteral("Allein"), QStringLiteral("Athlete"));
        person(901, QStringLiteral("Rita"), QStringLiteral("Richter"), QStringLiteral("Adjudicator"));
        person(902, QStringLiteral("Tom"), QStringLiteral("Tänzer"), QStringLiteral("Athlete")); // wertet ohne Lizenz
        person(903, QStringLiteral("Carla"), QStringLiteral("Chair"), QStringLiteral("Chairperson"));
        b.indiziere();

        // Gültigkeit: sieben Tage ab Abruf.
        QCOMPARE(b.gueltigBis(), QDate(2026, 12, 31));
        QVERIFY(!b.abgelaufen(QDate(2026, 12, 31)));
        QVERIFY(b.abgelaufen(QDate(2027, 1, 1)));
        QVERIFY(WdsfBestand().abgelaufen());

        // Ablage und Suche
        QTemporaryDir ordner;
        const QString datei = ordner.filePath(QStringLiteral("wdsf/bestand.tzb"));
        QString fehler;
        QVERIFY2(speichereWdsfBestand(b, datei, &fehler), qPrintable(fehler));
        WdsfBestand g;
        QVERIFY(ladeWdsfBestand(g, datei, &fehler));
        QCOMPARE(g.personen.size(), b.personen.size());
        QCOMPARE(g.paare.size(), 2);
        QCOMPARE(g.stand.toUTC(), b.stand.toUTC());
        QVERIFY(g.person(201) && g.person(201)->lizenzen.value(0).art == QLatin1String("Athlete"));
        QVERIFY(g.paar(QStringLiteral("RLS-2")) && g.paar(202, 201) == g.paar(QStringLiteral("rls-2")));
        QCOMPARE(g.suchePersonen(QStringLiteral("nunez jose")).size(), 1); // ohne Akzente, Reihenfolge egal
        QCOMPARE(g.suchePaare(QStringLiteral("simek")).size(), 1);
        QCOMPARE(g.suchePersonen(QStringLiteral("902")).size(), 1);
        WdsfBestand keiner;
        QVERIFY(!ladeWdsfBestand(keiner, ordner.filePath(QStringLiteral("fehlt.tzb")), &fehler) && keiner.leer());

        // Veranstaltung: drei Paare, zwei Wertungsrichter, Chairperson
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.wettbewerbsart = "Einzel";
        t.turnierform = "WDSF Open";
        t.zulassung = "WDSF";
        t.turnierart = "Standard";
        t.datum = "2026-12-27";
        const auto starter = [&](int id, const char *vh, const char *nh, const char *mh, const char *vd, const char *nd, const char *md, const char *paarId) {
            Starter s;
            s.id = id;
            s.partner = {vh, nh, {}, mh};
            s.partnerin = {vd, nd, {}, md};
            s.wdsfKennung = paarId;
            v.starter.push_back(s);
            Meldung m;
            m.starterId = id;
            m.startnummer = 10 + id;
            t.meldungen.push_back(m);
        };
        starter(1, "Max", "Muster", "101", "Erika", "Beispiel", "102", "");      // in Ordnung, Kennung fehlt bei uns
        starter(2, "Zoe", "Simek", "", "Jose", "Nunez", "", "");                 // ohne MIN, Namen gedreht und ohne Akzente
        starter(3, "Otto", "Ohne", "301", "Dana", "Allein", "302", "");          // Herr nicht im Bestand
        v.wertungsrichter.push_back({1, "A", "Rita Richter", {}, "901", {}});
        v.wertungsrichter.push_back({2, "B", "Tom Tänzer", {}, "902", {}});
        t.wertungsrichterIds = {1, 2};
        v.funktionaere.push_back({1, "Chairperson", "Carla Chair", {}, "903"});
        t.rollen.chairmanId = 1;
        v.turniere.push_back(t);
        Turnier dtv = t; // kein WDSF-Turnier: bleibt außen vor
        dtv.id = 2;
        dtv.turnierform = "";
        dtv.zulassung = "";
        v.turniere.push_back(dtv);
        QCOMPARE(wdsfTurniereZurPruefung(v), QList<int>{1});

        const WdsfLizenzpruefung p = pruefeWdsfLizenzen(v, {}, g);
        QCOMPARE(p.geprueft, 6);
        QCOMPARE(p.befunde[0].stufe, WdsfBefundstufe::InOrdnung);
        QCOMPARE(p.befunde[0].paarId, QStringLiteral("rls-1"));
        QCOMPARE(p.befunde[1].stufe, WdsfBefundstufe::Hinweis);
        QCOMPARE(p.befunde[1].minHerr, 202); // unsere erste Person ist dort die Dame
        QCOMPARE(p.befunde[1].minDame, 201);
        QCOMPARE(p.befunde[1].paarId, QStringLiteral("rls-2"));
        QCOMPARE(p.befunde[2].stufe, WdsfBefundstufe::Fehler);
        QVERIFY2(p.befunde[2].texte.join(' ').contains(QStringLiteral("301")), qPrintable(p.befunde[2].texte.join(' ')));
        QCOMPARE(p.befunde[3].stufe, WdsfBefundstufe::InOrdnung); // Wertungsrichterin
        QCOMPARE(p.befunde[4].stufe, WdsfBefundstufe::Fehler);    // ohne Lizenz als Wertungsrichter
        QCOMPARE(p.befunde[5].stufe, WdsfBefundstufe::InOrdnung); // Chairperson
        QCOMPARE(p.fehler, 2);
        QCOMPARE(p.hinweise, 1);
        QCOMPARE(p.vorschlaege, 2);

        QCOMPARE(ergaenzeWdsfKennungen(v, p), 2);
        QCOMPARE(v.starter[0].wdsfKennung, std::string("rls-1"));
        QCOMPARE(v.starter[1].partner.wdsfId, std::string("202"));
        QCOMPARE(v.starter[1].partnerin.wdsfId, std::string("201"));
        QCOMPARE(pruefeWdsfLizenzen(v, {}, g).vorschlaege, 0);
        QCOMPARE(pruefeWdsfLizenzen(v, {}, g).befunde[1].stufe, WdsfBefundstufe::InOrdnung);

        // DJs brauchen eine WDSF-Lizenz. Die MIN steht im Feld WDSF-ID, auch bei der Chairperson.
        {
            Veranstaltung w = v;
            WdsfBestand mitDj = g;
            WdsfPerson dj;
            dj.min = 904;
            dj.name = QStringLiteral("Dora");
            dj.nachname = QStringLiteral("Jockey");
            dj.lizenzen << WdsfLizenz{};
            dj.lizenzen[0].art = QStringLiteral("DJ");
            mitDj.personen << dj;
            mitDj.indiziere();
            w.funktionaere[0].verbandsId.clear();
            w.funktionaere[0].wdsfId = "903";
            const auto musik = [&w](int id, const char *min) {
                Funktionaer f;
                f.id = id;
                f.name = "Dora Jockey";
                f.wdsfId = min;
                w.funktionaere.push_back(f);
            };
            musik(2, "904"); // Lizenz als DJ
            musik(3, "902"); // andere Lizenz
            musik(4, "");    // ohne MIN
            w.turniere[0].rollen.musikIds = {2, 3, 4};
            const auto l = pruefeWdsfLizenzen(w, {}, mitDj).befunde;
            QCOMPARE(l.size(), 9);
            QCOMPARE(l[5].stufe, WdsfBefundstufe::InOrdnung);
            QCOMPARE(l[6].stufe, WdsfBefundstufe::InOrdnung);
            QCOMPARE(l[6].rolle, QStringLiteral("DJ"));
            QCOMPARE(l[7].stufe, WdsfBefundstufe::Fehler);
            QCOMPARE(l[8].stufe, WdsfBefundstufe::Fehler);
        }

        // Onlineprüfung: Einzelabrufe mit Status, Ablauf und Sperre.
        WdsfBestand o;
        o.vollstaendig = false;
        o.personen = {g.personen[0], g.personen[1]};
        o.personen[0].lizenzen[0].status = QStringLiteral("Expired");
        o.personen[0].lizenzen[0].gueltigBis = QDate(2026, 11, 1);
        o.personen[1].lizenzen[0].status = QStringLiteral("Active");
        o.personen[1].lizenzen[0].meisterschaftGesperrtBis = QDate(2027, 1, 31);
        o.paare = {g.paare[0]};
        o.paare[0].status = QStringLiteral("Retired");
        o.indiziere();
        const WdsfLizenzpruefung online = pruefeWdsfLizenzen(v, {}, o);
        const QString text = online.befunde[0].texte.join(' ');
        QCOMPARE(online.befunde[0].stufe, WdsfBefundstufe::Fehler);
        QVERIFY2(text.contains(QStringLiteral("Expired")) && text.contains(QStringLiteral("01.11.2026")) && text.contains(QStringLiteral("Retired"))
                     && text.contains(QStringLiteral("31.01.2027")),
                 qPrintable(text));
    }

    void sternpaareNachRangliste()
    {
        // 50 Paare in einer WM: die Rundentabelle sieht bis zu 6 Freilose vor. In der Rangliste stehen acht
        // der Paare; eines davon hinter Platz 50, eines ist abgemeldet.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(50, 9);
        d.wettbewerb.art = QStringLiteral("WORLD CHAMPIONSHIP");
        d.wettbewerb.disziplin = QStringLiteral("STANDARD");
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"));
        Turnier &t = v.turniere[0];
        WdsfRanglistenFilter f;
        QString grund;
        QVERIFY2(wdsfRanglisteZumTurnier(t, f, &grund), qPrintable(grund));
        QCOMPARE(f.altersgruppe, QStringLiteral("Adult"));
        QCOMPARE(f.disziplin, QStringLiteral("Standard"));
        QCOMPARE(f.division, QStringLiteral("General"));
        QCOMPARE(f.datum.day(), 1);
        // R4-WR-1: Die Professional Division hat eine eigene Rangliste; „PD“ gehört dort nicht in die Altersgruppe.
        for (const auto &[gruppe, soll] : {std::pair{"PD Adult", "Adult"}, std::pair{"PD Senior I", "Senior I"}}) {
            Turnier pd = t;
            WdsfRanglistenFilter p;
            pd.startgruppe = gruppe;
            QVERIFY(wdsfRanglisteZumTurnier(pd, p, &grund));
            QCOMPARE(p.altersgruppe, QString::fromLatin1(soll));
            QCOMPARE(p.division, QStringLiteral("Professional"));
        }

        QList<WdsfRanglistenplatz> liste;
        const auto zeile = [&](int platz, int paar, bool ueberMin = false) {
            WdsfRanglistenplatz r;
            r.platz = platz;
            r.punkte = 5000 - platz;
            r.name = QStringLiteral("Paar %1").arg(paar);
            if (paar < 0)
                r.paarId = QStringLiteral("rls-fremd%1").arg(platz);
            else if (ueberMin) {
                r.minHerr = 10000300 + paar;
                r.minDame = 10000400 + paar;
            } else
                r.paarId = QStringLiteral("RLS-%1").arg(paar); // Groß- und Kleinschreibung egal
            liste << r;
        };
        zeile(1, -1);
        zeile(2, 7);
        zeile(3, 3, true); // nur über die beiden MIN zu finden
        zeile(5, 9);
        zeile(8, 20);
        zeile(13, 21);
        zeile(21, 22);
        zeile(34, 23);
        zeile(49, 24);
        zeile(70, 25);
        findeMeldung(t, 20)->status = Meldestatus::Abgemeldet;
        const Regelwerk &regeln = regelnDesTurniers(v, t);
        const WdsfSternvorschlag e = wdsfSternpaare(v, t, liste, regeln);
        QCOMPARE(e.paare, 49);
        QCOMPARE(e.hoechstens, 6);
        QCOMPARE(e.zeilen.size(), 10);
        QCOMPARE(e.inRangliste, 8);
        QCOMPARE(e.zeilen[0].starterId, 0);
        QVERIFY(e.zeilen[2].starterId != 0); // über die MIN
        QSet<int> vorschlag;
        for (const WdsfSternzeile &z : e.zeilen)
            if (z.vorschlag)
                vorschlag.insert(z.startnummer);
        // Paar 9 startet nicht, Platz 70 liegt hinter der Grenze: 7, 3, 20, 21, 22, 23 (Startnummer = 11 + Paar).
        QCOMPARE(vorschlag, (QSet<int>{18, 14, 31, 32, 33, 34}));

        QSet<int> wahl;
        for (const WdsfSternzeile &z : e.zeilen)
            if (z.vorschlag)
                wahl.insert(z.starterId);
        findeMeldung(t, 40)->gesetztFuerRunde = 2; // von Hand gesetzt, jetzt nicht mehr gewählt
        QCOMPARE(uebernimmSternpaare(t, e, wahl, QDate(2027, 3, 1)), 7);
        QCOMPARE(findeMeldung(t, 18)->gesetztFuerRunde, 2);
        QCOMPARE(findeMeldung(t, 18)->weltranglistenplatz, 2);
        QCOMPARE(findeMeldung(t, 36)->weltranglistenplatz, 70);
        QCOMPARE(findeMeldung(t, 36)->gesetztFuerRunde, 0);
        QCOMPARE(findeMeldung(t, 40)->gesetztFuerRunde, 0);
        QCOMPARE(t.weltranglisteStand, std::string("2027-03-01"));
        QCOMPARE(wdsfGesetztePaare(t, false).size(), size_t(6));
        // Mit Runden bleiben die Freilose stehen, die Plätze kommen trotzdem.
        t.runden.push_back({});
        QCOMPARE(uebernimmSternpaare(t, e, {}, QDate(2027, 3, 1)), 0);
        QCOMPARE(findeMeldung(t, 18)->gesetztFuerRunde, 2);
        // Formation und fremde Verbände haben keine Paar-Rangliste.
        Turnier anders = t;
        anders.wettbewerbsart = "Formation";
        QVERIFY(!wdsfRanglisteZumTurnier(anders, f, &grund));
        QVERIFY(!grund.isEmpty());
    }

    void ergebnisseAbsoluteWertung()
    {
        // Formation wie im Echtlauf (Bremen): ein Vortrag, fünf Wertungsrichter mit tq und mm, fünf mit ps und cp.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(6, 10, QStringLiteral("FORMATION LATIN"));
        for (int i = 0; i < 6; ++i) {
            WdsfRunde r;
            r.name = QStringLiteral("F");
            r.maxAbweichung = 1.0;
            WdsfTanz tanz;
            tanz.name = QStringLiteral("FORMATION LATIN");
            for (int k = 0; k < 10; ++k) {
                WdsfWertung w;
                w.art = QStringLiteral("onScale3");
                w.wertungsrichter = 100 + k;
                const double wert = 9.5 - 0.5 * i;
                if (k % 2 == 0)
                    w.komponenten = {{QStringLiteral("tq"), wert}, {QStringLiteral("mm"), wert - 0.25}};
                else
                    w.komponenten = {{QStringLiteral("ps"), wert}, {QStringLiteral("cp"), wert - 0.25}};
                tanz.wertungen << w;
            }
            r.taenze << tanz;
            d.teilnehmer[i].runden << r;
            d.teilnehmer[i].platz = i + 1;
        }
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        const Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 1, qPrintable(b.hinweise.join('\n')));
        const Runde &r = t.runden[0];
        QVERIFY(istAjsRunde(r));
        QCOMPARE(r.ajs.toleranz, 100);
        QCOMPARE(r.ajs.gruppen.size(), size_t(2));
        QCOMPARE(r.ajs.gruppen[0].size(), size_t(5));
        QCOMPARE(r.ajs.wertungen.size(), size_t(60));
        const AjsEintrag &e = r.ajs.wertungen.front();
        QCOMPARE(e.wert1 - e.wert2, 25);
        QVERIFY2(werteAjsRunde(t, r).auswertbar, qPrintable(b.hinweise.join('\n')));
        QCOMPARE(b.plaetzeVerglichen, 6);
        QVERIFY2(b.plaetzeGleich == 6, qPrintable(b.hinweise.join('\n')));
    }

    void ergebnisseAbsoluteEndrunde_data()
    {
        QTest::addColumn<bool>("formation");
        QTest::addColumn<int>("starter");
        QTest::addColumn<int>("finalisten"); // 0 = nur das Finale
        QTest::newRow("Formation, 3 Teams, nur F") << true << 3 << 0;
        QTest::newRow("Formation, 6 Teams, nur F") << true << 6 << 0;
        QTest::newRow("Formation, 8 Teams, nur F") << true << 8 << 0;
        QTest::newRow("Formation, 8 Teams, 1 und F") << true << 8 << 5;
        QTest::newRow("Paare, 8, nur F") << false << 8 << 0;
        QTest::newRow("Paare, 12, 1 und F") << false << 12 << 6;
    }
    void ergebnisseAbsoluteEndrunde()
    {
        // „F“ vergibt die Plätze, auch wenn der Rundenplan hier eine Vorrunde vorsähe: Das Turnier ist fertig.
        QFETCH(bool, formation);
        QFETCH(int, starter);
        QFETCH(int, finalisten);
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(starter, 10, formation ? QStringLiteral("FORMATION LATIN") : QStringLiteral("LATIN"));
        d.wettbewerb.status = QStringLiteral("Closed");
        const auto runde = [&](const QString &name, int n) {
            for (int i = 0; i < n; ++i) {
                WdsfRunde r;
                r.name = name;
                r.maxAbweichung = 1.0;
                for (const QString &tanzname : formation ? QStringList{QStringLiteral("FORMATION LATIN")} : latein()) {
                    WdsfTanz tanz;
                    tanz.name = tanzname;
                    tanz.gruppentanz = !formation;
                    for (int k = 0; k < 10; ++k) {
                        WdsfWertung w;
                        w.art = QStringLiteral("onScale3");
                        w.wertungsrichter = 100 + k;
                        const double wert = 9.5 - 0.25 * i;
                        if (formation)
                            w.komponenten = k % 2 == 0 ? QMap<QString, double>{{QStringLiteral("tq"), wert}, {QStringLiteral("mm"), wert}}
                                                       : QMap<QString, double>{{QStringLiteral("ps"), wert}, {QStringLiteral("cp"), wert}};
                        else
                            w.komponenten = {{k % 2 == 0 ? QStringLiteral("tq") : QStringLiteral("mm"), wert}};
                        tanz.wertungen << w;
                    }
                    r.taenze << tanz;
                }
                d.teilnehmer[i].runden << r;
            }
        };
        if (finalisten)
            runde(QStringLiteral("1"), starter);
        runde(QStringLiteral("F"), finalisten ? finalisten : starter);
        for (int i = 0; i < starter; ++i)
            d.teilnehmer[i].platz = i + 1;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        const Turnier &t = v.turniere[0];
        const QByteArray bericht = b.hinweise.join('\n').toUtf8();
        QVERIFY2(t.runden.size() == size_t(finalisten ? 2 : 1), bericht.constData());
        for (const Runde &r : t.runden)
            QVERIFY(istAjsRunde(r));
        if (finalisten)
            QVERIFY(!istPlatzierungsrunde(t.runden[0]));
        QVERIFY(istPlatzierungsrunde(t.runden.back()));
        QVERIFY2(endergebnisSteht(t), bericht.constData());
        QCOMPARE(t.ablauf.zustand, Ablaufzustand::Abgeschlossen);
        QCOMPARE(b.abgeschlossen, 1);
        QVERIFY2(b.plaetzeVerglichen == starter && b.plaetzeGleich == starter, bericht.constData());
    }

    void soloAusDaten()
    {
        // Wie im Echtlauf: participants.single, eine Person in „athletes“, noch keine Startnummer.
        bool ok = false;
        const WdsfTeilnehmer solo = liesWdsfTeilnehmer(R"({"personId":10148795,"name":"Margarita Gofman","country":"Spain","performanceName":null,
            "athletes":[{"name":"Margarita","surname":"Gofman","min":10148795,"country":"","yearOfBirth":2014}],"id":2413322,"status":"Registered","rank":"0"})",
                                                       "application/vnd.worlddancesport.participant.single+json", &ok);
        QVERIFY(ok);
        QCOMPARE(solo.art, WdsfTeilnehmerart::Einzel);
        // Dieselbe Person tanzt auch im Paar: das ist ein anderer Starter.
        WdsfTeilnehmer paar;
        paar.paarId = QStringLiteral("rls-9");
        paar.startnummer = 4;
        paar.athleten = {WdsfAthlet{10148795, QStringLiteral("Margarita"), QStringLiteral("Gofman"), {}, 0, {}},
                         WdsfAthlet{10148796, QStringLiteral("Pablo"), QStringLiteral("Prueba"), {}, 0, {}}};

        WdsfVeranstaltungsdaten d;
        WdsfWettbewerbsdaten s1, s2, p;
        s1.wettbewerb.id = 67658;
        s1.wettbewerb.name = QStringLiteral("WDSF Open Solo Latin Female Junior I in Wuppertal - Germany on 15/01/2027");
        s1.wettbewerb.disziplin = QStringLiteral("SOLO LATIN");
        s1.wettbewerb.altersgruppe = QStringLiteral("JUNIOR I");
        s1.wettbewerb.art = QStringLiteral("OPEN");
        s1.wettbewerb.datum = QDate(2027, 1, 15);
        QVERIFY(wdsfWettbewerbUebernehmbar(s1.wettbewerb));
        s1.teilnehmer = {solo};
        s2 = s1;
        s2.wettbewerb.id = 67668;
        s2.wettbewerb.datum = QDate(2027, 1, 16);
        p.wettbewerb = s1.wettbewerb;
        p.wettbewerb.id = 67662;
        p.wettbewerb.name = QStringLiteral("WDSF Open Latin Junior I in Wuppertal - Germany on 16/01/2027");
        p.wettbewerb.disziplin = QStringLiteral("LATIN");
        p.wettbewerb.datum = QDate(2027, 1, 16);
        p.teilnehmer = {paar};
        d.wettbewerbe = {s1, p, s2};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(d, QStringLiteral("Wuppertal"), &b);
        // Solo ist in der Fassung 2027 eine eigene Wettbewerbsart ohne absolute Wertung (Solo Rules I.5, I.11).
        QCOMPARE(v.turniere[0].wettbewerbsart, std::string("SoloWeiblich"));
        QCOMPARE(v.turniere[1].wettbewerbsart, std::string("Einzel"));
        QCOMPARE(v.turniere[0].taenze.size(), size_t(5));
        {
            WdsfVeranstaltungsdaten kinder;
            WdsfWettbewerbsdaten k = s1;
            k.wettbewerb.name = QStringLiteral("WDSF Open Solo Latin Male Juvenile I in Wuppertal - Germany on 15/01/2027");
            k.wettbewerb.altersgruppe = QStringLiteral("JUVENILE I");
            kinder.wettbewerbe = {k};
            const Veranstaltung kv = veranstaltungAusWdsf(kinder, QStringLiteral("Wuppertal"));
            QCOMPARE(kv.turniere[0].wettbewerbsart, std::string("SoloMaennlich"));
            QCOMPARE(kv.turniere[0].startgruppe, std::string("Juvenile I"));
            QCOMPARE(kv.turniere[0].taenze, (std::vector<std::string>{"Samba", "Cha-Cha-Cha", "Jive"}));
        }
        QCOMPARE(v.turniere.size(), size_t(3));
        const Turnier &t = v.turniere[0];
        QCOMPARE(t.turnierart, std::string("Latein"));
        QCOMPARE(t.startgruppe, std::string("Junior I"));
        QCOMPARE(t.titel, std::string("WDSF Open Solo Latin Female Junior I"));
        QCOMPARE(t.taenze.size(), size_t(5));
        QVERIFY(v.turniere[1].titel.empty()); // das Paarturnier
        // Solistin einmal, in beiden Solo-Turnieren gemeldet; das Paar daneben.
        QCOMPARE(v.starter.size(), size_t(2));
        QCOMPARE(v.starter[0].art, StarterArt::Einzel);
        QCOMPARE(v.starter[0].partner.vorname, std::string("Margarita"));
        QCOMPARE(v.starter[0].partner.wdsfId, std::string("10148795"));
        QVERIFY(v.starter[0].partnerin.nachname.empty());
        QCOMPARE(v.starter[1].art, StarterArt::Paar);
        QCOMPARE(v.turniere[2].meldungen.size(), size_t(1));
        QCOMPARE(v.turniere[2].meldungen[0].starterId, v.starter[0].id);
        QVERIFY(v.turniere[0].meldungen[0].startnummer > 0);
        // Seit die Art erkannt wird, bleibt der Hinweis nur, wo der Name kein Geschlecht nennt.
        QCOMPARE(b.hinweise.filter(QStringLiteral("Solo-Wettbewerb")).size(), 0);
        d.wettbewerbe[0].wettbewerb.name = QStringLiteral("WDSF Open Solo Latin Junior I in Wuppertal - Germany on 15/01/2027");
        WdsfImportbericht ohne;
        const Veranstaltung x = veranstaltungAusWdsf(d, QStringLiteral("Wuppertal"), &ohne);
        QCOMPARE(x.turniere[0].wettbewerbsart, std::string("Einzel"));
        QCOMPARE(ohne.hinweise.filter(QStringLiteral("1 Solo-Wettbewerb")).size(), 1);
    }

    void ladenNurOffizielle()
    {
        Aufbau a;
        WdsfVeranstaltungslader lader(a.client);
        WdsfWettbewerb w;
        w.id = 1000;
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        lader.ladeDaten({}, {w}, {true, false});
        QVERIFY(fertig.wait(5000));
        const auto daten = fertig.first().first().value<WdsfVeranstaltungsdaten>();
        QCOMPARE(daten.wettbewerbe.first().offizielle.size(), 4);
        QVERIFY(daten.wettbewerbe.first().teilnehmer.isEmpty());
        for (const QString &anfrage : a.api.anfragen)
            QVERIFY2(!anfrage.contains(QStringLiteral("participant")), qPrintable(anfrage));
        // Nur die Nummer ist bekannt: Der Lader holt den Wettbewerb dazu. Die Disziplin zeigt eine falsche Nummer, am Status hängt
        // bei Ergebnissen der Abschluss.
        QVERIFY(!daten.wettbewerbe.first().wettbewerb.disziplin.isEmpty());
        WdsfUebernahme was;
        was.ergebnisse = true;
        lader.ladeDaten({}, {w}, was);
        QTRY_COMPARE_WITH_TIMEOUT(fertig.size(), 2, 5000);
        QCOMPARE(fertig.last().first().value<WdsfVeranstaltungsdaten>().wettbewerbe.first().wettbewerb.status, QStringLiteral("Registering"));
    }

    // --- Schreiben --------------------------------------------------------------

    // Wettbewerb 4711 aus `d` in den Nachbau legen: Offizielle und Teilnehmer, ohne Ergebnisse.
    static void legeAb(WdsfAttrappe &api, const WdsfWettbewerbsdaten &d)
    {
        api.wettbewerbsstatus[d.wettbewerb.id] = QStringLiteral("InProgress");
        for (const WdsfOffizieller &o : d.offizielle)
            api.offizielle[o.id] = QJsonObject{{"id", o.id}, {"name", o.name}, {"task", o.aufgabe}, {"letter", o.kennung}, {"min", o.min},
                                               {"competitionId", d.wettbewerb.id}};
        for (const WdsfTeilnehmer &p : d.teilnehmer) {
            QJsonArray athleten;
            for (const WdsfAthlet &a : p.athleten)
                athleten << QJsonObject{{"name", a.vorname}, {"surname", a.nachname}, {"min", a.min}};
            QJsonObject o{{"id", p.id}, {"number", p.startnummer}, {"status", p.status}, {"competitionId", d.wettbewerb.id}, {"rank", "0"}, {"athletes", athleten}};
            if (p.art == WdsfTeilnehmerart::Team) {
                o["art"] = "team";
                o["team"] = p.name;
                o["name"] = p.name;
                o["teamId"] = p.id;
            } else {
                o["art"] = "couple";
                o["coupleId"] = p.paarId;
            }
            api.teilnehmer[p.id] = o;
        }
    }
    static Veranstaltung ausDaten(const WdsfWettbewerbsdaten &d, WdsfImportbericht *b = nullptr)
    {
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        return veranstaltungAusWdsf(alle, QStringLiteral("Probe"), b);
    }
    static WdsfUploadergebnis ladeHoch(WdsfClient &client, const WdsfUploadplan &plan)
    {
        WdsfHochlader h(client);
        WdsfUploadergebnis e;
        bool da = false;
        connect(&h, &WdsfHochlader::fertig, &h, [&](const WdsfUploadergebnis &x) {
            e = x;
            da = true;
        });
        h.starte(plan);
        [&] { QTRY_VERIFY_WITH_TIMEOUT(da, 10000); }();
        return e;
    }
    // Den Wettbewerb mit dem Lader des Programms aus dem Nachbau lesen und neu anlegen.
    static Veranstaltung liesZurueck(Aufbau &a, const WdsfWettbewerb &w, WdsfImportbericht *b)
    {
        WdsfVeranstaltungslader lader(a.client);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        WdsfUebernahme was;
        was.ergebnisse = true;
        lader.ladeDaten({}, {w}, was);
        if (!fertig.wait(10000))
            return {};
        return veranstaltungAusWdsf(fertig.first().first().value<WdsfVeranstaltungsdaten>(), QStringLiteral("Zurück"), b);
    }
    static const WdsfTeilnehmeraenderung *zu(const WdsfUploadplan &p, int id)
    {
        for (const WdsfTeilnehmeraenderung &a : p.teilnehmer)
            if (a.id == id)
                return &a;
        return nullptr;
    }

    void schreibenIstAbgeschaltet()
    {
        Aufbau a;
        QVERIFY(!a.client.schreibenErlaubt());
        WdsfTeilnehmeraenderung t;
        t.id = 501;
        t.wettbewerb = 4711;
        WdsfNeuerTeilnehmer neu;
        neu.wettbewerb = 4711;
        neu.paarId = QStringLiteral("rls-1");
        const auto alle = [&](WdsfFehler::Art erwartet) {
            QCOMPARE(hole<WdsfStatus>([&](auto r) { a.client.aendereTeilnehmer(t, r); }).fehler.art, erwartet);
            QCOMPARE(hole<int>([&](auto r) { a.client.sendeTeilnehmer(neu, r); }).fehler.art, erwartet);
            QCOMPARE(hole<int>([&](auto r) { a.client.meldeOffiziellen({4711, 10000001, "Adjudicator", "A"}, r); }).fehler.art, erwartet);
            QCOMPARE(hole<WdsfStatus>([&](auto r) { a.client.setzeWettbewerbStatus(4711, "Closed", r); }).fehler.art, erwartet);
        };
        alle(WdsfFehler::Art::SchreibenGesperrt);
        // Anderes Token oder andere Adresse: wieder aus.
        a.client.setzeSchreibenErlaubt(true);
        a.client.setzeToken(QString::fromLatin1(kToken));
        QVERIFY(!a.client.schreibenErlaubt());
        a.client.setzeSchreibenErlaubt(true);
        QVERIFY(a.client.setzeBasis(QUrl(a.api.basis())));
        QVERIFY(!a.client.schreibenErlaubt());
        alle(WdsfFehler::Art::SchreibenGesperrt);
        // Ein Auftrag, der noch wartet, wenn die Erlaubnis endet, geht nicht mehr hinaus.
        a.client.setzeSchreibenErlaubt(true);
        a.client.setzeAbstaende(0, 0, 0, 600000, 5000);
        bool abruf = false;
        a.client.wettbewerb(1000, [&](const auto &) { abruf = true; });
        QTRY_VERIFY(abruf); // belegt die Leitung nicht mehr
        a.client.gruppe(5, [](const auto &) {});
        const auto wartet = hole<WdsfStatus>([&](auto r) {
            a.client.gruppen({}, {}, {}, [](const auto &) {}); // läuft, die Änderung stellt sich dahinter an
            a.client.aendereTeilnehmer(t, r);
            a.client.setzeSchreibenErlaubt(false);
        });
        QCOMPARE(wartet.fehler.art, WdsfFehler::Art::SchreibenGesperrt);
        QTest::qWait(50);
        QVERIFY(a.api.geschrieben.isEmpty());
        // Ohne Token auch mit Erlaubnis nichts, ebenso mit unvollständigen Angaben.
        a.client.setzeToken({});
        a.client.setzeSchreibenErlaubt(true);
        alle(WdsfFehler::Art::KeinToken);
        a.client.setzeToken(QString::fromLatin1(kToken));
        a.client.setzeSchreibenErlaubt(true);
        t.id = 0;
        QCOMPARE(hole<WdsfStatus>([&](auto r) { a.client.aendereTeilnehmer(t, r); }).fehler.art, WdsfFehler::Art::Eingabe);
        QVERIFY(a.api.geschrieben.isEmpty());
    }

    void schreibendeAufrufe()
    {
        Aufbau a;
        a.api.wettbewerbsstatus[4711] = QStringLiteral("Registering");
        a.client.setzeSchreibenErlaubt(true);
        const auto wr = hole<int>([&](auto r) { a.client.meldeOffiziellen({4711, 10000001, "Adjudicator", "A"}, r); });
        QVERIFY2(wr.ok(), qPrintable(wr.fehler.text));
        QCOMPARE(wr.wert, 7000);
        WdsfNeuerTeilnehmer neu;
        neu.wettbewerb = 4711;
        neu.paarId = QStringLiteral("rls-1");
        neu.startnummer = 21;
        neu.status = QStringLiteral("Present");
        const auto p = hole<int>([&](auto r) { a.client.sendeTeilnehmer(neu, r); });
        QVERIFY2(p.ok(), qPrintable(p.fehler.text));
        QCOMPARE(p.wert, 5000);
        const auto s = hole<WdsfStatus>([&](auto r) { a.client.setzeWettbewerbStatus(4711, "InProgress", r); });
        QVERIFY(s.ok());
        QCOMPARE(s.wert.nummer, 3);
        QCOMPARE(a.api.wettbewerbsstatus.value(4711), QStringLiteral("InProgress"));

        QCOMPARE(a.api.geschrieben.size(), 3);
        QCOMPARE(a.api.geschrieben[0].typ, QByteArray("application/vnd.worlddancesport.official+json"));
        QCOMPARE(a.api.geschrieben[0].inhalt, (QJsonObject{{"competitionId", 4711}, {"min", 10000001}, {"task", "Adjudicator"}, {"letter", "A"}}));
        QCOMPARE(a.api.geschrieben[1].typ, QByteArray("application/vnd.worlddancesport.participant.couple+json"));
        QCOMPARE(a.api.geschrieben[1].inhalt,
                 (QJsonObject{{"competitionId", 4711}, {"coupleId", "rls-1"}, {"number", 21}, {"status", "Present"}}));
        QCOMPARE(a.api.geschrieben[2].zeile, QStringLiteral("PUT /competition/4711"));
        QCOMPARE(a.api.geschrieben[2].typ, QByteArray("application/vnd.worlddancesport.competition+json"));
        QCOMPARE(a.api.geschrieben[2].inhalt, (QJsonObject{{"status", "InProgress"}}));
        QCOMPARE(a.api.ohneAccept, 0);

        // Nur Belegtes geht mit; Sonderzeichen bleiben gültiges JSON.
        WdsfTeilnehmeraenderung t;
        t.id = 5000;
        t.wettbewerb = 4711;
        QCOMPARE(schreibeWdsfTeilnehmer(t), QByteArray("{\"competitionId\":4711}"));
        t.platz = 0;
        t.status = QStringLiteral("a\"b\\");
        const QJsonObject o = QJsonDocument::fromJson(schreibeWdsfTeilnehmer(t)).object();
        QCOMPARE(o["rank"], QJsonValue("0")); // Text, nicht Zahl
        QCOMPARE(o["status"].toString(), t.status);
        QVERIFY(!o.contains("rounds") && !o.contains("number"));
    }

    void schreibenAbgelehnt()
    {
        Aufbau a;
        legeAb(a.api, ergebnisdaten(2, 3));
        a.client.setzeSchreibenErlaubt(true);
        WdsfTeilnehmeraenderung t;
        t.id = 200;
        t.wettbewerb = 4711;
        const auto sende = [&] { return hole<WdsfStatus>([&](auto r) { a.client.aendereTeilnehmer(t, r); }).fehler; };
        // Fachlich abgelehnt: 409 mit der Nummer der WDSF.
        t.startnummer = 12;
        WdsfFehler f = sende();
        QCOMPARE(f.art, WdsfFehler::Art::Abgewiesen);
        QCOMPARE(f.http, 409);
        QCOMPARE(f.nummer, 1014);
        QVERIFY(f.text.contains(QStringLiteral("already used")));
        t.startnummer = 0;
        t.status = QStringLiteral("Da");
        QCOMPARE(sende().nummer, 1020);
        t.status.clear();
        t.wettbewerb = 4712; // Teilnehmer eines anderen Wettbewerbs
        QCOMPARE(sende().nummer, 1003);
        t.wettbewerb = 4711;
        const auto status = [&](const char *s) {
            return hole<WdsfStatus>([&](auto r) { a.client.setzeWettbewerbStatus(4711, QLatin1String(s), r); }).fehler.nummer;
        };
        QCOMPARE(status("Fertig"), 3004);
        QCOMPARE(status("Closed"), 3012); // noch niemand platziert
        // Keine Rechte zum Schreiben, falsches Token, Serverfehler, Weiterleitung
        a.api.nurLesen = true;
        f = sende();
        QCOMPARE(f.art, WdsfFehler::Art::Verboten);
        QCOMPARE(f.nummer, 101);
        QVERIFY(f.text.contains(QStringLiteral("Änderung")));
        a.api.nurLesen = false;
        a.api.antworteMit = 500;
        QCOMPARE(sende().art, WdsfFehler::Art::Server);
        a.api.antworteMit = 0;
        a.api.leiteWeiter = true;
        QCOMPARE(sende().art, WdsfFehler::Art::Antwort);
        QCOMPARE(a.api.fremd, 0);
        a.api.leiteWeiter = false;
        // 429: gewartet und wiederholt, dann angenommen
        a.api.antworte429 = 1;
        const auto vorher = a.api.geschrieben.size();
        QVERIFY(!sende());
        QCOMPARE(a.api.geschrieben.size(), vorher + 2);
        a.client.setzeToken(QStringLiteral("falsch"));
        a.client.setzeSchreibenErlaubt(true);
        QCOMPARE(sende().art, WdsfFehler::Art::Token);
        // Nicht erreichbar: Der Satz sagt, dass der Ausgang offen ist.
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://localhost:9/api/2"))));
        a.client.setzeSchreibenErlaubt(true);
        f = sende();
        QCOMPARE(f.art, WdsfFehler::Art::Netz);
        QVERIFY(f.text.contains(QStringLiteral("nicht sicher")));
    }

    void zuordnungBeiDerUebernahme()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(3, 5);
        WdsfOffizieller chair;
        chair.id = 99;
        chair.name = QStringLiteral("Carla Chair");
        chair.aufgabe = QStringLiteral("Chairperson");
        chair.min = 10000099;
        d.offizielle << chair;
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.wdsfZuordnung.wettbewerb, 4711);
        QCOMPARE(t.wdsfZuordnung.offizielle.size(), size_t(6));
        QCOMPARE(t.wdsfZuordnung.offizielle[0], (WdsfOffizielleneintrag{99, 0, t.rollen.chairmanId}));
        QCOMPARE(t.wdsfZuordnung.offizielle[1], (WdsfOffizielleneintrag{100, t.wertungsrichterIds[0], 0}));
        QCOMPARE(findeMeldung(t, 12)->wdsfTeilnehmer, 201);
        // Wer bei der WDSF nicht mehr steht, verliert die Kennung; ohne Startliste bleibt alles.
        d.teilnehmer.removeLast();
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, t, d, {true, false}, b);
        QCOMPARE(findeMeldung(t, 13)->wdsfTeilnehmer, 202);
        uebernimmWdsfWettbewerb(v, t, d, {}, b);
        QCOMPARE(findeMeldung(t, 13)->wdsfTeilnehmer, 0);
        QCOMPARE(findeMeldung(t, 11)->wdsfTeilnehmer, 200);
        // Ein anderer Wettbewerb: alte Kennungen gelten nicht mehr.
        WdsfWettbewerbsdaten anderer;
        anderer.wettbewerb.id = 4712;
        uebernimmWdsfWettbewerb(v, t, anderer, {}, b);
        QCOMPARE(t.wdsfZuordnung, (WdsfZuordnung{4712, {}}));
        QCOMPARE(findeMeldung(t, 11)->wdsfTeilnehmer, 0);
        // Die Kopie eines Turniers darf nicht auf dieselben Teilnehmer schreiben.
        const int kopie = dupliziereTurnier(v, 0, true);
        QCOMPARE(v.turniere[static_cast<size_t>(kopie)].wdsfZuordnung.wettbewerb, 0);
    }

private:
    // Wertungsgericht A bis C (MIN 10000001 bis 10000003), Chairperson, Protokoll, DJ (MIN 10000011 bis 10000013).
    static Veranstaltung mitOffiziellen()
    {
        Veranstaltung v;
        for (int i = 1; i <= 3; ++i) {
            Wertungsrichter w;
            w.id = i;
            w.kennung = std::string(1, char('A' + i - 1));
            w.name = "Richter " + w.kennung;
            w.wdsfId = std::to_string(10000000 + i);
            v.wertungsrichter.push_back(w);
            Funktionaer f;
            f.id = i;
            f.name = "Funktion " + std::to_string(i);
            f.wdsfId = std::to_string(10000010 + i);
            v.funktionaere.push_back(f);
        }
        Turnier t;
        t.id = 1;
        t.turnierform = "WDSF Open";
        t.wdsfNummer = "4711";
        t.datum = "2027-03-13";
        t.wertungsrichterIds = {1, 2, 3};
        t.rollen.chairmanId = 1;
        t.rollen.protokollIds = {2};
        t.rollen.musikIds = {3};
        v.turniere.push_back(t);
        return v;
    }

    static WdsfOffiziellenergebnis meldeAlle(WdsfClient &client, const WdsfOffiziellenplan &plan)
    {
        WdsfOffiziellenmelder m(client);
        WdsfOffiziellenergebnis e;
        bool da = false;
        QObject::connect(&m, &WdsfOffiziellenmelder::fertig, &m, [&](const WdsfOffiziellenergebnis &x) {
            e = x;
            da = true;
        });
        m.starte(plan);
        [&] { QTRY_VERIFY_WITH_TIMEOUT(da, 10000); }();
        return e;
    }

private slots:
    // R2-WS-2: Bricht beim Melden eines Offiziellen die Verbindung ab, geht die Meldung kein zweites Mal hinaus.
    void offizielleNurEinmalGemeldet_data()
    {
        QTest::addColumn<bool>("verbindungSchonOffen");
        QTest::newRow("neu") << false;
        QTest::newRow("wiederverwendet") << true;
    }
    void offizielleNurEinmalGemeldet()
    {
        QFETCH(bool, verbindungSchonOffen);
        Abbrecher server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        Aufbau a;
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()))));
        a.client.setzeSchreibenErlaubt(true);
        if (verbindungSchonOffen)
            (void)hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielleGanz(4711, r); });
        const auto e = hole<int>([&](auto r) { a.client.meldeOffiziellen({4711, 10000001, "Adjudicator", "A"}, r); });
        QVERIFY(!e.ok());
        QTest::qWait(300);
        QCOMPARE(server.meldungen, 1);
        QCOMPARE(e.fehler.art, WdsfFehler::Art::Netz);
        QVERIFY2(e.fehler.text.contains(QStringLiteral("angekommen")), qPrintable(e.fehler.text));
    }

    void offizielleHochladen()
    {
        Aufbau a;
        a.api.erfundeneOffizielle = false;
        Veranstaltung v = mitOffiziellen();
        Turnier &t = v.turniere[0];
        WdsfWettbewerb w;
        w.id = 4711;
        w.status = QStringLiteral("Registering");
        const QDate heute(2027, 3, 13);
        const auto liste = [&] { return hole<QList<WdsfOffizieller>>([&](auto r) { a.client.offizielleGanz(4711, r); }).wert; };

        WdsfOffiziellenplan plan = planeWdsfOffizielle(v, t, w, liste(), heute);
        QVERIFY(plan.moeglich());
        QCOMPARE(plan.schritte.size(), 6);
        QVERIFY2(plan.hinweise.isEmpty() && plan.nichtGesendet.isEmpty(), qPrintable((plan.hinweise + plan.nichtGesendet).join('\n')));
        // Schalter aus: nichts geht hinaus.
        WdsfOffiziellenergebnis e = meldeAlle(a.client, plan);
        QVERIFY(e.gesendet == 0 && e.offen == 6 && !e.abbruch.isEmpty() && a.api.geschrieben.isEmpty());

        a.client.setzeSchreibenErlaubt(true);
        e = meldeAlle(a.client, plan);
        QVERIFY2(e.ganz() && e.abbruch.isEmpty(), qPrintable(e.fehler.join('\n') + e.abbruch));
        QCOMPARE(a.api.geschrieben.size(), 6);
        QCOMPARE(a.api.geschrieben[1].inhalt, (QJsonObject{{"competitionId", 4711}, {"min", 10000002}, {"task", "Adjudicator"}, {"letter", "B"}}));
        QCOMPARE(a.api.geschrieben[3].inhalt, (QJsonObject{{"competitionId", 4711}, {"min", 10000011}, {"task", "Chairperson"}}));
        QCOMPARE(a.api.geschrieben[4].inhalt["task"], QJsonValue("Scrutiny"));
        QCOMPARE(a.api.geschrieben[5].inhalt["task"], QJsonValue("DJ"));
        uebernimmWdsfKennungen(t, 4711, e.kennungen);
        QCOMPARE(t.wdsfZuordnung.wettbewerb, 4711);
        QCOMPARE(t.wdsfZuordnung.offizielle[1], (WdsfOffizielleneintrag{7001, 2, 0}));
        QCOMPARE(t.wdsfZuordnung.offizielle[3], (WdsfOffizielleneintrag{7003, 0, 1}));

        // Ein zweiter Lauf findet alle wieder und meldet niemanden doppelt.
        plan = planeWdsfOffizielle(v, t, w, liste(), heute);
        QVERIFY(!plan.moeglich() && plan.schritte.isEmpty());
        QCOMPARE(plan.vorhanden.size(), 6);
        QVERIFY(plan.kennungen == e.kennungen);

        // Zurück: Das Herunterladen verteilt sie auf dieselben Rollen, auch beim zweiten Mal.
        WdsfWettbewerbsdaten d;
        d.wettbewerb.id = 4711;
        d.offizielle = liste();
        Veranstaltung z;
        Turnier leer;
        leer.id = 1;
        z.turniere.push_back(leer);
        for (int i = 0; i < 2; ++i) {
            WdsfImportbericht b;
            uebernimmWdsfWettbewerb(z, z.turniere[0], d, {true, false}, b);
            const Rollen &r = z.turniere[0].rollen;
            QCOMPARE(z.turniere[0].wertungsrichterIds.size(), size_t(3));
            QVERIFY(r.chairmanId > 0 && r.protokollIds.size() == 1 && r.musikIds.size() == 1);
        }
    }

    void offiziellePlan()
    {
        Veranstaltung v = mitOffiziellen();
        Turnier &t = v.turniere[0];
        WdsfWettbewerb w;
        w.id = 4711;
        const QDate heute(2027, 3, 13);
        const auto bei = [](int id, const char *aufgabe, const char *kennung, int min) {
            WdsfOffizieller o;
            o.id = id;
            o.aufgabe = QLatin1String(aufgabe);
            o.kennung = QLatin1String(kennung);
            o.min = min;
            o.name = QStringLiteral("Dort %1").arg(id);
            return o;
        };
        // A steht dort mit anderem Buchstaben, die Chairperson unter dem alten Namen der Aufgabe, C ist an jemand anderen vergeben.
        WdsfOffiziellenplan p = planeWdsfOffizielle(v, t, w, {bei(1, "Adjudicator", "X", 10000001), bei(2, "Chairman", "", 10000011), bei(3, "Adjudicator", "C", 555)}, heute);
        QVERIFY(p.kennungen == (std::vector<WdsfOffizielleneintrag>{{1, 1, 0}, {2, 0, 1}}));
        QCOMPARE(p.schritte.size(), 3); // B, Protokoll, DJ
        QCOMPARE(p.nichtGesendet.size(), 1);
        QVERIFY(p.nichtGesendet[0].contains(QStringLiteral("Dort 3")));
        QCOMPARE(p.hinweise.size(), 2);
        QVERIFY(p.hinweise[0].contains(QStringLiteral("„X“")) && p.hinweise[1].contains(QStringLiteral("C Dort 3")));

        // Ohne MIN wird niemand gemeldet; die Kennung vom letzten Abruf erkennt ihn trotzdem.
        v.wertungsrichter[1].wdsfId.clear();
        p = planeWdsfOffizielle(v, t, w, {bei(5, "Adjudicator", "B", 0)}, heute);
        QVERIFY(p.nichtGesendet.size() == 1 && p.nichtGesendet[0].contains(QStringLiteral("MIN")));
        t.wdsfZuordnung = {4711, {{5, 2, 0}}};
        p = planeWdsfOffizielle(v, t, w, {bei(5, "Adjudicator", "B", 0)}, heute);
        QVERIFY(p.nichtGesendet.isEmpty() && p.kennungen.size() == 1);
        t.wdsfZuordnung.wettbewerb = 4712; // Kennung eines anderen Wettbewerbs zählt nicht
        QCOMPARE(planeWdsfOffizielle(v, t, w, {bei(5, "Adjudicator", "B", 0)}, heute).nichtGesendet.size(), 1);

        // Doppelter und fehlender Buchstabe
        v = mitOffiziellen();
        v.wertungsrichter[1].kennung = "a";
        v.wertungsrichter[2].kennung.clear();
        QCOMPARE(planeWdsfOffizielle(v, v.turniere[0], w, {}, heute).nichtGesendet.size(), 2);

        // Ein Ersatz aus einer Runde gehört dazu.
        v = mitOffiziellen();
        v.turniere[0].wertungsrichterIds = {1, 2};
        Runde r;
        r.wertungsrichterIds = {1, 3};
        v.turniere[0].runden.push_back(r);
        QCOMPARE(planeWdsfOffizielle(v, v.turniere[0], w, {}, heute).schritte.size(), 6);

        // Geheime Nominierung: Hinweis nur bei leerer Liste und früher als einen Tag vorher.
        v = mitOffiziellen();
        QVERIFY(planeWdsfOffizielle(v, v.turniere[0], w, {}, heute.addDays(-1)).hinweise.isEmpty());
        QCOMPARE(planeWdsfOffizielle(v, v.turniere[0], w, {}, heute.addDays(-2)).hinweise.size(), 1);

        // Abgeschlossen, abgesagt oder ohne Nummer: gesperrt.
        for (const char *s : {"Closed", "Canceled", "Cancelled"}) {
            w.status = QLatin1String(s);
            QVERIFY(!planeWdsfOffizielle(v, v.turniere[0], w, {}, heute).moeglich());
        }
        w.status.clear();
        v.turniere[0].wdsfNummer.clear();
        QCOMPARE(planeWdsfOffizielle(v, v.turniere[0], w, {}, heute).hindernisse.size(), 1);

        // Festhalten: neue zuerst, fremde Einträge bleiben, die eines anderen Wettbewerbs verfallen.
        Turnier k;
        k.wdsfZuordnung = {4711, {{1, 1, 0}, {9, 0, 4}}};
        uebernimmWdsfKennungen(k, 4711, {{7, 1, 0}});
        QVERIFY(k.wdsfZuordnung.offizielle == (std::vector<WdsfOffizielleneintrag>{{7, 1, 0}, {9, 0, 4}}));
        k.meldungen.push_back({});
        k.meldungen[0].wdsfTeilnehmer = 5;
        uebernimmWdsfKennungen(k, 4712, {{8, 1, 0}});
        QVERIFY(k.wdsfZuordnung == (WdsfZuordnung{4712, {{8, 1, 0}}}));
        QCOMPARE(k.meldungen[0].wdsfTeilnehmer, 0);
    }

    // Rückmeldung eines Anwenders (2026-12-31): Wer mit einer Testveranstaltung übt, darf bei der WDSF nichts ändern.
    void offizielleInTestveranstaltungGesperrt()
    {
        Veranstaltung v = mitOffiziellen();
        WdsfWettbewerb w;
        w.id = 4711;
        const QDate tag(2027, 3, 13);
        QVERIFY(planeWdsfOffizielle(v, v.turniere[0], w, {}, tag).moeglich());
        v.titel = "Test: Übung";
        const WdsfOffiziellenplan plan = planeWdsfOffizielle(v, v.turniere[0], w, {}, tag);
        QVERIFY(!plan.moeglich());
        QVERIFY(plan.hindernisse.join('\n').contains(QStringLiteral("Testveranstaltung")));
    }

    void offizielleAbgelehnt()
    {
        Aufbau a;
        const Veranstaltung v = mitOffiziellen();
        WdsfWettbewerb w;
        w.id = 4711;
        WdsfOffiziellenplan plan = planeWdsfOffizielle(v, v.turniere[0], w, {}, QDate(2027, 3, 13));
        plan.schritte[1].eintrag.aufgabe = QStringLiteral("Unfug"); // lehnt die WDSF ab, die anderen gehen durch
        a.client.setzeSchreibenErlaubt(true);
        WdsfOffiziellenergebnis e = meldeAlle(a.client, plan);
        QVERIFY(e.gesendet == 5 && e.fehler.size() == 1 && e.abbruch.isEmpty() && e.kennungen.size() == 5);
        // Ohne Schreibrecht ist nach der ersten Anfrage Schluss.
        a.api.nurLesen = true;
        a.api.geschrieben.clear();
        e = meldeAlle(a.client, plan);
        QVERIFY(e.gesendet == 0 && e.offen == 6 && !e.abbruch.isEmpty());
        QVERIFY(a.api.geschrieben.size() <= 1);
    }

    // Prüfrunde 2, WS-1: Startnummern, die bei der WDSF ein anderer trägt, fallen vor dem ersten Senden auf.
    void hochladenMitVergebenenNummern()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        const Veranstaltung v = ausDaten(d);
        const WdsfUploadplan plan = planeWdsfUpload(v, v.turniere[0]);
        QCOMPARE(plan.teilnehmer.size(), 9);
        a.client.setzeSchreibenErlaubt(true);
        const auto nummer = [&](int i) { return plan.teilnehmer.at(i).startnummer; };
        const auto dort = [&](int i, int nr) { a.api.teilnehmer[plan.teilnehmer.at(i).id]["number"] = nr; };

        // Zwei Nummern getauscht: nichts geht hinaus, beide sind genannt.
        dort(0, nummer(1));
        dort(1, nummer(0));
        WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QVERIFY2(a.api.geschrieben.isEmpty(), "vor der Prüfung der Nummern gesendet");
        QCOMPARE(e.gesendet, 0);
        QVERIFY(!e.ganz() && !e.abbruch.isEmpty());
        QCOMPARE(e.nummernkonflikte.size(), 2);
        QCOMPARE(e.nummernkonflikte[0].startnummer, nummer(0));
        QCOMPARE(e.nummernkonflikte[1].startnummer, nummer(1));
        QVERIFY2(e.nummernkonflikte[0].text.contains(QString::number(nummer(0))), qPrintable(e.nummernkonflikte[0].text));
        // Die anderen sieben gehen ohne die beiden hinaus.
        const WdsfUploadplan rest = ohneKonflikte(plan, e.nummernkonflikte);
        QVERIFY(rest.teilnehmer.size() == 7 && rest.schritte.size() == 7);
        e = ladeHoch(a.client, rest);
        QVERIFY2(e.ganz() && e.gesendet == 7, qPrintable(e.fehler.join('\n') + e.abbruch));
        QCOMPARE(a.api.geschrieben.size(), 7);

        // Alle um eins verschoben: Nur die Reihenfolge zählt, ein Lauf genügt, keine Zwischennummern.
        a.api.geschrieben.clear();
        for (int i = 0; i < 9; ++i)
            dort(i, nummer(i) + 1);
        QVERIFY(ladeHoch(a.client, plan).ganz());
        for (int i = 0; i < 9; ++i)
            dort(i, nummer(i) - 1);
        a.api.geschrieben.clear();
        e = ladeHoch(a.client, plan);
        QVERIFY2(e.ganz() && e.gesendet == 9, qPrintable(e.fehler.join('\n') + e.abbruch));
        QCOMPARE(a.api.geschrieben.size(), 9);
        for (const auto &g : std::as_const(a.api.geschrieben))
            QVERIFY(std::ranges::any_of(plan.teilnehmer, [&](const auto &x) { return g.inhalt["number"].toInt() == x.startnummer; }));

        // Ein Teilnehmer, den der Plan nicht kennt, hält die Nummer.
        a.api.geschrieben.clear();
        dort(2, 900);
        QJsonObject fremd = a.api.teilnehmer.first();
        fremd["id"] = 999;
        fremd["number"] = nummer(2);
        a.api.teilnehmer[999] = fremd;
        e = ladeHoch(a.client, plan);
        QVERIFY(e.nummernkonflikte.size() == 1 && e.nummernkonflikte[0].startnummer == nummer(2) && a.api.geschrieben.isEmpty());
    }

    // R2-WS-5: Ein Serverfehler bei einem Teilnehmer hält die folgenden nicht auf und nennt den betroffenen.
    void hochladenServerfehlerBeiEinem()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        const Veranstaltung v = ausDaten(d);
        const WdsfUploadplan plan = planeWdsfUpload(v, v.turniere[0]);
        a.client.setzeSchreibenErlaubt(true);
        a.api.serverfehlerBei = {plan.teilnehmer.at(2).id};
        WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 8);
        QCOMPARE(e.offen, 0);
        QCOMPARE(e.fehler.size(), 1);
        QVERIFY2(e.fehler.at(0).startsWith(plan.schritte.at(2)), qPrintable(e.fehler.at(0)));
        // Antwortet der Server gar nicht mehr, ist nach drei Fehlern Schluss.
        for (const auto &t : plan.teilnehmer)
            a.api.serverfehlerBei.insert(t.id);
        e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 0);
        QCOMPARE(e.offen, 6);
        QVERIFY2(e.abbruch.contains(plan.schritte.at(2)), qPrintable(e.abbruch));
    }

    // R2-WS-4: Zurückgezogen oder disqualifiziert nach dem Melden steht beim erneuten Laden im Bericht.
    void gemeldetesPaarZurueckgezogen_data()
    {
        QTest::addColumn<QString>("status");
        QTest::newRow("zurueckgezogen") << "Withdrawn";
        QTest::newRow("disqualifiziert") << "Disqualified";
    }
    void gemeldetesPaarZurueckgezogen()
    {
        QFETCH(QString, status);
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Veranstaltung v = ausDaten(d);
        d.teilnehmer[3].status = status;
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, v.turniere[0], d, {}, b);
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(status == QLatin1String("Withdrawn") ? QStringLiteral("zurückgezogen") : QStringLiteral("disqualifiziert"))
                     && text.contains(d.teilnehmer[3].name),
                 qPrintable(text));
    }

    // G-V14: Wer bei der WDSF disqualifiziert ist und dort in keiner Endrunde mehr steht, ist keine eigene Eingabe.
    void disqualifikationDerWdsfIstKeineEigeneEingabe()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten ganz = ergebnisdaten(9, 7);
        kreuzrunde(ganz, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(ganz, {3, 0, 1, 2, 4, 5});
        Veranstaltung v = ausDaten(ganz);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.at(1).startnummern.size(), size_t(6));
        WdsfWettbewerbsdaten dq = ganz;
        dq.teilnehmer[5].status = QStringLiteral("Disqualified");
        dq.teilnehmer[5].runden.resize(1);
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = false;
        WdsfImportbericht b;
        uebernimmWdsf(v, t, dq, was, b, {}, "2027-03-06T20:00:00");
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(!text.contains(QStringLiteral("nur hier gestartet")), qPrintable(text));
        QCOMPARE(t.runden.at(1).startnummern.size(), size_t(5));
    }

    // R2-WR-1: Teacher-and-Student und Pro-Am verrät nur der Name; der Bericht sagt es.
    void teacherStudentUndProAm_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("tas") << "WDSF Open Adult Latin Teacher and Student";
        QTest::newRow("proam") << "WDSF Pro-Am Adult Latin";
    }
    void teacherStudentUndProAm()
    {
        QFETCH(QString, name);
        meldeRegelwerkAn();
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {ergebnisdaten(9, 7)};
        alle.wettbewerbe[0].wettbewerb.name = name;
        WdsfImportbericht b;
        veranstaltungAusWdsf(alle, QStringLiteral("Probe"), &b);
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("Paarturnier")), qPrintable(text));
    }

    // R3-WR-3: Die ESV führt ein Einzel, die WDSF nennt unter der Nummer ein Solo oder ShowDance.
    void soloOderShowDanceStattEinzel_data()
    {
        QTest::addColumn<QString>("disziplin");
        QTest::newRow("show") << "SHOW DANCE LATIN";
        QTest::newRow("solo") << "SOLO LATIN";
    }
    void soloOderShowDanceStattEinzel()
    {
        QFETCH(QString, disziplin);
        meldeRegelwerkAn();
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.ausEsv = true;
        t.startgruppe = "Hgr.";
        t.turnierart = "Latein";
        t.wettbewerbsart = "Einzel";
        v.turniere.push_back(t);
        WdsfWettbewerbsdaten d;
        d.wettbewerb.id = 65000;
        d.wettbewerb.disziplin = disziplin;
        d.wettbewerb.name = disziplin;
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, v.turniere[0], d, {}, b);
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(text.contains(QStringLiteral("WDSF-Nummer prüfen")), qPrintable(text));
    }

    // KG-2: Beim Partner einer Kombination stehen die Meldungen im führenden Turnier; der Abgleich gilt je Turnier.
    void kombiniertesTurnierAktualisieren()
    {
        const auto paar = [](int id, int nr, const QString &kennung, const QString &name) {
            WdsfTeilnehmer t;
            t.id = id;
            t.startnummer = nr;
            t.paarId = kennung;
            t.land = QStringLiteral("Germany");
            t.name = name;
            t.athleten = {WdsfAthlet{id * 10, name, QStringLiteral("Probe"), {}, 0, {}},
                          WdsfAthlet{id * 10 + 1, name, QStringLiteral("Beispiel"), {}, 0, {}}};
            return t;
        };
        Veranstaltung v;
        for (int i = 1; i <= 2; ++i) {
            Turnier t;
            t.id = i;
            t.startgruppe = i == 1 ? "Adult" : "Youth";
            t.turnierart = "Latein";
            t.turnierform = "WDSF Open";
            v.turniere.push_back(t);
        }
        WdsfWettbewerbsdaten eins, zwei;
        eins.wettbewerb.id = 100;
        eins.teilnehmer = {paar(1, 11, QStringLiteral("a"), QStringLiteral("Anna"))};
        zwei.wettbewerb.id = 200;
        zwei.teilnehmer = {paar(2, 12, QStringLiteral("b"), QStringLiteral("Berta"))};
        WdsfImportbericht b;
        uebernimmWdsfWettbewerb(v, v.turniere[0], eins, {}, b);
        uebernimmWdsfWettbewerb(v, v.turniere[1], zwei, {}, b);
        // Kombinieren: die Meldung des Partners wandert ins führende Turnier.
        Meldung m = v.turniere[1].meldungen.at(0);
        m.ursprungTurnierId = 2;
        v.turniere[1].meldungen.clear();
        v.turniere[0].meldungen.push_back(m);
        v.turniere[0].kombination.mitTurnierIds = {2};

        uebernimmWdsfWettbewerb(v, v.turniere[0], eins, {}, b);
        QCOMPARE(meldungVon(v.turniere[0], m.starterId)->wdsfTeilnehmer, 2);
        zwei.teilnehmer[0].startnummer = 22;
        zwei.teilnehmer[0].id = 5;
        b = {};
        uebernimmWdsfWettbewerb(v, v.turniere[1], zwei, {}, b);
        const Meldung *neu = meldungVon(v.turniere[0], m.starterId);
        QCOMPARE(neu->startnummer, 22);
        QCOMPARE(neu->wdsfTeilnehmer, 5);
        QVERIFY2(!b.hinweise.join(u'\n').contains(QStringLiteral("nicht gemeldet")), qPrintable(b.hinweise.join(u'\n')));
    }

    // R2-WS-3: Nach abgebrochenem Hochladen oder einer Korrektur erinnert die Abschlussliste.
    void uploadErinnerungNachKorrektur()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        const auto erinnert = [&] {
            const auto l = offenePunkteImTurnier(v, t, {});
            return std::ranges::any_of(l, [](const std::string &p) { return p.find("zur WDSF hochgeladen") != std::string::npos; });
        };
        QVERIFY(!erinnert()); // nie hochgeladen: nichts zu erinnern
        merkeWdsfUpload(t, false);
        QVERIFY(erinnert());
        merkeWdsfUpload(t, true);
        QVERIFY(!erinnert());
        t.runden[1].wertungen[0][0][0] += 1;
        QVERIFY(erinnert());
        t.ablauf.esvAngenommen = true;
        t.meldungen.front().abmeldungAusEsv = true;
        const std::string abdruck = ergebnisAbdruck(t);
        t.ablauf.wdsfHochgeladen = abdruck;
        QCOMPARE(ergebnisAbdruck(t), abdruck);
        const Turnier &kopie = v.turniere[static_cast<std::size_t>(dupliziereTurnier(v, 0, true))];
        QVERIFY(!kopie.ablauf.esvAngenommen && kopie.ablauf.wdsfHochgeladen.empty() && !kopie.meldungen.front().abmeldungAusEsv);
    }

    // R4-WS-1, R4-TQ-2: Jede Korrektur, nach der die Meldung an die WDSF anders ausfiele, bringt die Erinnerung. Maßstab ist
    // die Meldung selbst: Sie muss sich in jedem dieser Fälle wirklich ändern.
    void uploadErinnerungFolgtDerMeldung()
    {
        meldeRegelwerkAn();
        const auto gesendet = [](const Veranstaltung &v) {
            const WdsfUploadplan p = planeWdsfUpload(v, v.turniere[0]);
            QByteArray b = p.hindernisse.join(u'\n').toUtf8();
            for (const WdsfTeilnehmeraenderung &a : p.teilnehmer)
                b += QByteArray::number(a.id) + schreibeWdsfTeilnehmer(a) + '\n';
            return b;
        };
        const auto pruefe = [&](const char *was, const Veranstaltung &v, bool anders, const std::function<void(Turnier &)> &korrektur) {
            Veranstaltung w = v;
            merkeWdsfUpload(w.turniere[0], true);
            const QByteArray vorher = gesendet(w);
            QVERIFY2(planeWdsfUpload(w, w.turniere[0]).moeglich(), was);
            korrektur(w.turniere[0]);
            QVERIFY2((gesendet(w) != vorher) == anders, was);
            const auto l = offenePunkteImTurnier(w, w.turniere[0], {});
            QVERIFY2(std::ranges::any_of(l, [](const std::string &p) { return p.find("zur WDSF hochgeladen") != std::string::npos; }) == anders, was);
        };

        // Kreuze und Plätze
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        Veranstaltung v = ausDaten(d);
        const int letzter = v.turniere[0].runden[0].startnummern.back(), erster = v.turniere[0].runden[1].startnummern.front();
        pruefe("Disqualifikation", v, true, [&](Turnier &t) { t.runden[1].ausfaelle.push_back({erster, 0, Ausfallart::Disqualifikation, false, "erfunden"}); });
        pruefe("Rückzug", v, true, [&](Turnier &t) { t.runden[1].ausfaelle.push_back({erster, 2, Ausfallart::Aufgabe, true, "erfunden"}); });
        pruefe("anderer Wertungsrichter", v, true, [&](Turnier &t) {
            t.runden[0].wertungsrichterIds = effektiveWertungsrichter(t, t.runden[0]);
            std::swap(t.runden[0].wertungsrichterIds.front(), t.runden[0].wertungsrichterIds.back());
        });
        pruefe("andere Kennung bei der WDSF", v, true, [&](Turnier &t) { t.meldungen.front().wdsfTeilnehmer = 999; });
        pruefe("andere Kennung eines Wertungsrichters", v, true, [&](Turnier &t) { t.wdsfZuordnung.offizielle.front().id = 999; });
        // Nicht angetreten: erst unentschuldigt, dann berichtigt
        Veranstaltung ohne = v;
        for (auto &tanz : ohne.turniere[0].runden[0].wertungen)
            std::ranges::fill(tanz.back(), 0);
        ohne.turniere[0].runden[0].ausfaelle.push_back({letzter, 0, Ausfallart::NichtAngetreten, false, "erfunden"});
        pruefe("Ausfall entschuldigt", ohne, true, [](Turnier &t) { t.runden[0].ausfaelle.front().entschuldigt = true; });
        // Gemeldet, aber nicht da
        Veranstaltung fehlt = v;
        Meldung m;
        m.starterId = naechsteId(fehlt.starter);
        m.startnummer = 77;
        m.wdsfTeilnehmer = 777;
        m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
        Starter s = fehlt.starter.front();
        s.id = m.starterId;
        fehlt.starter.push_back(s);
        fehlt.turniere[0].meldungen.push_back(m);
        pruefe("Anwesenheit", fehlt, true, [](Turnier &t) { t.meldungen.back().anwesenheit = Anwesenheit::FehltEntschuldigt; });
        // Was die Meldung nicht berührt, erinnert auch nicht.
        pruefe("Vermerke der ESV", fehlt, false, [](Turnier &t) {
            t.ablauf.esvAngenommen = true;
            t.meldungen.back().abmeldungAusEsv = true;
            t.meldungen.front().anwesenheit = Anwesenheit::Anwesend;
            t.ablauf.vorkommnisse = "erfunden";
        });

        // Absolute Wertung 3.0
        WdsfWettbewerbsdaten f = ergebnisdaten(6, 10, QStringLiteral("FORMATION LATIN"));
        for (int i = 0; i < 6; ++i) {
            WdsfTanz tanz;
            tanz.name = QStringLiteral("FORMATION LATIN");
            for (int k = 0; k < 10; ++k) {
                WdsfWertung w;
                w.art = QStringLiteral("onScale3");
                w.wertungsrichter = 100 + k;
                w.komponenten = k % 2 ? QMap<QString, double>{{"ps", 9 - 0.5 * i}, {"cp", 8.75 - 0.5 * i}} : QMap<QString, double>{{"tq", 9 - 0.5 * i}, {"mm", 8.75 - 0.5 * i}};
                tanz.wertungen << w;
            }
            WdsfRunde r;
            r.name = QStringLiteral("F");
            r.maxAbweichung = 1.2;
            r.taenze << tanz;
            f.teilnehmer[i].runden << r;
        }
        const Veranstaltung ajs = ausDaten(f);
        QVERIFY(istAjsRunde(ajs.turniere[0].runden[0]));
        pruefe("Toleranz", ajs, true, [](Turnier &t) { t.runden[0].ajs.toleranz = 80; });
        pruefe("Wertungsrichter ausgefallen", ajs, true, [](Turnier &t) { setzeAjsAusgefallen(t.runden[0].ajs, t.wertungsrichterIds.back(), true); });
        // Abzüge gehen mit der Kennung der Chairperson hinaus; ohne Abzug ändert ihr Wechsel nichts an der Meldung.
        Veranstaltung chair = ajs;
        {
            Turnier &t = chair.turniere[0];
            t.rollen.chairmanId = 1;
            WdsfOffizielleneintrag e;
            e.id = 501;
            e.funktionaerId = 1;
            t.wdsfZuordnung.offizielle.push_back(e);
            e.id = 502;
            e.funktionaerId = 2;
            t.wdsfZuordnung.offizielle.push_back(e);
        }
        const auto andere = [](Turnier &t) { t.rollen.chairmanId = 2; };
        pruefe("andere Chairperson ohne Abzug", chair, false, andere);
        {
            Turnier &t = chair.turniere[0];
            AjsAbzug a;
            a.startnummer = t.runden[0].startnummern.front();
            a.tausendstel = 500;
            t.runden[0].ajs.abzuege.push_back(a);
        }
        pruefe("andere Chairperson mit Abzug", chair, true, andere);
        pruefe("Gruppen getauscht", ajs, true, [](Turnier &t) { std::swap(t.runden[0].ajs.gruppen[0], t.runden[0].ajs.gruppen[1]); });
    }

    // R4-WS-2: Nach Runde 1 fällt ein Wertungsrichter ohne Ersatz aus. In Runde 2 (AJS 24) gehen für ihn Nullen hinaus;
    // „WDSF aktualisieren“ setzte ihn deshalb wieder in das Wertungsgericht, und im Finale fehlten seine Wertungen.
    void ausgefallenerKommtNichtZurueck_data()
    {
        QTest::addColumn<bool>("korrektur");
        QTest::newRow("eigener Stand") << false;
        QTest::newRow("die WDSF hat eine Wertung berichtigt") << true;
    }
    void ausgefallenerKommtNichtZurueck()
    {
        QFETCH(bool, korrektur);
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(24, 10);
        d.wettbewerb.art = QStringLiteral("WORLD OPEN");
        Aufbau a;
        legeAb(a.api, d);
        QList<int> alle;
        for (int i = 0; i < 24; ++i)
            alle << i;
        kreuzrunde(d, QStringLiteral("1"), alle, [](int i) { return i < 12 ? 10 : 1; });
        for (int i = 0; i < 12; ++i) {
            WdsfRunde r;
            r.name = QStringLiteral("2");
            r.weiter = 6;
            for (const QString &name : latein()) {
                WdsfTanz tanz;
                tanz.name = name;
                tanz.gruppentanz = true;
                for (int k = 0; k < 10; ++k) {
                    WdsfWertung w;
                    w.art = QStringLiteral("onScaleSkating");
                    w.wertungsrichter = 100 + k;
                    w.komponenten = {{"tq", (95 - 2 * i) / 10.0}, {"mm", (94 - 3 * i) / 10.0}, {"ps", (95 - 2 * i) / 10.0}, {"cp", (94 - 3 * i) / 10.0}};
                    tanz.wertungen << w;
                }
                r.taenze << tanz;
            }
            d.teilnehmer[i].runden << r;
        }
        WdsfImportbericht b0;
        Veranstaltung v = ausDaten(d, &b0);
        Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 2 && !istAjsRunde(t.runden[0]) && istAjsRunde(t.runden[1]), qPrintable(b0.hinweise.join('\n')));
        const std::vector<int> voll = t.wertungsrichterIds;
        const int aus = voll.back();
        const std::vector<int> rest(voll.begin(), voll.end() - 1);
        t.runden[0].wertungsrichterIds = voll;
        t.runden[1].ajs.gruppen = {rest};
        t.runden[1].erfassteZettel = rest;
        std::erase_if(t.runden[1].ajs.wertungen, [&](const AjsEintrag &x) { return x.wertungsrichterId == aus; });
        t.wertungsrichterIds = rest;
        Gerichtswechsel gw;
        gw.altId = aus;
        gw.abRunde = 1;
        gw.vorher = voll;
        gw.nachher = rest;
        t.ablauf.gerichtswechsel.push_back(gw);
        QVERIFY(werteAjsRunde(t, t.runden[1]).auswertbar);
        a.client.setzeSchreibenErlaubt(true);
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        QVERIFY(ladeHoch(a.client, plan).ganz());

        WdsfVeranstaltungslader lader(a.client);
        QSignalSpy fertig(&lader, &WdsfVeranstaltungslader::datenGeladen);
        WdsfUebernahme was;
        was.ergebnisse = was.rundenErsetzen = true;
        was.auchAbweichende = korrektur;
        lader.ladeDaten({}, {d.wettbewerb}, was);
        QVERIFY(fertig.wait(10000));
        WdsfWettbewerbsdaten dort = fertig.first().first().value<WdsfVeranstaltungsdaten>().wettbewerbe.at(0);
        if (korrektur)
            for (WdsfTeilnehmer &p : dort.teilnehmer)
                if (p.id == 200)
                    p.runden[1].taenze[0].wertungen[0].komponenten["tq"] = 9.0;
        WdsfImportbericht b;
        uebernimmWdsf(v, t, dort, was, b, {}, "2027-03-06T12:00:00");
        const QString text = b.hinweise.join(u'\n');
        QVERIFY2(t.wertungsrichterIds == rest, qPrintable(text));
        QCOMPARE(b.rundenUnveraendert, korrektur ? 1 : 2);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[0]), voll);
        QCOMPARE(effektiveWertungsrichter(t, t.runden[1]), rest);
        QCOMPARE(ausgefalleneOhneErsatz(t), std::vector<int>{aus});
        QVERIFY(t.runden[1].ajs.ausgefallen.empty());
        QVERIFY(werteAjsRunde(t, t.runden[1]).auswertbar);
        if (korrektur)
            QVERIFY(std::ranges::any_of(t.runden[1].ajs.wertungen, [](const AjsEintrag &e) { return e.wert1 == 900; }));
        // Das Finale wartet nicht auf ihn.
        std::string fehler;
        QVERIFY2(legeFolgerundeNachAjsAn(t, 1, 6, Rundenart::Endrunde, regelnDesTurniers(v, t), &fehler), fehler.c_str());
        QCOMPARE(effektiveWertungsrichter(t, t.runden[2]), rest);
    }

    // R4-ESV-8: Wiederholt die WDSF das Token in ihrer Meldung, steht es in keinem Fehlertext.
    void fehlertextOhneToken()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [s] {
                if (!s->readAll().contains("\r\n\r\n"))
                    return;
                const QByteArray inhalt = R"({"code":400,"messageId":1,"message":"Token geheim-123 is not valid here"})";
                s->write("HTTP/1.1 400 Bad Request\r\nContent-Type: application/vnd.worlddancesport.status+json\r\nConnection: close\r\nContent-Length: "
                         + QByteArray::number(inhalt.size()) + "\r\n\r\n" + inhalt);
                s->disconnectFromHost();
            });
        });
        WdsfClient client;
        client.setzeBasis(QUrl(QStringLiteral("http://127.0.0.1:%1/api/2").arg(server.serverPort())));
        client.setzeToken(QStringLiteral("geheim-123"));
        client.setzeAbstaende(0, 0, 0, 0, 5000);
        std::optional<WdsfFehler> f;
        client.teilnehmerliste(4711, [&](const WdsfErgebnis<QList<WdsfTeilnehmer>> &e) { f = e.fehler; });
        QTRY_VERIFY(f.has_value());
        QCOMPARE(f->art, WdsfFehler::Art::Abgewiesen);
        QVERIFY2(f->text.contains(QStringLiteral("is not valid here")) && !f->text.contains(QStringLiteral("geheim-123")), qPrintable(f->text));
    }

    // R4-WS-3: „Alle Einträge angenommen“, obwohl bei der WDSF noch ein Teilnehmer offen ist, den die Meldung nicht nennt.
    void hochladenNenntUebrigeTeilnehmer()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        const Veranstaltung v = ausDaten(d);
        const auto dazu = [&](int id, int nummer, const char *status, const char *rang) {
            QJsonObject o = a.api.teilnehmer.value(200);
            o["id"] = id;
            o["number"] = nummer;
            o["status"] = QString::fromLatin1(status);
            o["rank"] = QString::fromLatin1(rang);
            a.api.teilnehmer[id] = o;
        };
        a.client.setzeSchreibenErlaubt(true);
        const WdsfUploadplan plan = planeWdsfUpload(v, v.turniere[0]);
        QVERIFY(ladeHoch(a.client, plan).nurBeiDerWdsf.isEmpty());
        dazu(301, 81, "Present", "0");
        dazu(302, 82, "Registered", "0");
        dazu(303, 83, "Excused", "0");   // dort schon entschieden
        dazu(304, 84, "Withdrawn", "0");
        const WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 9); // die übrigen gehen trotzdem hinaus
        QVERIFY(e.ganz());
        QList<int> offen;
        for (const WdsfTeilnehmer &p : e.nurBeiDerWdsf)
            offen << p.startnummer;
        QCOMPARE(offen, (QList<int>{81, 82}));
    }

    void hochladenHinUndZurueck()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        endrunde(d, {3, 0, 1, 2, 4, 5});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(2));
        // Wertungsrichter 102 setzt den Fünften und den Sechsten andersherum: So fällt auf, wenn Plätze beim falschen landen.
        for (auto &tanz : t.runden[1].wertungen)
            for (auto &zeile : tanz)
                zeile[2] = zeile[2] == 5 ? 6 : zeile[2] == 6 ? 5 : zeile[2];

        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        QCOMPARE(plan.runden, (QStringList{"1", "F"}));
        QCOMPARE(plan.teilnehmer.size(), 9);
        QCOMPARE(plan.schritte.size(), 9);
        QVERIFY2(plan.hinweise.isEmpty(), qPrintable(plan.hinweise.join('\n')));
        QVERIFY2(plan.schritte[3].startsWith("14 ") && plan.schritte[3].contains("Platz 1, Runden 1, F"), qPrintable(plan.schritte[3]));
        QVERIFY2(plan.schritte[8].contains("Platz 7, Runden 1"), qPrintable(plan.schritte[8]));

        // Schalter aus: Der Plan geht nicht hinaus.
        WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 0);
        QCOMPARE(e.offen, 9);
        QVERIFY(!e.abbruch.isEmpty());
        QVERIFY(a.api.geschrieben.isEmpty() && a.api.anfragen.isEmpty());

        a.client.setzeSchreibenErlaubt(true);
        e = ladeHoch(a.client, plan);
        QVERIFY2(e.ganz() && e.abbruch.isEmpty(), qPrintable(e.fehler.join('\n') + e.abbruch));
        QCOMPARE(e.gesendet, 9);
        QCOMPARE(a.api.geschrieben.size(), 9);
        // Was angekommen ist: Kreuze nur als Einträge, Plätze der Endrunde, Rang als Text.
        const QJsonObject sieger = a.api.geschrieben[3].inhalt;
        QCOMPARE(a.api.geschrieben[3].zeile, QStringLiteral("PUT /participant/203"));
        QCOMPARE(a.api.geschrieben[3].typ, QByteArray("application/vnd.worlddancesport.participant.couple+json"));
        QCOMPARE(sieger["rank"], QJsonValue("1"));
        QCOMPARE(sieger["number"], QJsonValue(14));
        QCOMPARE(sieger["status"], QJsonValue("Present"));
        QCOMPARE(sieger["competitionId"], QJsonValue(4711));
        const QJsonArray runden = sieger["rounds"].toArray();
        QCOMPARE(runden.size(), 2);
        const QJsonArray taenze = runden[0].toObject()["dances"].toArray();
        QCOMPARE(taenze.size(), 5);
        QCOMPARE(taenze[1].toObject()["name"], QJsonValue("CHA CHA CHA"));
        QCOMPARE(taenze[1].toObject()["scores"].toArray().size(), 7);
        QCOMPARE(taenze[1].toObject()["scores"].toArray()[2].toObject(), (QJsonObject{{"kind", "mark"}, {"adjudicator", 102}, {"set", false}}));
        QCOMPARE(runden[1].toObject()["dances"].toArray()[0].toObject()["scores"].toArray()[6].toObject(),
                 (QJsonObject{{"kind", "final"}, {"adjudicator", 106}, {"rank", 1}}));
        const QJsonObject letztes = a.api.geschrieben[8].inhalt;
        QCOMPARE(letztes["rank"], QJsonValue("7"));
        QCOMPARE(letztes["rounds"].toArray().size(), 1);
        QCOMPARE(letztes["rounds"].toArray()[0].toObject()["dances"].toArray()[0].toObject()["scores"].toArray().size(), 1);

        // Zurück mit dem Lader des Programms: gleiche Runden, gleiche Plätze.
        WdsfImportbericht b;
        const Veranstaltung z = liesZurueck(a, d.wettbewerb, &b);
        QCOMPARE(z.turniere.size(), size_t(1));
        const Turnier &u = z.turniere[0];
        QVERIFY2(u.runden.size() == 2, qPrintable(b.hinweise.join('\n')));
        for (size_t i = 0; i < 2; ++i) {
            QCOMPARE(u.runden[i].startnummern, t.runden[i].startnummern);
            QCOMPARE(u.runden[i].wertungen, t.runden[i].wertungen);
        }
        QCOMPARE(b.plaetzeVerglichen, 9);
        QCOMPARE(b.plaetzeGleich, 9);
        // Zweimal hochladen ergibt dasselbe.
        const auto stand = a.api.teilnehmer;
        a.client.setzeSchreibenErlaubt(true);
        QVERIFY(ladeHoch(a.client, planeWdsfUpload(v, t)).ganz());
        QCOMPARE(a.api.teilnehmer, stand);
    }

    // Rules E.8.1.1: Die Chairperson hat in Runde 1 den Paso Doble weggelassen. Gesendet und eingelesen werden vier Tänze.
    void hochladenOhneEinenTanz()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : 1; });
        for (WdsfTeilnehmer &p : d.teilnehmer)
            p.runden[0].taenze.removeAt(3);
        endrunde(d, {3, 0, 1, 2, 4, 5});
        const Veranstaltung v = ausDaten(d);
        const Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(2));
        QCOMPARE(weggelasseneTaenze(t, t.runden[0]).size(), size_t(1));
        QCOMPARE(t.runden[0].wertungen.size(), size_t(4));
        QCOMPARE(t.runden[0].wertungen[3][0], std::vector<int>(7, 1)); // der Jive
        QVERIFY(weggelasseneTaenze(t, t.runden[1]).empty());
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        a.client.setzeSchreibenErlaubt(true);
        QVERIFY(ladeHoch(a.client, plan).ganz());
        const QJsonArray runden = a.api.geschrieben[3].inhalt["rounds"].toArray();
        QStringList namen;
        for (const QJsonValue &x : runden[0].toObject()["dances"].toArray())
            namen << x.toObject()["name"].toString();
        QCOMPARE(namen, (QStringList{"SAMBA", "CHA CHA CHA", "RUMBA", "JIVE"}));
        QCOMPARE(runden[1].toObject()["dances"].toArray().size(), 5);
        WdsfImportbericht b;
        const Veranstaltung z = liesZurueck(a, d.wettbewerb, &b);
        QCOMPARE(z.turniere[0].runden[0].taenze, t.runden[0].taenze);
        QCOMPARE(z.turniere[0].runden[0].wertungen, t.runden[0].wertungen);
        QCOMPARE(b.plaetzeGleich, 9);
    }

    void hochladenZwischendurch()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 7);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 7 : i == 8 ? 2 : 1; });
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        // Nur Runde 1, die nächste ist noch nicht angelegt: niemand hat einen Platz.
        WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        for (const auto &x : plan.teilnehmer)
            QCOMPARE(*x.platz, 0);
        QCOMPARE(plan.hinweise.size(), 1);
        // Endrunde angelegt, aber leer: Die Ausgeschiedenen haben ihren Platz, die Endrunde geht nicht mit.
        std::string fehler;
        QVERIFY2(legeNaechsteRundeAn(t, 0, 6, Rundenart::Endrunde, regelnDesTurniers(v, t), &fehler), fehler.c_str());
        plan = planeWdsfUpload(v, t);
        QVERIFY(plan.moeglich());
        QCOMPARE(plan.runden, QStringList{"1"});
        QCOMPARE(*zu(plan, 200)->platz, 0);
        QCOMPARE(*zu(plan, 208)->platz, 7);
        QCOMPARE(*zu(plan, 206)->platz, 8); // geteilt 8 und 9: der bessere
        QCOMPARE(*zu(plan, 207)->platz, 8);
        QVERIFY(plan.hinweise.join('\n').contains(QStringLiteral("nicht vollständig")));
    }

    void hochladenAbsoluteWertung()
    {
        // Paare: Semifinale im Gruppentanz, Gruppe 0 TQ, Gruppe 1 MM; ein Tanz solo mit zwei Werten, ein Abzug.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(6, 10);
        WdsfOffizieller chair;
        chair.id = 99;
        chair.name = QStringLiteral("Carla Chair");
        chair.aufgabe = QStringLiteral("Chairperson");
        chair.min = 10000099;
        d.offizielle << chair;
        Aufbau a;
        legeAb(a.api, d);
        for (int i = 0; i < 6; ++i) {
            WdsfRunde r;
            r.name = QStringLiteral("F");
            r.maxAbweichung = 1.2;
            for (const QString &name : latein()) {
                WdsfTanz tanz;
                tanz.name = name;
                tanz.gruppentanz = name != QLatin1String("SAMBA");
                for (int k = 0; k < 10; ++k) {
                    WdsfWertung w;
                    w.art = QStringLiteral("onScale3");
                    w.wertungsrichter = 100 + k;
                    const double wert = 9.5 - 0.5 * i;
                    w.komponenten.insert(k % 2 ? QStringLiteral("mm") : QStringLiteral("tq"), wert);
                    if (!tanz.gruppentanz)
                        w.komponenten.insert(k % 2 ? QStringLiteral("cp") : QStringLiteral("ps"), wert - 0.25);
                    tanz.wertungen << w;
                }
                r.taenze << tanz;
            }
            d.teilnehmer[i].runden << r;
            d.teilnehmer[i].platz = i + 1;
        }
        WdsfImportbericht b1;
        Veranstaltung v = ausDaten(d, &b1);
        Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 1 && istAjsRunde(t.runden[0]), qPrintable(b1.hinweise.join('\n')));
        setzeAjsAbzug(t.runden[0].ajs, 2, 16, 1500, "Probe");
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable((plan.hindernisse + plan.hinweise).join('\n')));
        const WdsfRunde &r = zu(plan, 205)->runden->first();
        QCOMPARE(r.maxAbweichung, 1.2);
        QVERIFY(!r.taenze[0].gruppentanz && r.taenze[1].gruppentanz);
        QCOMPARE(r.taenze[0].wertungen[0].komponenten, (QMap<QString, double>{{"tq", 7.0}, {"ps", 6.75}}));
        QCOMPARE(r.taenze[0].wertungen[1].komponenten, (QMap<QString, double>{{"mm", 7.0}, {"cp", 6.75}}));
        QCOMPARE(r.taenze[1].wertungen[1].komponenten, (QMap<QString, double>{{"mm", 7.0}}));
        QCOMPARE(r.taenze[2].wertungen.size(), 11);
        QCOMPARE(r.taenze[2].wertungen[10].wertungsrichter, 99);
        QCOMPARE(r.taenze[2].wertungen[10].komponenten, (QMap<QString, double>{{"reduction", 1.5}}));
        a.client.setzeSchreibenErlaubt(true);
        const WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QVERIFY2(e.ganz(), qPrintable(e.fehler.join('\n') + e.abbruch));

        WdsfImportbericht b;
        const Veranstaltung z = liesZurueck(a, d.wettbewerb, &b);
        const Turnier &u = z.turniere[0];
        QVERIFY2(u.runden.size() == 1, qPrintable(b.hinweise.join('\n')));
        const AjsAuswertung alt = werteAjsRunde(t, t.runden[0]), neu = werteAjsRunde(u, u.runden[0]);
        QVERIFY(alt.auswertbar && neu.auswertbar);
        QCOMPARE(u.runden[0].ajs.toleranz, 120);
        for (size_t i = 0; i < alt.paare.size(); ++i) {
            QCOMPARE(neu.paare[i].gesamt, alt.paare[i].gesamt);
            QCOMPARE(neu.paare[i].platz, alt.paare[i].platz);
        }
        QCOMPARE(b.plaetzeGleich, 6);

        // Einer fällt ohne Ersatz aus: Er bleibt gemeldet, mit 0 („nicht gewertet“) statt gar nicht.
        const int aus = t.wertungsrichterIds[1];
        setzeAjsAusgefallen(t.runden[0].ajs, aus, true);
        const WdsfUploadplan mit = planeWdsfUpload(v, t);
        QVERIFY2(mit.moeglich() && mit.hinweise.join(u' ').contains(QStringLiteral("ohne Ersatz ausgefallen")), qPrintable(mit.hinweise.join('\n')));
        const WdsfRunde &x = zu(mit, 205)->runden->first();
        QCOMPARE(x.taenze[0].wertungen.size(), 10);
        QCOMPARE(x.taenze[0].wertungen[1].komponenten, (QMap<QString, double>{{"mm", 0.0}, {"cp", 0.0}}));
        QCOMPARE(x.taenze[1].wertungen[1].komponenten, (QMap<QString, double>{{"mm", 0.0}}));
        QCOMPARE(x.taenze[1].wertungen[0].komponenten, (QMap<QString, double>{{"tq", 7.0}}));
        QVERIFY(ladeHoch(a.client, mit).ganz());
        const Veranstaltung z2 = liesZurueck(a, d.wettbewerb, &b);
        const Turnier &u2 = z2.turniere[0];
        QCOMPARE(u2.runden[0].ajs.ausgefallen.size(), size_t(1));
        const AjsAuswertung alt2 = werteAjsRunde(t, t.runden[0]), neu2 = werteAjsRunde(u2, u2.runden[0]);
        QVERIFY(alt2.auswertbar && neu2.auswertbar);
        for (size_t i = 0; i < alt2.paare.size(); ++i)
            QCOMPARE(neu2.paare[i].gesamt, alt2.paare[i].gesamt);
    }

    // Kreuz- und Platzwertung: Der Ausgefallene bleibt gemeldet; gesendet wird nur, was es von ihm geben kann.
    void hochladenMitAusgefallenem()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 5);
        Aufbau a;
        legeAb(a.api, d);
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 3 ? 5 : 1; });
        kreuzrunde(d, QStringLiteral("R"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 5 : 1; });
        for (int i = 0; i < 3; ++i)
            for (WdsfTanz &tanz : d.teilnehmer[i].runden[1].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
        endrunde(d, {0, 1, 2, 3, 4, 5});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(3));
        QVERIFY(planeWdsfUpload(v, t).hinweise.isEmpty());
        // Nach Runde 1 fällt der Letzte aus: Redance und Endrunde werten die übrigen.
        const std::vector<int> voll = t.wertungsrichterIds;
        const int aus = voll.back();
        const std::vector<int> rest(voll.begin(), voll.end() - 1);
        for (size_t i = 0; i < 3; ++i) {
            t.runden[i].wertungsrichterIds = i ? rest : voll;
            if (i)
                for (auto &tanz : t.runden[i].wertungen)
                    for (auto &zeile : tanz)
                        zeile.pop_back();
        }
        t.wertungsrichterIds = rest;
        Gerichtswechsel w;
        w.altId = aus;
        w.abRunde = 1;
        w.vorher = voll;
        w.nachher = rest;
        t.ablauf.gerichtswechsel.push_back(w);
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        QCOMPARE(plan.hinweise.filter(QStringLiteral("ohne Ersatz ausgefallen")).size(), 1);
        const auto &runden = *zu(plan, 200)->runden;
        QCOMPARE(runden[0].taenze[0].wertungen.size(), 5);
        QCOMPARE(runden[1].taenze[0].wertungen.size(), 5); // gesetzt: ein Eintrag von jedem, auch von ihm
        QCOMPARE(runden[1].taenze[0].wertungen[4].wertungsrichter, 104);
        QVERIFY(runden[1].taenze[0].wertungen[4].gesetzt);
        QCOMPARE(runden[2].taenze[0].wertungen.size(), 4); // Endrunde: kein Platz von ihm
        // Bei der WDSF bleibt er als Offizieller stehen.
        WdsfWettbewerb wb;
        wb.id = d.wettbewerb.id;
        const WdsfOffiziellenplan o = planeWdsfOffizielle(v, t, wb, d.offizielle, QDate(2027, 3, 1));
        QVERIFY(std::ranges::any_of(o.kennungen, [&](const WdsfOffizielleneintrag &e) { return e.wertungsrichterId == aus; }));
        a.client.setzeSchreibenErlaubt(true);
        QVERIFY(ladeHoch(a.client, plan).ganz());
        // Mitten in Runde 1 ausgefallen und gestrichen: Er steht in keinem Gericht mehr, bleibt aber gemeldet.
        t.runden[0].wertungsrichterIds = rest;
        for (auto &tanz : t.runden[0].wertungen)
            for (auto &zeile : tanz)
                zeile.pop_back();
        t.ablauf.gerichtswechsel.back().gestrichen.runde = 0;
        const WdsfUploadplan gestrichen = planeWdsfUpload(v, t);
        QVERIFY2(gestrichen.moeglich(), qPrintable(gestrichen.hindernisse.join('\n')));
        QCOMPARE(gestrichen.hinweise.filter(QStringLiteral("ohne Ersatz ausgefallen")).size(), 1);
        QCOMPARE(zu(gestrichen, 200)->runden->at(1).taenze[0].wertungen.size(), 5);
        const WdsfOffiziellenplan o2 = planeWdsfOffizielle(v, t, wb, d.offizielle, QDate(2027, 3, 1));
        QVERIFY(std::ranges::any_of(o2.kennungen, [&](const WdsfOffizielleneintrag &e) { return e.wertungsrichterId == aus; }));
        // Ohne Kennung ginge für ihn eine 0 als Offizieller hinaus: gesperrt.
        std::erase_if(t.wdsfZuordnung.offizielle, [&](const WdsfOffizielleneintrag &e) { return e.wertungsrichterId == aus; });
        QVERIFY(!planeWdsfUpload(v, t).moeglich());
    }

    // AJS 24 (onScaleSkating): 12er Runde mit zwei Kriterien, Finale mit einem Solotanz; hinauf, zurück, gleiches Ergebnis.
    void hochladenAjs24()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(12, 9);
        Aufbau a;
        legeAb(a.api, d);
        for (int i = 0; i < 12; ++i) {
            for (const bool finale : {false, true}) {
                if (finale && i >= 6)
                    continue;
                WdsfRunde r;
                r.name = finale ? QStringLiteral("F") : QStringLiteral("1");
                r.weiter = finale ? 0 : 6;
                for (const QString &name : latein()) {
                    WdsfTanz tanz;
                    tanz.name = name;
                    tanz.gruppentanz = !finale || name != QLatin1String("SAMBA");
                    for (int k = 0; k < 9; ++k) {
                        WdsfWertung w;
                        w.art = QStringLiteral("onScaleSkating");
                        w.wertungsrichter = 100 + k;
                        const int technik = 95 - 2 * i, kunst = 94 - 3 * i; // in Zehnteln, je Paar verschieden
                        w.komponenten = {{"tq", technik / 10.0}, {"mm", kunst / 10.0},
                                         {"ps", (tanz.gruppentanz ? technik : technik - 1) / 10.0}, {"cp", (tanz.gruppentanz ? kunst : kunst - 1) / 10.0}};
                        tanz.wertungen << w;
                    }
                    r.taenze << tanz;
                }
                d.teilnehmer[i].runden << r;
            }
            d.teilnehmer[i].platz = std::min(i, 6) + 1; // ohne Kreuz ausgeschieden: geteilt 7 bis 12, genannt der bessere
        }
        WdsfImportbericht b1;
        const Veranstaltung v = ausDaten(d, &b1);
        const Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 2 && istAjsRunde(t.runden[0]) && istAjsRunde(t.runden[1]), qPrintable(b1.hinweise.join('\n')));
        QCOMPARE(t.runden[1].ajs.regeln.fassung, std::string("24"));
        QCOMPARE(t.runden[0].ajs.kriterien, 2);
        QCOMPARE(b1.plaetzeGleich, 12);
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable((plan.hindernisse + plan.hinweise).join('\n')));
        const QList<WdsfRunde> &runden = *zu(plan, 201)->runden;
        QCOMPARE(runden.size(), 2);
        QCOMPARE(runden[0].weiter, 6);
        QCOMPARE(runden[0].maxAbweichung, 0.0);
        QCOMPARE(runden[1].taenze[0].wertungen[0].art, QStringLiteral("onScaleSkating"));
        QVERIFY(!runden[1].taenze[0].gruppentanz && runden[1].taenze[1].gruppentanz);
        QCOMPARE(runden[1].taenze[0].wertungen[0].komponenten, (QMap<QString, double>{{"tq", 9.3}, {"mm", 9.1}, {"ps", 9.2}, {"cp", 9.0}}));
        QCOMPARE(runden[1].taenze[1].wertungen[8].komponenten, (QMap<QString, double>{{"tq", 9.3}, {"mm", 9.1}, {"ps", 9.3}, {"cp", 9.1}}));
        a.client.setzeSchreibenErlaubt(true);
        const WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QVERIFY2(e.ganz(), qPrintable(e.fehler.join('\n') + e.abbruch));
        WdsfImportbericht b;
        const Veranstaltung z = liesZurueck(a, d.wettbewerb, &b);
        QVERIFY2(z.turniere[0].runden.size() == 2, qPrintable(b.hinweise.join('\n')));
        QCOMPARE(b.plaetzeGleich, 12);
        QCOMPARE(z.turniere[0].runden[1].ajs.wertungen.size(), t.runden[1].ajs.wertungen.size());
        QCOMPARE(z.turniere[0].runden[0].zuQualifizieren, 6);

        // Ausfall ohne Ersatz mitten in der 12er Runde, im Finale fehlt er schon: überall 0 in allen vier Komponenten.
        Veranstaltung v2 = v;
        Turnier &t2 = v2.turniere[0];
        const std::vector<int> voll = t2.wertungsrichterIds;
        const int aus = voll.back();
        const std::vector<int> rest(voll.begin(), voll.end() - 1);
        setzeAjsAusgefallen(t2.runden[0].ajs, aus, true);
        t2.runden[0].wertungsrichterIds = voll;
        t2.runden[1].wertungsrichterIds = rest;
        t2.runden[1].ajs.gruppen = {rest};
        std::erase_if(t2.runden[1].ajs.wertungen, [&](const AjsEintrag &x) { return x.wertungsrichterId == aus; });
        t2.wertungsrichterIds = rest;
        Gerichtswechsel gw;
        gw.altId = aus;
        gw.abRunde = 1;
        gw.vorher = voll;
        gw.nachher = rest;
        t2.ablauf.gerichtswechsel.push_back(gw);
        const WdsfUploadplan mit = planeWdsfUpload(v2, t2);
        QVERIFY2(mit.moeglich(), qPrintable(mit.hindernisse.join('\n')));
        const QMap<QString, double> null{{"tq", 0.0}, {"mm", 0.0}, {"ps", 0.0}, {"cp", 0.0}};
        for (const WdsfRunde &r : *zu(mit, 201)->runden)
            for (const WdsfTanz &tanz : r.taenze) {
                QCOMPARE(tanz.wertungen.size(), 9);
                QCOMPARE(tanz.wertungen[8].art, QStringLiteral("onScaleSkating"));
                QCOMPARE(tanz.wertungen[8].komponenten, null);
            }
        QVERIFY(ladeHoch(a.client, mit).ganz());
        const Veranstaltung z2 = liesZurueck(a, d.wettbewerb, &b);
        QCOMPARE(b.plaetzeGleich, 12);
        for (const Runde &r : z2.turniere[0].runden) {
            QCOMPARE(r.ajs.ausgefallen.size(), size_t(1));
            QVERIFY(werteAjsRunde(z2.turniere[0], r).auswertbar);
        }
    }

    void hochladenFormation()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(6, 10, QStringLiteral("FORMATION LATIN"));
        for (int i = 0; i < 6; ++i) {
            WdsfTanz tanz;
            tanz.name = QStringLiteral("FORMATION LATIN");
            for (int k = 0; k < 10; ++k) {
                WdsfWertung w;
                w.art = QStringLiteral("onScale3");
                w.wertungsrichter = 100 + k;
                w.komponenten = k % 2 ? QMap<QString, double>{{"ps", 9 - 0.5 * i}, {"cp", 8.75 - 0.5 * i}}
                                      : QMap<QString, double>{{"tq", 9 - 0.5 * i}, {"mm", 8.75 - 0.5 * i}};
                tanz.wertungen << w;
            }
            WdsfRunde r;
            r.name = QStringLiteral("F");
            r.maxAbweichung = 1.0;
            r.taenze << tanz;
            d.teilnehmer[i].runden << r;
        }
        const Veranstaltung v = ausDaten(d);
        const WdsfUploadplan plan = planeWdsfUpload(v, v.turniere[0]);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        const WdsfTeilnehmeraenderung *x = zu(plan, 202);
        QCOMPARE(x->art, WdsfTeilnehmerart::Team);
        QCOMPARE(*x->platz, 3);
        const WdsfTanz &tanz = x->runden->first().taenze.first();
        QCOMPARE(tanz.name, QStringLiteral("FORMATION LATIN"));
        const WdsfTanz &soll = d.teilnehmer[2].runden[0].taenze[0];
        QCOMPARE(tanz.wertungen.size(), soll.wertungen.size());
        for (int k = 0; k < 10; ++k)
            QCOMPARE(tanz.wertungen[k].komponenten, soll.wertungen[k].komponenten);
    }

    // Jede Art für Teams nimmt sie mit WDSF-Kennung auf, nicht nur die Formation (Befund P1-4).
    void teamsAllerArten_data()
    {
        QTest::addColumn<QString>("disziplin");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("art");
        const auto z = [](const char *disziplin, const char *name, const char *art) { QTest::newRow(name) << disziplin << name << art; };
        z("HIP HOP CHOREOGRAPHY", "WDSF European Championship Hip Hop Choreography Small Team Adult", "Hip Hop Choreography Small Team");
        z("SYNCHRO LATIN", "WDSF Open Synchro Latin Small Team Youth", "Synchro Small Team");
        z("SYNCHRO STANDARD", "WDSF Open Synchro Standard Trio Mix Adult", "Synchro Trio mix");
        z("CHOREOGRAPHIC STANDARD", "WDSF Open Choreographic Standard Big Team Adult", "Choreographic Big Team");
        z("JAZZ", "WDSF Open Jazz Dance Small Team Juvenile", "Stage Small Team");
        z("DISCO DANCE", "WDSF Open Disco Dance Small Team Adult", "Disco Dance Small Team");
        z("TEAM MATCH LATIN", "WDSF Open Team Match Latin Adult", "Team Match");
        z("FORMATION LATIN", "WDSF Open Formation Latin Adult", "Formation");
    }
    void teamsAllerArten()
    {
        meldeRegelwerkAn();
        QFETCH(QString, disziplin);
        QFETCH(QString, name);
        QFETCH(QString, art);
        WdsfWettbewerbsdaten d = ergebnisdaten(14, 5, disziplin);
        d.wettbewerb.name = name + QStringLiteral(" in Wien - Austria on 06/03/2027");
        for (int i = 0; i < d.teilnehmer.size(); ++i) {
            WdsfTeilnehmer &p = d.teilnehmer[i];
            p.art = WdsfTeilnehmerart::Team;
            p.name = QStringLiteral("Team %1").arg(i);
            p.paarId = QString::number(700 + i);
        }
        WdsfTeilnehmer paar = ergebnisdaten(1, 0).teilnehmer.first(); // gehört nicht hierher
        paar.id = 999;
        paar.startnummer = 77;
        d.teilnehmer << paar;
        WdsfVeranstaltungsdaten alle;
        alle.wettbewerbe = {d};
        WdsfImportbericht b;
        const Veranstaltung v = veranstaltungAusWdsf(alle, QStringLiteral("EM"), &b);
        QCOMPARE(v.turniere.size(), std::size_t(1));
        const Turnier &t = v.turniere[0];
        QCOMPARE(QString::fromStdString(t.wettbewerbsart), art);
        QVERIFY2(b.hinweise.join('|').contains(QStringLiteral("ist kein Team")), qPrintable(b.hinweise.join('|')));
        QCOMPARE(t.meldungen.size(), std::size_t(14));
        for (int i = 0; i < 14; ++i) {
            const Starter *s = starterMitNummer(v, t, 11 + i);
            QVERIFY(s);
            QVERIFY(s->art == StarterArt::Team);
            QCOMPARE(QString::fromStdString(s->teamname), QStringLiteral("Team %1").arg(i));
            QCOMPARE(QString::fromStdString(s->wdsfKennung), QString::number(700 + i));
            QCOMPARE(std::find_if(t.meldungen.begin(), t.meldungen.end(), [&](const Meldung &m) { return m.starterId == s->id; })->wdsfTeilnehmer, 200 + i);
        }
        // Ein zweites Mal übernommen: dieselben Teams, keine doppelten.
        Veranstaltung w = v;
        WdsfImportbericht b2;
        uebernimmWdsf(w, w.turniere[0], d, {}, b2, {}, {});
        QCOMPARE(w.turniere[0].meldungen.size(), std::size_t(14));
        QCOMPARE(w.starter.size(), v.starter.size());
    }

    // Ein Trio mit Tänzen, die die WDSF kennt, geht mit Teamkennung hinaus. Für „Vortrag“ nennt die Schnittstelle keinen
    // Tanz: Dort hält das Hochladen mit diesem Grund an, nicht mehr mit fehlenden Kennungen.
    void hochladenTeamsOhneFormation()
    {
        meldeRegelwerkAn();
        for (const bool trio : {true, false}) {
            WdsfWettbewerbsdaten d = ergebnisdaten(4, 5, QStringLiteral("SYNCHRO LATIN"));
            d.wettbewerb.name = trio ? QStringLiteral("WDSF Open Synchro Latin Trio Mix Adult") : QStringLiteral("WDSF Open Synchro Latin Small Team Adult");
            for (int i = 0; i < 4; ++i) {
                d.teilnehmer[i].art = WdsfTeilnehmerart::Team;
                d.teilnehmer[i].name = QStringLiteral("Team %1").arg(i);
                d.teilnehmer[i].paarId = QString::number(700 + i);
            }
            Veranstaltung v = ausDaten(d);
            Turnier &t = v.turniere[0];
            QCOMPARE(t.meldungen.size(), std::size_t(4));
            Runde r;
            r.art = Rundenart::Endrunde;
            r.startnummern = {11, 12, 13, 14};
            t.runden = {r};
            normalisiere(t);
            for (auto &tanz : t.runden[0].wertungen)
                for (std::size_t s = 0; s < tanz.size(); ++s)
                    std::fill(tanz[s].begin(), tanz[s].end(), int(s) + 1);
            const WdsfUploadplan plan = planeWdsfUpload(v, t);
            if (!trio) {
                QVERIFY(!plan.moeglich());
                QVERIFY2(plan.hindernisse.join('|').contains(QStringLiteral("Vortrag")), qPrintable(plan.hindernisse.join('|')));
                QVERIFY2(!plan.hindernisse.join('|').contains(QStringLiteral("keine Kennung")), qPrintable(plan.hindernisse.join('|')));
                continue;
            }
            QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('|')));
            const WdsfTeilnehmeraenderung *x = zu(plan, 202);
            QVERIFY(x);
            QCOMPARE(x->art, WdsfTeilnehmerart::Team);
            QCOMPARE(*x->platz, 3);
            QCOMPARE(x->runden->first().taenze.size(), 5);
        }
    }

    void hochladenGesetzteUndRedance()
    {
        // Runde 1, Redance, Endrunde: Direkt Qualifizierte stehen in der Redance mit lauter „set“; Nr. 11 hat ein Freilos.
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(9, 3);
        Aufbau a;
        legeAb(a.api, d);
        const auto gesetzt = [&](int i, int runde) {
            for (WdsfTanz &tanz : d.teilnehmer[i].runden[runde].taenze)
                for (WdsfWertung &w : tanz.wertungen)
                    w.gesetzt = true;
        };
        kreuzrunde(d, QStringLiteral("1"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 3 ? 3 : 1; });
        kreuzrunde(d, QStringLiteral("R"), {0, 1, 2, 3, 4, 5, 6, 7, 8}, [](int i) { return i < 6 ? 3 : 1; });
        gesetzt(0, 0);
        for (int i = 0; i < 3; ++i)
            gesetzt(i, 1);
        endrunde(d, {0, 1, 2, 3, 4, 5});
        for (int i = 6; i < 9; ++i)
            d.teilnehmer[i].platz = 7;
        WdsfImportbericht b1;
        const Veranstaltung v = ausDaten(d, &b1);
        const Turnier &t = v.turniere[0];
        QVERIFY2(t.runden.size() == 3, qPrintable(b1.hinweise.join('\n')));
        const WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        QCOMPARE(plan.runden, (QStringList{"1", "R", "F"}));
        a.client.setzeSchreibenErlaubt(true);
        const WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QVERIFY2(e.ganz(), qPrintable(e.fehler.join('\n') + e.abbruch));
        // Genau die Runden, aus denen das Turnier entstand, samt „set“.
        for (const WdsfTeilnehmer &soll : std::as_const(d.teilnehmer)) {
            const WdsfTeilnehmeraenderung *ist = zu(plan, soll.id);
            QCOMPARE(*ist->platz, soll.platz);
            QCOMPARE(ist->runden->size(), soll.runden.size());
            for (int i = 0; i < soll.runden.size(); ++i) {
                QCOMPARE(ist->runden->at(i).name, soll.runden[i].name);
                for (int k = 0; k < 5; ++k) {
                    const auto &x = ist->runden->at(i).taenze[k].wertungen, &y = soll.runden[i].taenze[k].wertungen;
                    QCOMPARE(x.size(), y.size());
                    for (int w = 0; w < x.size(); ++w)
                        QVERIFY(x[w].gesetzt == y[w].gesetzt && x[w].wertungsrichter == y[w].wertungsrichter && x[w].platz == y[w].platz);
                }
            }
        }
        WdsfImportbericht b;
        const Veranstaltung z = liesZurueck(a, d.wettbewerb, &b);
        QCOMPARE(z.turniere[0].runden.size(), size_t(3));
        for (size_t i = 0; i < 3; ++i) {
            QCOMPARE(z.turniere[0].runden[i].startnummern, t.runden[i].startnummern);
            QCOMPARE(z.turniere[0].runden[i].wertungen, t.runden[i].wertungen);
        }
        // Steht die Runde nach der Redance noch aus, geht nur Runde 1 hinaus, und niemand bekommt einen Platz.
        Veranstaltung w = v;
        w.turniere[0].runden.resize(2);
        const WdsfUploadplan halb = planeWdsfUpload(w, w.turniere[0]);
        QCOMPARE(halb.runden, QStringList{"1"});
        for (const auto &x : halb.teilnehmer)
            QCOMPARE(*x.platz, 0);
    }

    void hochladenStatusUndHindernisse()
    {
        meldeRegelwerkAn();
        WdsfWettbewerbsdaten d = ergebnisdaten(8, 5);
        endrunde(d, {0, 1, 2, 3, 4, 5});
        Veranstaltung v = ausDaten(d);
        Turnier &t = v.turniere[0];
        QCOMPARE(t.runden.size(), size_t(1));
        findeMeldung(t, 17)->anwesenheit = Anwesenheit::FehltEntschuldigt;
        findeMeldung(t, 18)->status = Meldestatus::Abgemeldet;
        t.runden[0].ausfaelle.push_back({16, 0, Ausfallart::Disqualifikation, false, "Probe"});
        WdsfUploadplan plan = planeWdsfUpload(v, t);
        QVERIFY2(plan.moeglich(), qPrintable(plan.hindernisse.join('\n')));
        QCOMPARE(zu(plan, 206)->status, QStringLiteral("Excused"));
        QCOMPARE(zu(plan, 207)->status, QStringLiteral("Withdrawn"));
        QCOMPARE(zu(plan, 205)->status, QStringLiteral("Disqualified"));
        for (int id : {205, 206, 207})
            QVERIFY(!zu(plan, id)->platz && !zu(plan, id)->runden);
        QCOMPARE(*zu(plan, 204)->platz, 5);
        QVERIFY(plan.hinweise.join('\n').contains(QStringLiteral("Disqualifizierte")));
        // Nicht zur ersten Runde erschienen
        t.runden[0].ausfaelle = {{16, 0, Ausfallart::NichtAngetreten, false, {}}};
        QCOMPARE(zu(planeWdsfUpload(v, t), 205)->status, QStringLiteral("Noshow"));
        // Im ersten Tanz der ersten Runde aufgegeben oder verletzt: Die Fläche war betreten, der Platz zählt. Befund R5-WS-1.
        for (const Ausfallart art : {Ausfallart::Aufgabe, Ausfallart::Verletzung}) {
            t.runden[0].ausfaelle = {{16, 0, art, true, "Probe"}};
            const WdsfUploadplan abbruch = planeWdsfUpload(v, t);
            QCOMPARE(zu(abbruch, 205)->status, QStringLiteral("Present"));
            QCOMPARE(zu(abbruch, 205)->platz.value_or(0), 6);
            QVERIFY(zu(abbruch, 205)->runden && zu(abbruch, 205)->runden->size() == 1);
            QVERIFY(abbruch.hinweise.join('\n').contains(QStringLiteral("ausgefallen")));
        }
        t.runden[0].ausfaelle.clear();

        const auto hindernis = [&](const Veranstaltung &x, const char *teil) {
            const WdsfUploadplan p = planeWdsfUpload(x, x.turniere[0]);
            return !p.moeglich() && p.teilnehmer.isEmpty() && p.hindernisse.join('\n').contains(QString::fromUtf8(teil));
        };
        Veranstaltung x = v;
        x.turniere[0].wdsfNummer = "4799"; // Nummer von Hand geändert: Kennungen gehören woanders hin
        QVERIFY(hindernis(x, "4711"));
        x = v;
        x.turniere[0].wdsfZuordnung = {};
        QVERIFY(hindernis(x, "fehlen die Kennungen"));
        x = v;
        x.turniere[0].wdsfZuordnung.offizielle.pop_back();
        QVERIFY(hindernis(x, "Wertungsrichter E"));
        x = v;
        findeMeldung(x.turniere[0], 12)->wdsfTeilnehmer = 0;
        QVERIFY(hindernis(x, "keine Kennung"));
        x = v;
        findeMeldung(x.turniere[0], 12)->wdsfTeilnehmer = 200;
        QVERIFY(hindernis(x, "teilt sich"));
        x = v;
        x.turniere[0].runden[0].wertungen[0][0][0] = 0;
        QVERIFY(hindernis(x, "keine vollständig gewertete Runde"));
        x = v;
        x.turniere[0].taenze[1] = "Salsa";
        QVERIFY(hindernis(x, "Salsa"));
        x = v;
        x.turniere[0].wdsfNummer.clear();
        QVERIFY(hindernis(x, "WDSF-Nummer"));
        // Rückmeldung eines Anwenders (2026-12-31): Wer mit einer Testveranstaltung übt, darf bei der WDSF nichts ändern.
        x = v;
        x.titel = "Test: Übung";
        QVERIFY(hindernis(x, "Testveranstaltung"));
        x.titel = "Übung";
        QVERIFY(planeWdsfUpload(x, x.turniere[0]).moeglich());

        // Einen lehnt die WDSF ab, die übrigen gehen durch.
        Aufbau a;
        legeAb(a.api, ergebnisdaten(8, 5));
        a.api.teilnehmer.remove(202);
        a.client.setzeSchreibenErlaubt(true);
        plan = planeWdsfUpload(v, t);
        WdsfUploadergebnis e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 7);
        QCOMPARE(e.fehler.size(), 1);
        QVERIFY2(e.fehler[0].startsWith("13 ") && e.fehler[0].contains("1002"), qPrintable(e.fehler[0]));
        QCOMPARE(e.offen, 0);
        // Wettbewerb bei der WDSF abgeschlossen: Der Lauf endet beim ersten.
        a.api.geschrieben.clear();
        a.api.wettbewerbsstatus[4711] = QStringLiteral("Closed");
        e = ladeHoch(a.client, plan);
        QCOMPARE(e.gesendet, 0);
        QCOMPARE(e.offen, 8);
        QVERIFY(e.abbruch.contains(QStringLiteral("3002")));
        QCOMPARE(a.api.geschrieben.size(), 1);
    }
};

QTEST_GUILESS_MAIN(TstWdsf)
#include "tst_wdsf.moc"
