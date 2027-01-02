// Eingebauter HTTP-Server: Routen, Rahmen der Anfragen, Grenzen und Abbau.
// Rohe Sockets, damit auch kaputte Anfragen geprüft werden.
#include "http/anfragekopf.h"
#include "http/einmalsenden.h"
#include "http/httpserver.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTcpServer>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>

#include <memory>

using namespace tz;

class TstHttp : public QObject {
    Q_OBJECT

    std::unique_ptr<HttpServer> m_server;
    int m_aufrufe = 0;

    static HttpGrenzen klein()
    {
        HttpGrenzen g;
        g.kopfBytes = 1024;
        g.rumpfBytes = 200'000;
        g.verbindungen = 6;
        g.verbindungenJeAdresse = 4;
        // Reichlich, damit ein Ruckler des Rechners nichts trennt; kurz nur, wo die Fristen geprüft werden.
        g.anfrageMs = 5000;
        g.leerlaufMs = 5000;
        g.sendenMs = 5000;
        g.nachlaufMs = 500;
        return g;
    }
    static HttpGrenzen kurz()
    {
        HttpGrenzen g = klein();
        g.anfrageMs = 300;
        g.leerlaufMs = 300;
        g.sendenMs = 300;
        g.nachlaufMs = 100;
        return g;
    }

    std::unique_ptr<QTcpSocket> verbinde() const
    {
        auto s = std::make_unique<QTcpSocket>();
        s->connectToHost(QHostAddress::LocalHost, m_server->port());
        for (int i = 0; i < 100 && s->state() != QAbstractSocket::ConnectedState; ++i)
            QTest::qWait(10);
        return s;
    }

    // Sendet und liest, bis die Gegenstelle trennt oder `bis` im Text steht.
    static QByteArray lies(QTcpSocket &s, const QByteArray &bis = {}, int ms = 3000)
    {
        QByteArray alles;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            alles += s.readAll();
            if (!bis.isEmpty() && alles.contains(bis))
                break;
            if (s.state() == QAbstractSocket::UnconnectedState)
                break;
            QTest::qWait(5);
        }
        return alles + s.readAll();
    }
    QByteArray frage(const QByteArray &roh)
    {
        auto s = verbinde();
        s->write(roh);
        return lies(*s);
    }
    static QByteArray get(const QByteArray &ziel) { return "GET " + ziel + " HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n"; }

