// Test des eingebauten Webservers gegen einen lokal gestarteten Server.
#include "testregelwerk.h"

#include "kern/ajs.h"
#include "kern/skating.h"
#include "server/leitungsdaten.h"
#include "server/webserver.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTest>
#include <QWebSocket>

#include <memory>
#include <vector>

using namespace tz;

namespace {

Meldung paar(Veranstaltung &v, int nr, const char *v1, const char *n1, const char *v2, const char *n2,
             const char *verein)
{
    Starter s;
    s.id = static_cast<int>(v.starter.size()) + 1;
    s.partner.vorname = v1;
    s.partner.nachname = n1;
    s.partnerin.vorname = v2;
    s.partnerin.nachname = n2;
    s.verein.name = verein;
    s.verein.ltv = "TBW";
    v.starter.push_back(s);
    Meldung m;
    m.starterId = s.id;
    m.startnummer = nr;
    return m;
}

// Drei Paare, zwei Tänze, drei Wertungsrichter: wertungen[tanz][starter][wr].
std::vector<TanzWertungen> wertungen()
{
    return {{{1, 1, 2}, {2, 3, 1}, {3, 2, 3}}, {{1, 2, 1}, {2, 1, 2}, {3, 3, 3}}};
}

Veranstaltung erfunden()
{
    Veranstaltung v;
    Turnier t;
    t.id = 1;
    t.titel = "Hgr. D Standard";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    // Wertungsrichter gehören zur Runde: das öffentliche Ergebnis rechnet seit
    // Engine-Schritt 2 über den Baustein der Runde (wie Druck und HTML), der die
    // Zahl der Wertungen je Paar gegen das Wertungsgericht prüft.
    t.wertungsrichterIds = {1, 2, 3};
    t.meldungen = {paar(v, 11, "Max", "Muster", "Erika", "Beispiel", "TC Rot-Weiß"),
                   paar(v, 12, "Jan", "Test", "Eva", "Probe", "TSC Blau"),
                   paar(v, 13, "Tom", "Demo", "Lea", "Muster", "TG Grün")};
    Runde r;
    r.art = Rundenart::Endrunde;
    r.startnummern = {11, 12, 13};
    r.wertungen = wertungen();
    t.runden = {r};
    Turnier leer;
    leer.id = 2;
    leer.titel = "Ohne Endrunde";
    Turnier halb = t;
    halb.id = 3;
    halb.runden[0].wertungen[1][2] = {0, 0, 0}; // noch nicht eingegeben
    v.titel = "Testturnier";
    v.turniere = {t, leer, halb};
    return v;
}

} // namespace

class TstServer : public QObject {
    Q_OBJECT
private:
    Webserver m_server;
    QNetworkAccessManager m_netz;
    quint16 m_port = 0;

    struct Antwort {
        int status = 0;
        QByteArray inhalt;
        QString typ;
        QString nosniff;
    };

    Antwort hole(const QString &pfad)
    {
        QNetworkReply *r = m_netz.get(QNetworkRequest(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_port).arg(pfad))));
        QSignalSpy fertig(r, &QNetworkReply::finished);
        if (!fertig.wait(5000))
            qFatal("Zeitüberschreitung bei %s", qPrintable(pfad));
        Antwort a{r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), r->readAll(),
                  r->header(QNetworkRequest::ContentTypeHeader).toString(),
                  QString::fromLatin1(r->rawHeader("X-Content-Type-Options"))};
        r->deleteLater();
        return a;
    }

