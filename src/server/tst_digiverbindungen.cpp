// Digi-App am Turnierrechner: ständige Verbindung, PIN-Frage, Schein, feste
// Bindung und Zuordnung, Rundenende. Echte TLS-Verbindungen über die
// Rechnerschleife auf freien Ports; keine Suche (nie 5353).
#include "diagnose/flugschreiber.h"
#include "server/monitorfolge.h"
#include "server/webserver.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocket>

using namespace tz;

namespace {

Veranstaltung erfunden()
{
    Veranstaltung v;
    v.titel = "Testball";
    for (int i = 1; i <= 3; ++i) {
        Wertungsrichter w;
        w.id = i;
        w.kennung = std::string(1, char('A' + i - 1));
        w.name = "Richter " + w.kennung;
        v.wertungsrichter.push_back(w);
    }
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Tango"};
    t.wertungsrichterIds = {1, 2}; // Wertungsrichter C gehört zu keinem Turnier
    for (int i = 0; i < 2; ++i) {
        Runde r;
        r.art = i ? Rundenart::Endrunde : Rundenart::Vorrunde;
        r.zuQualifizieren = 1;
        r.eingabe = Eingabeweg::Digital;
        r.startnummern = {101, 102};
        t.runden.push_back(r);
    }
    v.turniere = {t};
    return v;
}

QSslConfiguration ohnePruefung()
{
    QSslConfiguration c = QSslConfiguration::defaultConfiguration();
    c.setPeerVerifyMode(QSslSocket::VerifyNone);
    return c;
}

// Ein Rechner mit eigener Identität.
struct Rechner {
    QTemporaryDir ordner;
    Webserver server;
    qint64 uhr = 1000;

    // `identitaet`: Ordner mit Schlüssel und Zertifikat, leer = ein neuer Rechner.
    explicit Rechner(const QString &name, const QString &identitaet = {})
    {
        for (int versuch = 0; versuch < 20 && !server.port(); ++versuch) {
            QTcpServer frei;
            frei.listen(QHostAddress::Any, 0);
            const quint16 p = frei.serverPort();
            frei.close();
            if (p < 65000)
                server.starte(p);
        }
        server.setzeVeranstaltung(erfunden());
        server.setzeRechnername(name);
        QString fehler;
        if (!server.starteApp(identitaet.isEmpty() ? ordner.path() : identitaet, &fehler))
            qWarning() << fehler;
        server.verbindungen().setzeUhr([this] { return uhr; });
    }
    DigiDienst &dienst() { return server.digi(); }
    DigiVerbindungen &verb() { return server.verbindungen(); }
    DigiGeraet digi(const QString &kurz)
    {
        for (const DigiGeraet &g : verb().digis())
            if (g.digi == kurz)
                return g;
        return {};
    }
};

// Die App-Seite, so weit der Rechner sie sieht.
struct App {
    QWebSocket ws;
    QList<QJsonObject> eingang;
    QJsonObject daten{{"digi", "K7M4"}, {"system", "Test"}, {"zustand", "start"}, {"fest", QJsonValue()}, {"akku", 80}, {"signal", 60}};
    QString geheimnis = QStringLiteral("0123456789abcdef0123456789abcdef");
    QString roh; // statt der abgeleiteten Kennung senden

    App()
    {
        ws.setSslConfiguration(ohnePruefung());
        QObject::connect(&ws, &QWebSocket::textMessageReceived, &ws,
                         [this](const QString &t) { eingang << QJsonDocument::fromJson(t.toUtf8()).object(); });
    }
    void sende(QJsonObject o) { ws.sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact))); }
    // Wie kennungFuer in der App: je Rechner eine andere.
    QString kennungFuer(const Rechner &r) const
    {
        return QString::fromLatin1(QCryptographicHash::hash(("tzdigi-rechner|" + r.server.kennung() + "|" + geheimnis).toUtf8(),
                                                            QCryptographicHash::Sha256).toHex());
    }
    bool verbinde(Rechner &r)
    {
        ws.open(QUrl(QStringLiteral("wss://127.0.0.1:%1").arg(r.server.appPort() + 1)));
        if (!QTest::qWaitFor([this] { return ws.state() == QAbstractSocket::ConnectedState; }, 5000))
            return false;
        eingang.clear();
        QJsonObject h = daten;
        h["art"] = "hallo";
        h["version"] = 1;
        h["geraet"] = roh.isEmpty() ? kennungFuer(r) : roh;
        sende(h);
        return !warte("puls").isEmpty();
    }
    void stand(const QString &feld, const QJsonValue &wert)
    {
        daten[feld] = wert;
        QJsonObject s = daten;
        s["art"] = "stand";
        sende(s);
    }
    // Letzte Nachricht dieser Art, auf die `passt` zutrifft.
    QJsonObject warte(const QString &art, std::function<bool(const QJsonObject &)> passt = {})
    {
        QJsonObject treffer;
        (void)QTest::qWaitFor([&] {
            for (const QJsonObject &o : std::as_const(eingang))
                if (o["art"].toString() == art && (!passt || passt(o)))
                    treffer = o;
            return !treffer.isEmpty();
        }, 3000);
        return treffer;
    }
    QJsonObject fragePin(const QString &pin)
    {
        const int nr = ++m_nr;
        sende({{"art", "pin"}, {"nr", nr}, {"pin", pin}});
        return warte("pin", [nr](const QJsonObject &o) { return o["nr"].toInt() == nr; });
    }
    QJsonObject werten()
    {
        const int nr = ++m_nr;
        sende({{"art", "werten"}, {"nr", nr}});
        return warte("pin", [nr](const QJsonObject &o) { return o["nr"].toInt() == nr; });
    }
    int m_nr = 0;
};