private slots:
    // Prüfrunde 2026-12-31, R2-ESV-7 und R2-WS-2: Bricht die Verbindung nach dem Senden ab, geht kein schreibender
    // Aufruf ein zweites Mal hinaus (Qt 6.8 unter Linux sendete ihn erneut).
    // Dass der Rumpf sich nicht zurückspulen lässt, darf eine Antwort nicht verdecken: Der Code kommt an.
    void schreibendBehaeltDenCode_data()
    {
        QTest::addColumn<int>("code");
        for (const int code : {200, 307, 308, 401, 403, 500})
            QTest::addRow("%d", code) << code;
    }

    void schreibendBehaeltDenCode()
    {
        QFETCH(int, code);
        QTcpServer server;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            while (QTcpSocket *s = server.nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, &server, [s, code] {
                    if (!s->readAll().contains("{}"))
                        return;
                    s->write("HTTP/1.1 " + QByteArray::number(code)
                             + " x\r\nLocation: /y\r\nWWW-Authenticate: Basic realm=\"x\"\r\nContent-Length: 2\r\n\r\nok");
                });
        });
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QNetworkAccessManager netz;
        netz.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
        QNetworkRequest r(QUrl(QStringLiteral("http://127.0.0.1:%1/x").arg(server.serverPort())));
        r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        std::unique_ptr<QNetworkReply> a(tz::sendeEinmal(netz, r, "POST", "{}"));
        QVERIFY(QTest::qWaitFor([&] { return a->isFinished(); }, 10000));
        QCOMPARE(a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), code);
        if (code != 307 && code != 308)
            QCOMPARE(a->readAll(), QByteArray("ok"));
    }

    void schreibendNurEinmal_data()
    {
        QTest::addColumn<QByteArray>("methode");
        QTest::addColumn<QByteArray>("rumpf");
        QTest::addColumn<bool>("verbindungSchonOffen");
        for (const char *m : {"POST", "PUT", "PATCH", "DELETE"})
            for (const bool offen : {false, true}) {
                QTest::addRow("%s %s", m, offen ? "wiederverwendet" : "neu") << QByteArray(m) << QByteArray("{\"a\":1}") << offen;
                QTest::addRow("%s leer %s", m, offen ? "wiederverwendet" : "neu") << QByteArray(m) << QByteArray() << offen;
                QTest::addRow("%s gross %s", m, offen ? "wiederverwendet" : "neu") << QByteArray(m) << QByteArray(3000000, 'x') << offen;
            }
    }

    void schreibendNurEinmal()
    {
        QFETCH(QByteArray, methode);
        QFETCH(QByteArray, rumpf);
        QFETCH(bool, verbindungSchonOffen);
        QTcpServer server;
        int schreibend = 0;
        QByteArray angekommen;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                auto puffer = std::make_shared<QByteArray>();
                connect(s, &QTcpSocket::readyRead, &server, [&, s, puffer] {
                    *puffer += s->readAll();
                    const qsizetype ende = puffer->indexOf("\r\n\r\n");
                    if (ende < 0)
                        return;
                    const QByteArray kopf = puffer->left(ende).toLower();
                    const qsizetype i = kopf.indexOf("content-length:");
                    const qsizetype laenge = i < 0 ? 0 : kopf.mid(i + 15).split('\r').first().trimmed().toLongLong();
                    if (puffer->size() < ende + 4 + laenge)
                        return;
                    const bool get = puffer->startsWith("GET ");
                    if (!get) {
                        ++schreibend;
                        angekommen = puffer->mid(ende + 4);
                        s->disconnectFromHost();
                    } else {
                        s->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok");
                    }
                    puffer->clear();
                });
            }
        });
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/x").arg(server.serverPort()));
        QNetworkAccessManager netz;
        const auto warte = [](QNetworkReply *a) { return QTest::qWaitFor([a] { return a->isFinished(); }, 10000); };
        if (verbindungSchonOffen) {
            std::unique_ptr<QNetworkReply> g(netz.get(QNetworkRequest(url)));
            QVERIFY(warte(g.get()));
        }
        QNetworkRequest r(url);
        r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        std::unique_ptr<QNetworkReply> a(tz::sendeEinmal(netz, r, methode, rumpf));
        QVERIFY(warte(a.get()));
        QTest::qWait(200);
        QCOMPARE(schreibend, 1);
        QVERIFY(a->error() != QNetworkReply::NoError);
        QCOMPARE(angekommen.size(), rumpf.size());
        QVERIFY(angekommen == rumpf);
    }

    void init()
    {
        m_aufrufe = 0;
        m_server = std::make_unique<HttpServer>();
        m_server->setzeGrenzen(klein());
        m_server->setzeStandardkopf("Cache-Control", "no-store");
        m_server->route("/", HttpMethode::Get, [this] { ++m_aufrufe; return HttpAntwort("text/plain", "wurzel"); });
        m_server->route("/zahl/<arg>", HttpMethode::Get, [](int n) { return HttpAntwort("text/plain", QByteArray::number(n)); });
        m_server->route("/teil/<arg>/<arg>", HttpMethode::Get, [](int n, const QString &t, const HttpAnfrage &a) {
            return HttpAntwort(QJsonObject{{"n", n}, {"t", t}, {"q", a.query().queryItemValue("q", QUrl::FullyDecoded)}});
        });
        m_server->route("/echo", HttpMethode::Post, [this](const HttpAnfrage &a) {
            ++m_aufrufe;
            return HttpAntwort("text/plain", a.value("x-PROBE") + '|' + a.body());
        });
        m_server->route("/leer", HttpMethode::Get, [] { return HttpAntwort(HttpStatus::NoContent); });
        m_server->route("/gross", HttpMethode::Get, [] { return HttpAntwort("text/plain", QByteArray(20'000'000, 'g')); });
        QVERIFY(m_server->oeffne(QHostAddress::LocalHost, 0));
    }
    void cleanup() { m_server.reset(); }

    void routen()
    {
        const QByteArray a = frage(get("/"));
        QVERIFY2(a.startsWith("HTTP/1.1 200 OK\r\n"), a);
        QVERIFY(a.contains("\r\nContent-Type: text/plain\r\n"));
        QVERIFY(a.contains("\r\nContent-Length: 6\r\n"));
        QVERIFY(a.contains("\r\nCache-Control: no-store\r\n"));
        QVERIFY(a.contains("\r\nConnection: close\r\n"));
        QVERIFY(a.endsWith("\r\n\r\nwurzel"));

        QVERIFY(frage(get("/zahl/-12")).endsWith("\r\n\r\n-12"));
        for (const char *z : {"/zahl/x", "/zahl/", "/zahl", "/zahl/1/2", "/zahl/99999999999", "/fehlt", "//", "/echo"}) {
            const QByteArray f = frage(get(z));
            QVERIFY2(f.startsWith("HTTP/1.1 404 Not Found\r\n") && f.contains("no-store"), z);
        }
        // Verschlüsselter Schrägstrich bleibt im Abschnitt, Umlaute und ?q= werden entschlüsselt.
        QVERIFY(frage(get("/teil/7/a%2Fb%C3%A4?q=%26%20c")).endsWith("{\"n\":7,\"q\":\"& c\",\"t\":\"a/bä\"}"));
        // HEAD ist nicht GET: Die Fernsteuerung löst sonst doppelt aus.
        QVERIFY(frage("HEAD / HTTP/1.1\r\nConnection: close\r\n\r\n").startsWith("HTTP/1.1 404"));

        const QByteArray leer = frage(get("/leer"));
        QVERIFY(leer.startsWith("HTTP/1.1 204 No Content\r\n") && leer.endsWith("\r\n\r\n"));
        QVERIFY(!leer.contains("Content-Length"));
    }

    void rumpfInStuecken()
    {
        auto s = verbinde();
        const QByteArray rumpf(150'000, 'r'); // größer als der Lesepuffer
        const QByteArray alles = "POST /echo HTTP/1.1\r\nX-Probe: ja\r\ncontent-length: 150000\r\nConnection: close\r\n\r\n" + rumpf;
        for (char c : alles.first(40)) {
            s->write(&c, 1);
            s->flush();
            QTest::qWait(1);
        }
        s->write(alles.mid(40));
        QVERIFY(lies(*s).endsWith("\r\n\r\nja|" + rumpf));
    }

    void mehrereAnfragenJeVerbindung()
    {
        auto s = verbinde();
        const QByteArray eine = "POST /echo HTTP/1.1\r\nContent-Length: 1\r\n\r\n";
        s->write("\r\n" + eine + "a" + eine + "b" + eine + "c"); // auf einmal, Reihenfolge bleibt
        const QByteArray a = lies(*s, "|c");
        QVERIFY(a.indexOf("|a") > 0 && a.indexOf("|b") > a.indexOf("|a") && a.indexOf("|c") > a.indexOf("|b"));
        QVERIFY(a.contains("Connection: keep-alive"));
        s->write(eine + "d");
        QVERIFY(lies(*s, "|d").contains("|d"));
        QCOMPARE(m_aufrufe, 4);

        QVERIFY(frage("GET / HTTP/1.0\r\n\r\n").contains("Connection: close")); // 1.0 trennt
    }

    void expectContinue()
    {
        auto s = verbinde();
        s->write("POST /echo HTTP/1.1\r\nExpect: 100-continue\r\nContent-Length: 2\r\nConnection: close\r\n\r\n");
        QVERIFY(lies(*s, "\r\n\r\n").startsWith("HTTP/1.1 100 Continue\r\n\r\n"));
        QCOMPARE(m_aufrufe, 0);
        s->write("ok");
        QVERIFY(lies(*s).endsWith("|ok"));
    }

    void kaputteAnfragen_data()
    {
        QTest::addColumn<QByteArray>("roh");
        QTest::addColumn<int>("status");
        const auto z = [](const char *n, const QByteArray &roh, int s) { QTest::newRow(n) << roh << s; };
        z("Unsinn", "quatsch\r\n\r\n", 400);
        z("Ziel ohne Schrägstrich", "GET x HTTP/1.1\r\n\r\n", 400);
        z("doppeltes Leerzeichen", "GET  / HTTP/1.1\r\n\r\n", 400);
        z("Version", "GET / HTTP/2.0\r\n\r\n", 505);
        z("Methode", "BREW / HTTP/1.1\r\n\r\n", 501);
        z("nur LF", "GET / HTTP/1.1\nHost: x\r\n\r\n", 400);
        z("Kopf ohne Doppelpunkt", "GET / HTTP/1.1\r\nHost\r\n\r\n", 400);
        z("Leerzeichen vor Doppelpunkt", "POST /echo HTTP/1.1\r\nContent-Length : 1\r\n\r\na", 400);
        z("Fortsetzungszeile", "GET / HTTP/1.1\r\nA: b\r\n c\r\n\r\n", 400);
        z("NUL", QByteArray("GET / HTTP/1.1\r\nA: b\0c\r\n\r\n", 26), 400);
        z("Länge negativ", "POST /echo HTTP/1.1\r\nContent-Length: -1\r\n\r\n", 400);
        z("Länge mit Plus", "POST /echo HTTP/1.1\r\nContent-Length: +1\r\n\r\na", 400);
        z("Länge zweimal verschieden", "POST /echo HTTP/1.1\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab", 400);
        z("Länge riesig", "POST /echo HTTP/1.1\r\nContent-Length: 99999999999999999999999\r\n\r\n", 413);
        z("Rumpf zu groß", "POST /echo HTTP/1.1\r\nContent-Length: 200001\r\n\r\n" + QByteArray(200'001, 'x'), 413);
        z("Chunked", "POST /echo HTTP/1.1\r\nTransfer-Encoding: chunked\r\nContent-Length: 1\r\n\r\n1\r\na\r\n0\r\n\r\n", 501);
        z("Kopf zu lang", "GET / HTTP/1.1\r\nA: " + QByteArray(5000, 'a') + "\r\n\r\n", 431);
        z("Kopf endet nie", QByteArray(5000, 'a'), 431);
    }
    void kaputteAnfragen()
    {
        QFETCH(QByteArray, roh);
        QFETCH(int, status);
        const QByteArray a = frage(roh + get("/")); // was folgt, darf nicht mehr zählen
        QVERIFY2(a.startsWith("HTTP/1.1 " + QByteArray::number(status) + ' '), a.left(200));
        QCOMPARE(a.count("HTTP/1.1 "), 1);
        QVERIFY(a.contains("Connection: close") && a.contains("no-store"));
        QCOMPARE(m_aufrufe, 0);
    }

    void anfragekopf()
    {
        Anfragekopf k;
        QVERIFY(!zerlegeAnfragekopf("PUT /a%2Fb/c%20d?x=1&y=%26#stelle HTTP/1.1\r\nhost:  h \r\nCONTENT-length: 7\r\nContent-Length: 007", 7, k));
        QCOMPARE(k.methode, HttpMethode::Put);
        QCOMPARE(k.pfad, (QStringList{"a/b", "c d"})); // %2F trennt nicht
        QCOMPARE(k.query.queryItemValue("x"), "1");
        QCOMPARE(k.query.queryItemValue("y", QUrl::FullyDecoded), "&"); // „#stelle“ gehört nicht dazu
        QCOMPARE(k.koepfe.size(), 3);
        QCOMPARE(k.koepfe.first(), (std::pair<QByteArray, QByteArray>("host", "h")));
        QCOMPARE(k.rumpfLaenge, 7);
        QVERIFY(k.offenHalten && !k.verlaengert);

        QVERIFY(!zerlegeAnfragekopf("GET / HTTP/1.1\r\nconnection: Upgrade, Close\r\nexpect: 100-Continue", 0, k));
        QVERIFY(!k.offenHalten && k.verlaengert);
        QCOMPARE(k.rumpfLaenge, 0); // nichts aus der vorigen Anfrage
        QCOMPARE(k.koepfe.size(), 2);
        QVERIFY(!zerlegeAnfragekopf("GET / HTTP/1.0", 0, k) && !k.offenHalten);
        QVERIFY(!zerlegeAnfragekopf("GET / HTTP/1.0\r\nConnection: keep-alive", 0, k) && k.offenHalten);
    }

    void anfragekopfFehler()
    {
        // Die Reihenfolge der Prüfungen entscheidet, welcher Fehler gemeldet wird; im Fehlerfall bleibt `k` unberührt.
        Anfragekopf k;
        k.rumpfLaenge = 42;
        const auto fehler = [&k](const QByteArray &kopf) { return zerlegeAnfragekopf(kopf, 10, k); };
        QCOMPARE(fehler("GET / HTTP/1.1\r\nA: 1\rB: 2"), HttpStatus::BadRequest); // einzelnes CR
        QCOMPARE(fehler("BREW / HTTP/3\r\n: leer"), HttpStatus::VersionNotSupported);
        QCOMPARE(fehler("BREW / HTTP/1.1\r\n: leer"), HttpStatus::BadRequest);
        QCOMPARE(fehler("BREW / HTTP/1.1\r\nContent-Length: 11"), HttpStatus::PayloadTooLarge);
        QCOMPARE(fehler("BREW / HTTP/1.1\r\nContent-Length: 10"), HttpStatus::NotImplemented);
        QCOMPARE(fehler("POST / HTTP/1.1\r\nContent-Length:"), HttpStatus::BadRequest);
        QCOMPARE(fehler("POST / HTTP/1.1\r\nContent-Length: 1, 1"), HttpStatus::BadRequest);
        QCOMPARE(fehler("POST / HTTP/1.1\r\nContent-Length: 0\r\nContent-Length: 1"), HttpStatus::BadRequest);
        QCOMPARE(fehler("POST / HTTP/1.1\r\nContent-Length: 99\r\ntransfer-encoding: x"), HttpStatus::PayloadTooLarge);
        QCOMPARE(fehler("POST / HTTP/1.1\r\ntransfer-encoding: x\r\nContent-Length: 99"), HttpStatus::NotImplemented);
        QCOMPARE(k.rumpfLaenge, 42);
    }

    void fristen()
    {
        m_server->setzeGrenzen(kurz());
        auto still = verbinde();
        QCOMPARE(lies(*still, {}, 2000), QByteArray()); // offen ohne Anfrage: wortlos getrennt
        QCOMPARE(still->state(), QAbstractSocket::UnconnectedState);

        // Tröpfelnde Anfrage: jedes Byte verlängert die Frist nicht.
        auto s = verbinde();
        QElapsedTimer t;
        t.start();
        QByteArray a;
        while (t.elapsed() < 3000 && !a.contains("408")) {
            s->write("G");
            QTest::qWait(50);
            a += s->readAll();
        }
        QVERIFY2(a.startsWith("HTTP/1.1 408 "), a);
        QVERIFY(t.elapsed() < 1500);
    }

    void langsamerLeser()
    {
        m_server->setzeGrenzen(kurz());
        auto s = verbinde();
        s->setReadBufferSize(1000);
        s->write("GET /gross HTTP/1.1\r\n\r\n");
        QTRY_VERIFY(s->bytesAvailable() > 0);
        QTest::qWait(1200); // nimmt nichts mehr ab
        QCOMPARE(m_server->children().size(), 1); // nur noch der horchende Server
        // Wer liest, bekommt alles.
        m_server->setzeGrenzen(klein());
        QVERIFY(frage(get("/gross")).endsWith(QByteArray(1000, 'g')));
    }

    void zuVieleVerbindungen()
    {
        QList<QTcpSocket *> halten;
        for (int i = 0; i < 4; ++i)
            halten.append(verbinde().release());
        QTest::qWait(20);
        auto s = verbinde();
        QVERIFY(lies(*s, "\r\n\r\n").startsWith("HTTP/1.1 503 "));
        qDeleteAll(halten);
        s.reset();
        QTRY_COMPARE(m_server->children().size(), 1);
        QVERIFY(frage(get("/")).endsWith("wurzel"));
    }

    void keineKopfeinschleusung()
    {
        HttpAntwort a(HttpStatus::Ok);
        a.setzeKopf("X-A", "b\r\nSet-Cookie: c");
        a.setzeKopf("X B", "c");
        QVERIFY(a.koepfe().isEmpty());
        a.setzeKopf("X-A", "eins");
        a.setzeKopf("x-a", "zwei");
        QCOMPARE(a.koepfe().size(), 1);
        QCOMPARE(a.koepfe().first().second, QByteArray("zwei"));
    }

    void schliessenUndNeuOeffnen()
    {
        auto offen = verbinde();
        const quint16 port = m_server->port();
        QVERIFY(port > 0);
        HttpServer zweiter;
        QVERIFY(!zweiter.oeffne(QHostAddress::LocalHost, port)); // belegt
        QCOMPARE(zweiter.port(), quint16(0));
        m_server->schliesse();
        QCOMPARE(m_server->port(), quint16(0));
        QTRY_COMPARE(offen->state(), QAbstractSocket::UnconnectedState);
        QVERIFY(m_server->oeffne(QHostAddress::LocalHost, port));
        QVERIFY(frage(get("/")).endsWith("wurzel"));
    }

    // Rückfrage im Handler: Ereignisschleife läuft, währenddessen passiert alles Mögliche.
    void handlerMitEreignisschleife_data()
    {
        QTest::addColumn<QString>("was");
        for (const char *w : {"weiter", "schliessen", "loeschen", "gegenstelle"})
            QTest::newRow(w) << w;
    }
    void handlerMitEreignisschleife()
    {
        QFETCH(QString, was);
        int tiefe = 0, hoechstens = 0, fertig = 0;
        HttpGrenzen g = kurz();
        g.leerlaufMs = 5000; // läuft schon vor der Anfrage
        m_server->setzeGrenzen(g);
        auto s = verbinde();
        m_server->route("/warte", HttpMethode::Get, [&, was] {
            hoechstens = qMax(hoechstens, ++tiefe);
            QEventLoop l;
            QTimer::singleShot(50, &l, [&] {
                if (was == "schliessen")
                    m_server->schliesse();
                else if (was == "loeschen")
                    m_server.reset();
                else if (was == "gegenstelle")
                    s->abort();
            });
            QTimer::singleShot(500, &l, &QEventLoop::quit); // länger als alle Fristen
            l.exec();
            --tiefe;
            ++fertig;
            return HttpAntwort("text/plain", "gewartet");
        });
        s->write("GET /warte HTTP/1.1\r\n\r\nGET /warte HTTP/1.1\r\nConnection: close\r\n\r\n");
        if (was == "weiter") {
            QCOMPARE(lies(*s).count("gewartet"), 2);
            QCOMPARE(fertig, 2);
        } else {
            QTRY_COMPARE(fertig, 1);
            const QByteArray a = lies(*s, {}, 1000);
            QCOMPARE(a.count("gewartet"), was == "schliessen" ? 1 : 0); // begonnene Antwort geht noch hinaus
            QTest::qWait(50);
            QCOMPARE(fertig, 1);
        }
        QCOMPARE(hoechstens, 1); // nie verschachtelt auf derselben Verbindung
    }
};

QTEST_GUILESS_MAIN(TstHttp)
#include "tst_http.moc"