private slots:
    void initTestCase()
    {
        // Freien Port suchen, bei dem auch Port + 1 frei ist.
        for (int versuch = 0; versuch < 20 && !m_port; ++versuch) {
            QTcpServer probe;
            if (!probe.listen(QHostAddress::LocalHost, 0))
                continue;
            const quint16 p = probe.serverPort();
            probe.close();
            if (m_server.starte(p))
                m_port = p;
        }
        QVERIFY(m_port != 0);
        m_server.setzeVeranstaltung(erfunden());
    }

    // Der eigene Server lauscht auch dann am Rechner selbst, wenn ein (hier
    // nicht erreichbarer) SOCKS-Proxy eingestellt ist.
    void lauschtOhneProxy()
    {
        const QNetworkProxy vorher = QNetworkProxy::applicationProxy();
        const bool system = QNetworkProxyFactory::usesSystemConfiguration();
        const auto zurueck = qScopeGuard([&] {
            QNetworkProxy::setApplicationProxy(vorher);
            QNetworkProxyFactory::setUseSystemConfiguration(system);
        });
        QNetworkProxy::setApplicationProxy({QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), 1});
        Webserver s;
        bool ok = false;
        for (int versuch = 0; versuch < 20 && !ok; ++versuch) {
            QTcpServer probe; // Loopback: Qt umgeht den Proxy hier selbst
            if (probe.listen(QHostAddress::LocalHost, 0)) {
                const quint16 p = probe.serverPort();
                probe.close();
                ok = s.starte(p);
            }
        }
        QVERIFY(ok);
    }

    void veranstaltung()
    {
        const Antwort a = hole("/api/veranstaltung");
        QCOMPARE(a.status, 200);
        QVERIFY(a.typ.startsWith("application/json"));
        QCOMPARE(a.nosniff, QString("nosniff"));
        const QJsonObject o = QJsonDocument::fromJson(a.inhalt).object();
        QCOMPARE(o["titel"].toString(), QString("Testturnier"));
        QCOMPARE(o["turniere"].toArray().size(), 3);
    }

    void info()
    {
        const QJsonObject o = QJsonDocument::fromJson(hole("/api/info").inhalt).object();
        QCOMPARE(o["websocketPort"].toInt(), int(m_port) + 1);
    }

    void ergebnis()
    {
        const Antwort a = hole("/api/turnier/1/ergebnis");
        QCOMPARE(a.status, 200);
        const QJsonObject o = QJsonDocument::fromJson(a.inhalt).object();
        QVERIFY(o["vollstaendig"].toBool());
        QCOMPARE(o["taenze"].toArray().size(), 2);

        const Endergebnis erwartet = werteEndrunde(wertungen());
        const QJsonArray starter = o["starter"].toArray();
        QCOMPARE(starter.size(), 3);
        double letzterPlatz = 0;
        for (const QJsonValue &w : starter) {
            const QJsonObject s = w.toObject();
            const int index = s["startnummer"].toInt() - 11;
            const Endplatz &e = erwartet.plaetze[index];
            QCOMPARE(s["platz"].toDouble(), e.platz);
            QCOMPARE(s["summe"].toDouble(), e.summe);
            QCOMPARE(s["regel"].toInt(), e.regel);
            QCOMPARE(s["geteilt"].toBool(), e.geteilt);
            QCOMPARE(s["tanzplaetze"].toArray().size(), 2);
            QCOMPARE(s["tanzplaetze"].toArray()[0].toDouble(), erwartet.tanzplaetze[0][index]);
            QVERIFY(s["platz"].toDouble() >= letzterPlatz); // sortiert nach Platz
            letzterPlatz = s["platz"].toDouble();
        }
        const QJsonObject erster = starter[0].toObject();
        QCOMPARE(erster["startnummer"].toInt(), 11);
        QCOMPARE(erster["namen"].toString(), QString("Max Muster / Erika Beispiel"));
        QCOMPARE(erster["verein"].toString(), QString("TC Rot-Weiß"));
    }

    void ergebnisLeerUndUnvollstaendig()
    {
        for (const char *pfad : {"/api/turnier/2/ergebnis", "/api/turnier/3/ergebnis"}) {
            const Antwort a = hole(pfad);
            QCOMPARE(a.status, 200);
            const QJsonObject o = QJsonDocument::fromJson(a.inhalt).object();
            QVERIFY(!o["vollstaendig"].toBool());
            QVERIFY(o["starter"].toArray().isEmpty());
        }
    }

    static QJsonArray platztexte(const QJsonObject &o)
    {
        QJsonArray a;
        for (const QJsonValue &s : o["starter"].toArray())
            a.append(QJsonArray{s["startnummer"], s["platzText"]});
        return a;
    }

    // Absolute Wertung: Punkte statt Tanzplätze, erst nach dem Abschluss.
    void ergebnisAbsoluteWertung()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF Open";
        t.wertungsrichterIds.clear();
        Runde r;
        r.art = Rundenart::Endrunde;
        r.verfahren = Wertungsverfahren::Ajs;
        r.startnummern = {11, 12, 13};
        r.ajs.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajsWeitere.front(); // AJS 3.0
        r.ajs.toleranz = 150;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        r.ajs.gruppen.resize(2);
        for (int id = 1; id <= 10; ++id) {
            t.wertungsrichterIds.push_back(id);
            r.ajs.gruppen[static_cast<std::size_t>((id - 1) % 2)].push_back(id);
            for (int tanz = 0; tanz < 2; ++tanz)
                for (int nr : r.startnummern)
                    setzeAjsWertung(r.ajs, tanz, nr, id, 600 + 50 * (nr - 10));
        }
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(oeffentlichesErgebnis(v, t)["starter"].toArray().isEmpty());
        QVERIFY(!oeffentlichesErgebnis(v, t)["vollstaendig"].toBool());

        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const QJsonObject o = oeffentlichesErgebnis(v, t);
        QVERIFY(o["vollstaendig"].toBool());
        QCOMPARE(o["art"].toString(), QString("absolut"));
        QCOMPARE(platztexte(o), (QJsonArray{QJsonArray{13, "1."}, QJsonArray{12, "2."}, QJsonArray{11, "3."}}));
        const AjsAuswertung a = werteAjsRunde(t, t.runden[0]);
        const QJsonObject erster = o["starter"].toArray()[0].toObject();
        QCOMPARE(erster["punkte"].toString(), QString::fromStdString(ajsPunkteText(a.paare[2].gesamt)));
        QCOMPARE(erster["tanzpunkte"].toArray().size(), 2);
        QVERIFY(!erster.contains("tanzplaetze")); // keine Skating-Zahlen
        QVERIFY(!erster.contains("wertungen"));

        // Tablet: als Auswahlrunde ein Zwischenstand mit Punkten statt Kreuzen.
        Turnier halb = t;
        halb.ablauf.zustand = Ablaufzustand::Laeuft;
        halb.runden[0].art = Rundenart::Zwischenrunde;
        Runde fin;
        fin.art = Rundenart::Endrunde;
        fin.startnummern = {13, 12};
        halb.runden.push_back(fin);
        const QJsonObject z = leitungTeil(v, halb, QStringLiteral("zwischenstand"), 1);
        QVERIFY(z["absolut"].toBool());
        QCOMPARE(z["qualifiziert"].toArray().size(), 2);
        QCOMPARE(z["qualifiziert"].toArray()[1].toObject()["kreuze"], erster["punkte"]);
        QCOMPARE(z["ausgeschieden"].toArray()[0].toObject()["platz"].toString(), QString("3."));

        // AJS 24 zählt Kreuze: zwei verlangt, zehn Wertungsrichter, zwei Tänze.
        AjsRunde &a24 = halb.runden[0].ajs;
        a24 = {};
        a24.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajs;
        a24.kriterien = 1;
        a24.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        a24.gruppen = {t.wertungsrichterIds};
        halb.runden[0].zuQualifizieren = 2;
        for (int id : t.wertungsrichterIds)
            for (int tanz = 0; tanz < 2; ++tanz)
                for (int nr : {11, 12, 13})
                    setzeAjsWerte(a24, tanz, nr, id, {600 + 50 * (nr - 10)});
        const QJsonObject k = leitungTeil(v, halb, QStringLiteral("zwischenstand"), 1);
        QVERIFY(!k.contains("absolut"));
        QCOMPARE(k["qualifiziert"].toArray()[0].toObject()["kreuze"], QJsonValue(20));
        QCOMPARE(k["ausgeschieden"].toArray()[0].toObject()["kreuze"], QJsonValue(0));

        // Disqualifiziert (WDSF): Letzter der Runde mit „D“.
        t.runden[0].ausfaelle.push_back({13, 1, Ausfallart::Disqualifikation, false, "erfunden"});
        const QJsonObject dq = oeffentlichesErgebnis(v, t);
        QCOMPARE(platztexte(dq), (QJsonArray{QJsonArray{12, "1."}, QJsonArray{11, "2."}, QJsonArray{13, "3. D"}}));
        QVERIFY(dq["starter"].toArray()[2].toObject()["disqualifiziert"].toBool());
        QVERIFY(!dq["starter"].toArray()[2].toObject().contains("punkte")); // verrieten den Tanz
        QVERIFY(!dq["starter"].toArray()[2].toObject().contains("tanzpunkte"));
        QVERIFY(!QJsonDocument(dq).toJson().contains("erfunden")); // Begründung bleibt intern
    }

    // Prüfrunde 2026-12-31, MP-1: Im Finale nach AJS 24 zählen Plätze (Skating). Saalmonitor und Webseite zeigten überall
    // „0“ Punkte.
    void ergebnisAjs24ImFinale()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        t.turnierform = "WDSF Open";
        t.wertungsrichterIds = {1, 2, 3};
        Runde r;
        r.art = Rundenart::Endrunde;
        r.verfahren = Wertungsverfahren::Ajs;
        r.startnummern = {11, 12, 13};
        r.ajs.regeln = findeRegelwerk(Verband::WDSF, "2027")->regeln.ajs;
        r.ajs.kriterien = 1;
        r.ajs.tanzarten = {AjsTanzart::Gruppe, AjsTanzart::Gruppe};
        r.ajs.gruppen = {t.wertungsrichterIds};
        for (int id : t.wertungsrichterIds)
            for (int tanz = 0; tanz < 2; ++tanz)
                for (int nr : r.startnummern)
                    setzeAjsWerte(r.ajs, tanz, nr, id, {600 + 50 * (nr - 10)});
        t.runden = {r};
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const QJsonObject o = oeffentlichesErgebnis(v, t);
        QVERIFY(o["vollstaendig"].toBool());
        QCOMPARE(o["art"].toString(), QString("skating"));
        QCOMPARE(platztexte(o), (QJsonArray{QJsonArray{13, "1."}, QJsonArray{12, "2."}, QJsonArray{11, "3."}}));
        const QJsonArray starter = o["starter"].toArray();
        for (int i = 0; i < 3; ++i) {
            const QJsonObject z = starter[i].toObject();
            QVERIFY(!z.contains("punkte") && !z.contains("tanzpunkte"));
            QCOMPARE(z["tanzplaetze"].toArray(), (QJsonArray{i + 1, i + 1}));
            QCOMPARE(z["summe"].toDouble(), 2.0 * (i + 1));
        }
        // Vor der Endrunde zurückgezogen: letzter Platz, aber keine Tanzplätze.
        {
            Veranstaltung w = v;
            w.turniere[0].runden[0].ausfaelle.push_back({13, 0, Ausfallart::Aufgabe, false, "", {}});
            const QJsonObject letzter = oeffentlichesErgebnis(w, w.turniere[0])["starter"].toArray()[2].toObject();
            QCOMPARE(letzter["startnummer"].toInt(), 13);
            QVERIFY(!letzter.contains("tanzplaetze") && !letzter.contains("summe"));
            // Dasselbe am Tablet der Turnierleitung; die Punkte sind dort die Summe der Tanzplätze.
            const QJsonObject tablet = leitungTeil(w, w.turniere[0], QStringLiteral("wertung"), 0);
            QCOMPARE(tablet["einheit"].toString(), QString("plaetze"));
            QJsonArray zeilen;
            for (const QJsonValue &z : tablet["zeilen"].toArray())
                zeilen.append(QJsonArray{z["startnummer"], z["punkte"], z["platz"]});
            QCOMPARE(zeilen, (QJsonArray{QJsonArray{12, "2", "1."}, QJsonArray{11, "4", "2."}, QJsonArray{13, "", "3."}}));
        }
        // Disqualifiziert: ohne Tanzplätze, sonst sähe man den Tanz.
        t.runden[0].ausfaelle.push_back({13, 1, Ausfallart::Disqualifikation, false, "erfunden"});
        const QJsonObject dq = oeffentlichesErgebnis(v, t)["starter"].toArray()[2].toObject();
        QVERIFY(dq["disqualifiziert"].toBool() && !dq.contains("tanzplaetze") && !dq.contains("summe"));
    }

    // Erst nach dem Abschluss, auch wenn alles gewertet ist; dann nur die Paare der Endrunde. Tänze ohne Kurzzeichen behalten ihren Namen.
    void ergebnisNurDerEndrunde()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        t.meldungen.push_back(paar(v, 14, "Kim", "Vier", "Lou", "Vier", "TC Vier"));
        t.taenze = {"Langsamer Walzer", "Fantasietanz"};
        Runde vor;
        vor.art = Rundenart::Vorrunde;
        vor.zuQualifizieren = 3;
        vor.startnummern = {11, 12, 13, 14};
        vor.schnitt = 3;
        for (int tanz = 0; tanz < 2; ++tanz)
            vor.wertungen.push_back({{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {0, 0, 0}});
        vor.erfassteZettel = {1, 2, 3};
        t.runden.insert(t.runden.begin(), vor);
        t.ablauf.runde = 1;
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        const QJsonObject vorher = oeffentlichesErgebnis(v, t);
        QVERIFY(!vorher["vollstaendig"].toBool() && vorher["starter"].toArray().isEmpty() && vorher["taenze"].toArray().isEmpty());
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const QJsonObject o = oeffentlichesErgebnis(v, t);
        QCOMPARE(platztexte(o), (QJsonArray{QJsonArray{11, "1."}, QJsonArray{12, "2."}, QJsonArray{13, "3."}}));
        QCOMPARE(o["taenzeKurz"].toArray(), (QJsonArray{"LW", "Fantasietanz"}));
        t.runden[1].wertungen[1][2] = {0, 0, 0}; // abgeschlossen, aber unvollständig
        QVERIFY(oeffentlichesErgebnis(v, t)["starter"].toArray().isEmpty());
    }

    // DTV: ohne Platz ans Ende, die Plätze der übrigen bleiben (C 19.1).
    void ergebnisMitDisqualifikation()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        t.runden[0].wertungen[1] = {{1, 2, 1}, {3, 3, 3}, {2, 1, 2}}; // ab dem zweiten Tanz Letzter
        t.runden[0].ausfaelle.push_back({12, 1, Ausfallart::Disqualifikation, false, "erfunden"});
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(oeffentlichesErgebnis(v, t)["starter"].toArray().isEmpty());
        t.ablauf.zustand = Ablaufzustand::Abgeschlossen;
        const QJsonObject o = oeffentlichesErgebnis(v, t);
        QVERIFY(o["vollstaendig"].toBool());
        QCOMPARE(o["starter"].toArray().size(), 3);
        const QJsonObject letzter = o["starter"].toArray()[2].toObject();
        QCOMPARE(letzter["startnummer"].toInt(), 12);
        QCOMPARE(letzter["platzText"].toString(), QString("D"));
        QVERIFY(!letzter.contains("platz"));
        QVERIFY(!QJsonDocument(o).toJson().contains("erfunden"));
    }

    void unbekannteId()
    {
        QCOMPARE(hole("/api/turnier/99/ergebnis").status, 404);
        QCOMPARE(hole("/api/turnier/abc/ergebnis").status, 404);
        QCOMPARE(hole("/api/gibtsnicht").status, 404);
    }

    void seiten()
    {
        for (const char *pfad : {"/", "/monitor", "/tablet"}) {
            const Antwort a = hole(pfad);
            QCOMPARE(a.status, 200);
            QVERIFY2(a.typ.startsWith("text/html"), pfad);
            QCOMPARE(a.nosniff, QString("nosniff"));
            QVERIFY(a.inhalt.contains("<!DOCTYPE html>"));
        }
        QVERIFY(hole("/app.js").typ.startsWith("text/javascript"));
        QVERIFY(hole("/app.css").typ.startsWith("text/css"));
        QVERIFY(!hole("/app.js").inhalt.contains("innerHTML"));
        for (const char *flagge : {"/flaggen/GER.png", "/flaggen/GBR.png"}) {
            QCOMPARE(hole(flagge).status, 200);
            QCOMPARE(hole(flagge).typ, QString("image/png"));
        }
    }

    void nurGet()
    {
        QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/api/veranstaltung").arg(m_port)));
        QNetworkReply *r = m_netz.post(req, QByteArray("x"));
        QSignalSpy fertig(r, &QNetworkReply::finished);
        QVERIFY(fertig.wait(5000));
        QVERIFY(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() >= 400);
        r->deleteLater();
    }

    void websocketMeldetAenderung()
    {
        QWebSocket ws;
        QSignalSpy offen(&ws, &QWebSocket::connected);
        ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(m_server.websocketPort())));
        QVERIFY(offen.wait(5000));
        QSignalSpy nachricht(&ws, &QWebSocket::textMessageReceived);
        m_server.setzeVeranstaltung(erfunden());
        QVERIFY(nachricht.wait(5000));
        QCOMPARE(nachricht.first().first().toString(), QString("{\"ereignis\":\"geaendert\"}"));
    }

    // Anzeigen sind ungekoppelt, jeder im Netz kann den Ereigniskanal öffnen. Ein Gerät darf nicht alle Deskriptoren belegen.
    void ereigniskanalHatGrenzen()
    {
        const QUrl url(QStringLiteral("ws://127.0.0.1:%1").arg(m_server.websocketPort()));
        std::vector<std::unique_ptr<QWebSocket>> offen;
        const auto oeffne = [&] { offen.emplace_back(std::make_unique<QWebSocket>())->open(url); };
        // Abgewiesene sind je nach Zeitpunkt kurz verbunden oder gar nicht: gezählt wird, was bleibt.
        const auto verbunden = [&] {
            return std::count_if(offen.cbegin(), offen.cend(), [](const auto &ws) { return ws->state() == QAbstractSocket::ConnectedState; });
        };
        for (int i = 1; i <= 128; ++i) {
            oeffne();
            QTRY_COMPARE_WITH_TIMEOUT(offen.back()->state(), QAbstractSocket::ConnectedState, 5000);
        }
        for (int i = 0; i < 20; ++i) {
            oeffne();
            QTRY_COMPARE_WITH_TIMEOUT(offen.back()->state(), QAbstractSocket::UnconnectedState, 5000);
        }
        QCOMPARE(verbunden(), 128); // je Adresse
        QSignalSpy nachricht(offen.front().get(), &QWebSocket::textMessageReceived);
        m_server.setzeVeranstaltung(erfunden());
        QVERIFY(nachricht.wait(5000)); // wer schon da war, bleibt
        // Eine frei gewordene Stelle ist wieder zu haben.
        offen.front()->close();
        QTRY_COMPARE_WITH_TIMEOUT(verbunden(), 127, 5000);
        QTest::qWait(200);
        oeffne();
        QTest::qWait(500);
        QCOMPARE(verbunden(), 128);
        // Mehr als ein paar Bytes nimmt der Server nicht an.
        offen.back()->sendTextMessage(QString(100000, u'x'));
        QTRY_COMPARE_WITH_TIMEOUT(verbunden(), 127, 5000);
    }

    void cleanupTestCase() { m_server.stoppe(); }
};

QTEST_GUILESS_MAIN(TstServer)
#include "tst_server.moc"