struct Http {
    int status = 0;
    QJsonObject json;
    QByteArray roh;
};

// Über TLS, wie die Wertungsseite in der App.
Http https(Rechner &r, const QByteArray &methode, const QString &pfad, const QJsonObject &o = {}, const QString &sitzung = {})
{
    QNetworkAccessManager nam;
    QNetworkRequest a(QUrl(QStringLiteral("https://127.0.0.1:%1%2").arg(r.server.appPort()).arg(pfad)));
    a.setSslConfiguration(ohnePruefung());
    a.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    if (!sitzung.isEmpty())
        a.setRawHeader("Authorization", "Bearer " + sitzung.toLatin1());
    QNetworkReply *antwort = nam.sendCustomRequest(a, methode, QJsonDocument(o).toJson());
    QSignalSpy fertig(antwort, &QNetworkReply::finished);
    // Großzügig: Auf einem ausgelasteten Rechner dauert der TLS-Aufbau auch einmal länger als fünf Sekunden.
    if (!fertig.wait(20000) || antwort->error() != QNetworkReply::NoError)
        qInfo() << methode << pfad << (antwort->isFinished() ? antwort->errorString() : QStringLiteral("keine Antwort in 20 s"));
    Http h;
    h.status = antwort->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    h.roh = antwort->readAll();
    h.json = QJsonDocument::fromJson(h.roh).object();
    return h;
}

QString melde(Rechner &r, const QString &schein, bool ersetzen = false)
{
    return https(r, "POST", "/api/digi/v1/anmelden", {{"schein", schein}, {"geraet", "seite"}, {"ersetzen", ersetzen}}).json["sitzung"].toString();
}

} // namespace

class TstDigiVerbindungen : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { Flugschreiber::beende(); } // auch nach einem Fehlschlag, sonst scheitert der nächste Test mit

    // R2-DS-2: Grenze je Adresse für Verbindungen ohne „hallo“; 150 Geräte hinter einer Adresse gehen weiter.
    void grenzeJeAdresse()
    {
        Rechner r("A");
        std::vector<std::unique_ptr<App>> stumm, echt;
        const QUrl url(QStringLiteral("wss://127.0.0.1:%1").arg(r.server.appPort() + 1));
        for (int i = 0; i < 130; ++i) {
            stumm.push_back(std::make_unique<App>());
            stumm.back()->ws.open(url);
            // Nacheinander: QWebSocketServer nimmt nur wenige gleichzeitige Handschläge an.
            QTRY_VERIFY_WITH_TIMEOUT(stumm.back()->ws.state() != QAbstractSocket::ConnectingState, 5000);
        }
        const auto offen = [&] {
            return std::ranges::count_if(stumm, [](const auto &a) { return a->ws.state() == QAbstractSocket::ConnectedState; });
        };
        QTRY_VERIFY_WITH_TIMEOUT(std::ranges::none_of(stumm, [](const auto &a) { return a->ws.state() == QAbstractSocket::ConnectingState; }), 20000);
        QTRY_COMPARE_WITH_TIMEOUT(offen(), 100, 10000);
        stumm.clear();
        QTest::qWait(500);
        for (int i = 0; i < 300; ++i) {
            echt.push_back(std::make_unique<App>());
            echt.back()->roh = QStringLiteral("%1").arg(i, 64, 16, QLatin1Char('0'));
            QVERIFY2(echt.back()->verbinde(r), qPrintable(QString::number(i)));
        }
    }

    void adressenImProtokoll()
    {
        QCOMPARE(lesbareAdresse(QHostAddress("::ffff:192.168.1.5")), QStringLiteral("192.168.1.5"));
        QCOMPARE(lesbareAdresse(QHostAddress("192.168.1.5")), QStringLiteral("192.168.1.5"));
        QCOMPARE(lesbareAdresse(QHostAddress("fe80::1")), QStringLiteral("fe80::1"));
    }

    void initTestCase()
    {
        if (!QSslSocket::supportsSsl())
            QSKIP("Kein TLS in dieser Umgebung");
    }

    void seiteUeberTls()
    {
        Rechner r("Saal 1");
        QVERIFY(r.server.appPort());
        const Http seite = https(r, "GET", "/digi");
        QCOMPARE(seite.status, 200);
        QVERIFY(seite.roh.contains("digi.js"));
        QVERIFY(https(r, "GET", "/digi/digi.js").roh.size() > 32 * 1024); // mehr als ein TLS-Satz
        QCOMPARE(r.server.kennung().size(), 64);
    }

    void protokollDerApp()
    {
        QTemporaryDir ordner;
        QVERIFY(Flugschreiber::starte(ordner.path(), QStringLiteral("1")));
        const auto log = [] {
            QByteArray alles;
            for (const char *n : {"/digis.log", "/digi-geraete.log"})
                if (QFile f(Flugschreiber::lauf() + QLatin1String(n)); f.open(QIODevice::ReadOnly))
                    alles += f.readAll();
            return alles;
        };
        {
            Rechner r("Saal 1");
            App a;
            a.daten["name"] = "Tablet 3";
            QVERIFY(a.verbinde(r));
            a.sende({{"art", "protokoll"}, {"ab", 100}, {"zeilen", QJsonArray{"10:00 WLAN weg", "10:01 PIN 4711 falsch"}}});
            QCOMPARE(a.warte("protokoll")["bis"].toInt(), 101);
            a.eingang.clear();
            // Quittung ging verloren: 101 kommt noch einmal, 102 ist neu.
            a.sende({{"art", "protokoll"}, {"ab", 101}, {"zeilen", QJsonArray{"10:01 PIN 4711 falsch", "10:02 wieder da"}}});
            QCOMPARE(a.warte("protokoll")["bis"].toInt(), 102);
            const QByteArray p = log();
            QVERIFY(p.contains("Tablet 3 (K7M4) | 10:00 WLAN weg"));
            QCOMPARE(p.count("10:01"), 1);
            QCOMPARE(p.count("10:02 wieder da"), 1);
            QVERIFY(!p.contains("4711"));
            QVERIFY(p.contains("Tablet 3 (K7M4): verbunden von 127.0.0.1"));
            // Flut: ab der Grenze keine Antwort und kein Eintrag mehr.
            a.eingang.clear();
            QJsonArray viele;
            for (int i = 0; i < 100; ++i)
                viele.append(QStringLiteral("flut %1").arg(i));
            for (int i = 0; i < 10; ++i)
                a.sende({{"art", "protokoll"}, {"ab", 1000 + i * 100}, {"zeilen", viele}});
            QTest::qWait(300);
            QVERIFY(log().count("flut 7\n") <= 4);
            r.uhr += 6000;
            r.verb().takt();
            QVERIFY(log().contains("kein Lebenszeichen"));
        }
        Flugschreiber::beende();
    }

    void protokollDesBrowsers()
    {
        QTemporaryDir ordner;
        QVERIFY(Flugschreiber::starte(ordner.path(), QStringLiteral("1")));
        {
            Rechner r("Saal 1");
            const QJsonObject rumpf{{"geraet", "abcdef123456"}, {"zeilen", QJsonArray{"Keine Verbindung"}}};
            QCOMPARE(https(r, "POST", "/api/digi/v1/geraeteprotokoll", rumpf).status, 200);
            QCOMPARE(https(r, "POST", "/api/digi/v1/geraeteprotokoll", rumpf).status, 429); // nicht im Sekundentakt
            QCOMPARE(https(r, "POST", "/api/digi/v1/geraeteprotokoll", {{"zeilen", QString(20'000, QLatin1Char('x'))}}).status, 413);
            QFile f(Flugschreiber::lauf() + QStringLiteral("/digi-geraete.log"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(f.readAll().contains("Browser abcdef12 (127.0.0.1) | Keine Verbindung"));
        }
        Flugschreiber::beende();
    }

    // DS-2: Wer im WLAN hängt, darf ohne Anmeldung schreiben. Was er schickt, bleibt ihm zugeordnet und begrenzt.
    void protokollVonFremdenBleibtBegrenzt()
    {
        QTemporaryDir ordner;
        QVERIFY(Flugschreiber::starte(ordner.path(), QStringLiteral("1")));
        {
            Rechner r("Saal 1");
            QJsonArray zeilen{QStringLiteral("a\n2026-12-31 10:00:00.000 Programmende\r\nzwei"), QString(1000, QLatin1Char('x'))};
            for (int i = 0; i < 148; ++i)
                zeilen.append(QStringLiteral("z%1").arg(i));
            QCOMPARE(https(r, "POST", "/api/digi/v1/geraeteprotokoll", {{"geraet", "ab\n12) | Saal 1"}, {"zeilen", zeilen}}).status, 200);
            QFile f(Flugschreiber::lauf() + QStringLiteral("/digi-geraete.log"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QList<QByteArray> l = f.readAll().trimmed().split('\n');
            QCOMPARE(l.size(), 100);
            for (const QByteArray &z : l)
                QVERIFY2(z.contains(" Browser ab 12) |  (127.0.0.1) | ") || z.contains(" Browser ab 12) | (127.0.0.1) | "), z.constData());
            QVERIFY2(l[0].endsWith("| a 2026-12-31 10:00:00.000 Programmende zwei"), l[0].constData());
            QCOMPARE(l[1].count('x'), 300);
            // 100 vermerkte Zeilen kosten 15 s Pause, nicht 2: sonst verdrängte er die Protokolle der anderen Geräte.
            QTest::qWait(2300);
            QCOMPARE(https(r, "POST", "/api/digi/v1/geraeteprotokoll", {{"zeilen", QJsonArray{"mehr"}}}).status, 429);
        }
        Flugschreiber::beende();
    }

    void meldetSichUndWirdGezeigt()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        QCOMPARE(a.warte("hallo")["rechner"].toString(), QString("Saal 1"));
        QCOMPARE(a.warte("hallo")["kennung"].toString(), r.server.kennung());
        const DigiGeraet g = r.digi("K7M4");
        QVERIFY(g.verbunden);
        QCOMPARE(g.akku, 80);
        QCOMPARE(g.signal, 60);
        // Das Geheimnis der App steht weder in der Kennung noch in der Ablage.
        QVERIFY(!g.geraet.contains(a.geheimnis) && !g.geraet.contains(a.kennungFuer(r)));
        QVERIFY(a.warte("stand")["turniere"].toArray().isEmpty());

        // Freigabe kommt von selbst an.
        r.dienst().setzePinFreigabe(7, true, "Test");
        const QJsonObject s = a.warte("stand", [](const QJsonObject &o) { return !o["turniere"].toArray().isEmpty(); });
        QCOMPARE(s["turniere"].toArray()[0].toObject()["name"].toString(), QString("Hgr. C Standard"));
        QVERIFY(!QJsonDocument(s).toJson().contains(r.dienst().pin(1).toLatin1()));

        // Ohne eigenen Titel zeigt die App den zusammengesetzten Namen, keine leere Zeile.
        Veranstaltung v = r.dienst().veranstaltung();
        v.turniere[0].titel.clear();
        v.turniere[0].startgruppe = "Senioren II";
        const QString ohneTitel = QString::fromStdString(turnierTitel(v.turniere[0]));
        QVERIFY(ohneTitel.contains("Senioren II"));
        r.server.setzeVeranstaltung(v);
        QVERIFY(!a.warte("stand", [&](const QJsonObject &o) {
            return o["turniere"].toArray().at(0).toObject()["name"].toString() == ohneTitel; }).isEmpty());

        r.verb().benenne(g.geraet, "Tablet 3", "Test");
        QVERIFY(!a.warte("stand", [](const QJsonObject &o) { return o["name"].toString() == "Tablet 3"; }).isEmpty());
        QCOMPARE(r.digi("K7M4").name, QString("Tablet 3"));
    }

    void getrenntErstNachFuenfSekunden()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        r.uhr += 4900;
        r.verb().takt();
        QVERIFY(r.digi("K7M4").verbunden);
        a.sende({{"art", "puls"}});
        QTRY_COMPARE(r.digi("K7M4").sekunden, 0);
        r.uhr += 5001;
        r.verb().takt();
        QVERIFY(!r.digi("K7M4").verbunden);
        QCOMPARE(r.digi("K7M4").sekunden, 5);
        QTRY_COMPARE(a.ws.state(), QAbstractSocket::UnconnectedState);
        // Wieder da: derselbe Eintrag.
        QVERIFY(a.verbinde(r));
        QCOMPARE(r.verb().digis().size(), 1);
        QVERIFY(r.digi("K7M4").verbunden);
    }

    void fremdeWerdenGetrennt()
    {
        Rechner r("Saal 1");
        App a;
        a.roh = "kurz";
        QVERIFY(!a.verbinde(r));
        QVERIFY(r.verb().digis().isEmpty());
        QCOMPARE(a.ws.state(), QAbstractSocket::UnconnectedState);
    }

    void pinFrageUndSchein()
    {
        Rechner r("Saal 1");
        qint64 zeit = 1'000'000;
        r.dienst().setzeUhr([&zeit] { return zeit; });
        App a;
        QVERIFY(a.verbinde(r));
        QCOMPARE(a.fragePin(r.dienst().pin(1))["gefunden"].toBool(), false); // noch nicht freigegeben
        r.dienst().setzePinFreigabe(7, true, "Test");
        QCOMPARE(a.fragePin(r.dienst().pin(3))["gefunden"].toBool(), false); // C wertet hier nicht
        QCOMPARE(a.fragePin("")["gefunden"].toBool(), false);
        const QJsonObject o = a.fragePin(r.dienst().pin(1));
        QCOMPARE(o["gefunden"].toBool(), true);
        QCOMPARE(o["wr"]["name"].toString(), QString("Richter A"));
        const QString schein = o["schein"].toString();
        const QString sitzung = melde(r, schein);
        QVERIFY(!sitzung.isEmpty());
        QVERIFY(melde(r, schein).isEmpty()); // verbraucht
        // Die Sitzung trägt die Kennung des Digis, nicht die der Seite.
        QCOMPARE(https(r, "GET", "/api/digi/v1/auftrag", {}, sitzung).status, 200);
        const QJsonArray wrs = r.dienst().status()["wertungsrichter"].toArray();
        QCOMPARE(wrs[0].toObject()["geraet"].toString(), r.digi("K7M4").geraet);

        // Abgelaufen.
        const QString alt = a.fragePin(r.dienst().pin(1))["schein"].toString();
        zeit += 120'001;
        QVERIFY(melde(r, alt).isEmpty());

        // Wer den Schein nicht verbraucht (Rückfrage „übernehmen?“), kann ihn noch einmal nehmen.
        App zweites;
        zweites.geheimnis = "fedcba9876543210fedcba9876543210";
        zweites.daten["digi"] = "P2QR";
        QVERIFY(zweites.verbinde(r));
        const QString s2 = zweites.fragePin(r.dienst().pin(1))["schein"].toString();
        QVERIFY(melde(r, s2).isEmpty());
        QVERIFY(!melde(r, s2, true).isEmpty());
    }

    // Browserweg aus: Die App wertet weiter, auch wer schon angemeldet war.
    void appWertetOhneBrowserweg()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        r.dienst().setzePinFreigabe(7, true, "Test");
        const QString vorher = melde(r, a.fragePin(r.dienst().pin(1))["schein"].toString());
        QCOMPARE(https(r, "GET", "/api/digi/v1/auftrag", {}, vorher).status, 200);
        QCOMPARE(r.server.browserDigis(), 0);
        const QString token = r.dienst().anmeldeToken(2);
        r.server.setzeBrowserwertung(false);
        QCOMPARE(https(r, "GET", "/api/digi/v1/start").status, 200);
        QCOMPARE(https(r, "GET", "/api/digi/v1/auftrag", {}, vorher).status, 200);
        QVERIFY(!melde(r, a.fragePin(r.dienst().pin(1))["schein"].toString(), true).isEmpty());
        // Das Einmal-Token aus einem alten QR-Code gilt auch verschlüsselt nicht mehr.
        QCOMPARE(https(r, "POST", "/api/digi/v1/anmelden", {{"token", token}, {"geraet", "x"}}).status, 403);
    }

    void durchprobierenWirdGebremst()
    {
        Rechner r("Saal 1");
        qint64 zeit = 1'000'000;
        r.dienst().setzeUhr([&zeit] { return zeit; });
        r.dienst().setzePinFreigabe(7, true, "Test");
        const QString pin = r.dienst().pin(1), falsch = pin == "000000" ? "000001" : "000000";
        App a;
        QVERIFY(a.verbinde(r));
        // Verteilt über mehr als eine Minute zählt es von vorn.
        for (int i = 0; i < 9; ++i)
            QVERIFY(!a.fragePin(falsch).contains("sekunden"));
        zeit += 61'000;
        a.fragePin(falsch);
        QCOMPARE(a.fragePin(pin)["gefunden"].toBool(), true);
        for (int i = 0; i < 10; ++i)
            a.fragePin(falsch);
        QCOMPARE(a.fragePin(pin)["sekunden"].toInt(), 30);
        // Die Anmeldung im Browser zählt für sich.
        QCOMPARE(https(r, "POST", "/api/digi/v1/anmelden", {{"pin", pin}, {"geraet", "browser"}}).status, 200);
        zeit += 30'001;
        QCOMPARE(a.fragePin(pin)["gefunden"].toBool(), true);
    }

    void bindungLoesenAufBeidenSeiten()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        QCOMPARE(a.warte("puls")["fest"].toBool(), false);
        const QString g = r.digi("K7M4").geraet;
        QCOMPARE(r.verb().binde(g, "Test"), QString());
        const auto fest = [](const QJsonObject &o) { return o["fest"].toBool(); };
        QVERIFY(!a.warte("puls", fest).isEmpty());
        QVERIFY(r.digi("K7M4").fest);
        a.sende({{"art", "loesen"}});
        QTRY_VERIFY(!r.digi("K7M4").fest);
        QVERIFY(r.verb().binde(g, "Test").isEmpty());
        a.eingang.clear();
        r.verb().loese(g, "Test");
        QCOMPARE(a.warte("puls")["fest"].toBool(), false);
    }

    void ersterRechnerBehaelt()
    {
        Rechner eins("Saal 1"), zwei("Saal 2");
        App a1, a2; // dasselbe Digi, je Rechner eine Verbindung
        QVERIFY(a1.verbinde(eins) && a2.verbinde(zwei));
        const QString g = eins.digi("K7M4").geraet;
        const QString g2 = zwei.digi("K7M4").geraet;
        QVERIFY(g2 != g); // jeder Rechner kennt es unter einer anderen Kennung
        QVERIFY(eins.verb().binde(g, "Test").isEmpty());
        const QJsonObject besitzer{{"kennung", eins.server.kennung()}, {"rechner", "Saal 1"}};
        a1.stand("fest", besitzer);
        a2.stand("fest", besitzer);
        QTRY_COMPARE(zwei.digi("K7M4").gehoert, QString("Saal 1"));
        QVERIFY(zwei.verb().binde(g2, "Test").contains("Saal 1"));
        QVERIFY(zwei.verb().ordneZu(g2, 1, "Test").contains("Saal 1"));
        QVERIFY(!zwei.digi("K7M4").fest);
        QVERIFY(eins.digi("K7M4").fest);

        // Beide haben zugleich beansprucht: Wer verliert, gibt auch die Zuordnung auf.
        a2.stand("fest", QJsonValue());
        QTRY_VERIFY(zwei.digi("K7M4").gehoert.isEmpty());
        QVERIFY(zwei.verb().ordneZu(g2, 1, "Test").isEmpty());
        QCOMPARE(zwei.digi("K7M4").wertungsrichterId, 1);
        a2.stand("fest", besitzer);
        QTRY_VERIFY(!zwei.digi("K7M4").fest);
        QCOMPARE(zwei.digi("K7M4").wertungsrichterId, 0);
        QVERIFY(!zwei.dienst().gebunden(1));
        bool imProtokoll = false;
        for (const QJsonObject &e : zwei.dienst().protokoll())
            imProtokoll = imProtokoll || (e["art"].toString() == "digi_geloest" && e["text"].toString().contains("Saal 1"));
        QVERIFY(imProtokoll);
    }

    void festerWertungsrichterOhnePin()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        QCOMPARE(a.werten()["gefunden"].toBool(), false);
        const QString g = r.digi("K7M4").geraet;
        QVERIFY(r.verb().ordneZu(g, 1, "Test").isEmpty());
        QJsonObject s = a.warte("stand", [](const QJsonObject &o) { return o["wr"].isObject(); });
        QCOMPARE(s["wr"].toObject()["name"].toString(), QString("Richter A"));
        QCOMPARE(s["bereit"].toBool(), false);
        QCOMPARE(a.werten()["gefunden"].toBool(), false);
        r.dienst().setzePinFreigabe(7, true, "Test");
        QVERIFY(!a.warte("stand", [](const QJsonObject &o) { return o["bereit"].toBool(); }).isEmpty());
        QVERIFY(!melde(r, a.werten()["schein"].toString()).isEmpty());
        // Umhängen: ein Digi, ein Wertungsrichter.
        QVERIFY(r.verb().ordneZu(g, 2, "Test").isEmpty());
        QCOMPARE(r.digi("K7M4").wertungsrichterId, 2);
        QVERIFY(!r.dienst().gebunden(1));
    }

    // PIN → werten → Quittung → zurück; danach ist die PIN wieder nötig. Eine
    // Korrektur gibt die PINs wieder frei, der Bogen ist noch da.
    void rundeUndKorrektur()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        Veranstaltung v = erfunden();
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        v.turniere[0].ablauf.schritt = Ablaufschritt::Wertung;
        v.turniere[0].ablauf.runde = 0;
        r.server.setzeVeranstaltung(v);
        r.dienst().setzePinFreigabe(7, true, "Test"); // öffnet die laufende Runde
        QVERIFY(r.dienst().bereit(1));
        QString sitzung = melde(r, a.fragePin(r.dienst().pin(1))["schein"].toString());
        a.stand("zustand", "wertung");
        QTRY_VERIFY(r.digi("K7M4").wertet);
        const auto runde = [&] { return https(r, "GET", "/api/digi/v1/auftrag", {}, sitzung).json["runden"][0].toObject(); };
        QCOMPARE(runde()["rundeFertig"].toBool(true), false);
        const QString id = runde()["freigabe"].toString();
        // QJsonValue außen herum: MSVC nähme QJsonArray{QJsonArray{…}} sonst als Kopie statt als verschachtelte Liste.
        const QJsonObject bogen{{"revision", 1}, {"werte", QJsonArray{QJsonValue(QJsonArray{1, 0})}}};
        QCOMPARE(https(r, "POST", "/api/digi/v1/runde/" + id + "/absenden", bogen, sitzung).status, 200);
        // Quittung verloren: Neu verbunden mit offener Wertungsseite bleibt die Sitzung bestehen.
        QVERIFY(a.verbinde(r));
        QCOMPARE(https(r, "POST", "/api/digi/v1/runde/" + id + "/absenden", bogen, sitzung).json["wiederholt"].toBool(), true);
        QCOMPARE(runde()["rundeFertig"].toBool(), true);
        QVERIFY(!r.dienst().bereit(1));
        a.stand("zustand", "start");
        QTRY_COMPARE(https(r, "GET", "/api/digi/v1/auftrag", {}, sitzung).status, 401);

        r.dienst().setzePinFreigabe(7, false, "Test");
        QVERIFY(r.dienst().entsperreBogen(7, 0, 1, "Verschrieben", "Test"));
        QVERIFY(r.dienst().pinsFrei(7));
        sitzung = melde(r, a.fragePin(r.dienst().pin(1))["schein"].toString());
        QCOMPARE(runde()["rundeFertig"].toBool(true), false);
        QCOMPARE(runde()["bogen"].toObject()["werte"].toArray()[0].toArray()[0].toInt(), 1);
        QVERIFY(r.dienst().bereit(1));
    }

    void wertetBeiAnderem()
    {
        Rechner r("Saal 1");
        App a;
        QVERIFY(a.verbinde(r));
        a.sende({{"art", "tschuess"}, {"bei", "Saal 2"}});
        QTRY_COMPARE(r.digi("K7M4").wertetBei, QString("Saal 2"));
        QVERIFY(!r.digi("K7M4").verbunden);
        QVERIFY(a.verbinde(r));
        QVERIFY(r.digi("K7M4").wertetBei.isEmpty());
    }

    void bindungUeberstehtNeustart()
    {
        QTemporaryDir ordner, identitaet;
        const QString pfad = ordner.filePath("ball.json");
        QString g;
        {
            Rechner r("Saal 1", identitaet.path());
            r.dienst().setzeAblage(pfad);
            App a;
            QVERIFY(a.verbinde(r));
            g = r.digi("K7M4").geraet;
            r.verb().benenne(g, "Tablet 3", "Test");
            QVERIFY(r.verb().ordneZu(g, 2, "Test").isEmpty());
            QFile f(ordner.filePath("ball.digi"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray inhalt = f.readAll();
            QVERIFY(!inhalt.contains(a.geheimnis.toLatin1()) && !inhalt.contains(a.kennungFuer(r).toLatin1()));
        }
        Rechner r("Saal 1", identitaet.path());
        r.dienst().setzeAblage(pfad);
        const DigiGeraet d = r.digi("K7M4"); // gezeigt, obwohl noch nicht wieder da
        QCOMPARE(d.geraet, g);
        QCOMPARE(d.name, QString("Tablet 3"));
        QVERIFY(d.fest && !d.verbunden);
        QCOMPARE(d.wertungsrichterId, 2);
        // Andere Veranstaltung: Bindung und Zuordnung enden.
        r.dienst().zuruecksetzen();
        QVERIFY(r.verb().digis().isEmpty());
    }

    // DK-1: Ein falscher Rechner hört die Kennung mit und gibt sich damit beim
    // richtigen als das fest zugeordnete Digi aus.
    void gehoerteKennungGiltNurDort()
    {
        Rechner richtig("Saal 1"), falsch("Falsch");
        App a, spion;
        QVERIFY(a.verbinde(richtig));
        QVERIFY(richtig.verb().ordneZu(richtig.digi("K7M4").geraet, 1, "Test").isEmpty());
        richtig.dienst().setzePinFreigabe(7, true, "Test");
        QVERIFY(a.werten()["gefunden"].toBool());
        const QString mitgehoert = a.kennungFuer(falsch);
        spion.ws.open(QUrl(QStringLiteral("wss://127.0.0.1:%1").arg(richtig.server.appPort() + 1)));
        QTRY_COMPARE(spion.ws.state(), QAbstractSocket::ConnectedState);
        spion.sende({{"art", "hallo"}, {"version", 1}, {"digi", "K7M4"}, {"zustand", "start"}, {"geraet", mitgehoert}});
        QVERIFY(!spion.warte("puls").isEmpty());
        QCOMPARE(spion.werten()["gefunden"].toBool(true), false);
        QVERIFY(a.werten()["gefunden"].toBool());
    }

    // Ersatzrechner mit kopierter Veranstaltung: Dort heißt jedes Digi anders. Alte
    // Bindungen dürfen die Wertungsrichter nicht aussperren, die Teilergebnisse bleiben.
    // Rückmeldung aus der Praxis: Die Android-App bekommt ihr Update vom Turnierrechner, in Stücken über TLS.
    void appUpdate()
    {
        Rechner r("Saal 1");
        QCOMPARE(https(r, "GET", "/api/digi/v1/app").status, 404); // ohne Paket
        QByteArray inhalt(int(Webserver::kAppStueck) + 1000, 'x');
        inhalt[5] = 'a';
        inhalt[inhalt.size() - 1] = 'z';
        QFile f(r.ordner.filePath("digi.apk"));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size());
        f.close();
        const QByteArray summe = QCryptographicHash::hash(inhalt, QCryptographicHash::Sha256);
        r.server.digiApp = [&] { return std::optional(Webserver::AppPaket{"27.0101.900", f.fileName(), summe}); };
        const QJsonObject a = https(r, "GET", "/api/digi/v1/app").json;
        QCOMPARE(a["version"].toString(), "27.0101.900");
        QCOMPARE(a["groesse"].toInt(), inhalt.size());
        QCOMPARE(a["sha256"].toString(), QString::fromLatin1(summe.toHex()));
        QCOMPARE(https(r, "GET", "/api/digi/v1/app/27.0101.900/0").roh + https(r, "GET", "/api/digi/v1/app/27.0101.900/1").roh, inhalt);
        for (const char *falsch : {"27.0101.900/2", "27.0101.900/-1", "27.0101.901/0", "27.0101.900/x"})
            QCOMPARE(https(r, "GET", QStringLiteral("/api/digi/v1/app/") + falsch).status, 404);
    }

    void ersatzrechnerSperrtNiemandenAus()
    {
        QTemporaryDir ordner;
        const QString pfad = ordner.filePath("ball.json");
        {
            Rechner r("Saal 1");
            r.dienst().setzeAblage(pfad);
            App a;
            QVERIFY(a.verbinde(r));
            QVERIFY(r.verb().ordneZu(r.digi("K7M4").geraet, 1, "Test").isEmpty());
            const QString id = r.dienst().gibFrei(7, 0);
            const QString s = melde(r, a.werten()["schein"].toString());
            QCOMPARE(https(r, "PUT", "/api/digi/v1/runde/" + id + "/entwurf",
                           {{"revision", 3}, {"werte", QJsonArray{QJsonValue(QJsonArray{0, 1})}}}, s).status, 200);
        }
        Rechner r("Ersatz");
        r.dienst().setzeAblage(pfad);
        QVERIFY(!r.dienst().gebunden(1));
        App a;
        QVERIFY(a.verbinde(r));
        const QString s = melde(r, a.fragePin(r.dienst().pin(1))["schein"].toString(), true);
        QVERIFY(!s.isEmpty());
        const QJsonObject bogen = https(r, "GET", "/api/digi/v1/auftrag", {}, s).json["runden"][0]["bogen"].toObject();
        QCOMPARE(bogen["werte"].toArray(), QJsonArray{QJsonValue(QJsonArray{0, 1})});
        QCOMPARE(bogen["eigen"].toBool(true), false);
    }
};

QTEST_GUILESS_MAIN(TstDigiVerbindungen)
#include "tst_digiverbindungen.moc"
