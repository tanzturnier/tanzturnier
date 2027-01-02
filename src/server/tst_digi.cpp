// Tests der digitalen Wertung: Anmeldung, Rechte, Kreuz- und Endrunde über
// HTTP bis ins Modell, Warnungen, Sperre, Verbindung und Gerätestatus.
// Alle Namen sind erfunden.
#include "server/webserver.h"
#include "kern/solofinale.h"
#include "server/digidienst.h"
#include "server/digifilm.h"

#include "daten/regelwerkdatei.h"
#include "kern/ablauf.h"
#include "kern/auswertung.h"
#include "kern/engine.h"
#include "kern/stammdaten.h"
#include "kern/regelfassung.h"

#include <openssl/evp.h>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>
#include <QWebSocket>

using namespace tz;

namespace {

Wertungsrichter wr(int id, const char *kennung, const char *name)
{
    Wertungsrichter w;
    w.id = id;
    w.kennung = kennung;
    w.name = name;
    return w;
}

Veranstaltung erfunden()
{
    Veranstaltung v;
    v.titel = "Testball";
    v.wertungsrichter = {wr(1, "A", "Anna Probe"), wr(2, "B", "Bernd Beispiel"), wr(3, "C", "Clara Muster"),
                         wr(4, "D", "Dora Demo")};
    Turnier t;
    t.id = 7;
    t.titel = "Hgr. C Standard";
    t.taenze = {"Langsamer Walzer", "Quickstep"};
    t.wertungsrichterIds = {1, 2, 3};
    for (int nr = 11; nr <= 16; ++nr) {
        Starter s;
        s.id = nr;
        s.partner.vorname = "P";
        s.partner.nachname = std::to_string(nr);
        v.starter.push_back(s);
        Meldung m;
        m.starterId = nr;
        m.startnummer = nr;
        t.meldungen.push_back(m);
    }
    Runde vorrunde;
    vorrunde.art = Rundenart::Vorrunde;
    vorrunde.startnummern = {11, 12, 13, 14, 15, 16};
    vorrunde.zuQualifizieren = 3;
    vorrunde.eingabe = Eingabeweg::Digital;
    vorrunde.auslosung.herkunft = Losherkunft::VonHand;
    vorrunde.auslosung.gruppen = {{{11, 13, 15}, {12, 14, 16}}, {{12, 13, 14}, {11, 15, 16}}};
    Runde endrunde;
    endrunde.art = Rundenart::Endrunde;
    endrunde.startnummern = {11, 12, 13};
    t.runden = {vorrunde, endrunde};
    v.turniere = {t};
    return v;
}

// Mit den mitgelieferten Regeln der TSO 2027; ohne Regelwerk sind alle Schalter aus.
Veranstaltung mitTso(Veranstaltung v)
{
    static const Regelwerk regeln = [] {
        QFile datei(QFileInfo(QStringLiteral(__FILE__)).dir().filePath(QStringLiteral("../../regelwerk/dtv-tso-2027.json")));
        Regelwerk r;
        QString fehler;
        std::string regelfehler;
        if (!datei.open(QIODevice::ReadOnly) || !ladeRegelwerk(datei.readAll(), r, &fehler))
            qFatal("%s", qPrintable(fehler));
        r.herkunft = Regelherkunft::Eingebettet;
        r.pruefsumme = "test-digi-tso";
        if (!registriereRegelwerk(r, &regelfehler))
            qFatal("%s", regelfehler.c_str());
        return r;
    }();
    v.regelwerk.tso = regeln.fassung;
    v.regelwerk.tsoPruefsumme = regeln.pruefsumme;
    return v;
}

// Wie im Digi (Film.kt, Film.swift), hier nur zum Prüfen.
QByteArray verschluessleFilm(const QJsonObject &inhalt, const QString &sitzung)
{
    const QByteArray klar = qCompress(QJsonDocument(inhalt).toJson(QJsonDocument::Compact)).mid(4);
    const QByteArray schluessel = QCryptographicHash::hash("tz-film-schluessel|" + sitzung.toUtf8(), QCryptographicHash::Sha256);
    const QByteArray kopf = QByteArray(1, char(kFilmFassung)) + filmKennung(sitzung), nonce(12, 'n');
    const auto u = [](const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); };
    QByteArray aus(klar.size(), '\0'), tag(16, '\0');
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    int n = 0;
    EVP_EncryptInit_ex(c, EVP_aes_256_gcm(), nullptr, u(schluessel), u(nonce));
    EVP_EncryptUpdate(c, nullptr, &n, u(kopf), int(kopf.size()));
    EVP_EncryptUpdate(c, reinterpret_cast<unsigned char *>(aus.data()), &n, u(klar), int(klar.size()));
    EVP_EncryptFinal_ex(c, reinterpret_cast<unsigned char *>(aus.data()) + n, &n);
    EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_GCM_GET_TAG, 16, tag.data());
    EVP_CIPHER_CTX_free(c);
    return kopf + nonce + aus + tag;
}

struct Http {
    int status = 0;
    QJsonObject json;
    QByteArray roh;
    QByteArray csp;
};

} // namespace

class TstDigi : public QObject {
    Q_OBJECT
private:
    Webserver m_server;
    QNetworkAccessManager m_netz;
    quint16 m_port = 0;
    QString m_freigabeVorrunde;

    Http sende(const QByteArray &methode, const QString &pfad, const QJsonObject &koerper = {},
               const QString &sitzung = {}, bool verwaltung = false)
    {
        QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_port).arg(pfad)));
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        if (!sitzung.isEmpty())
            req.setRawHeader("Authorization", "Bearer " + sitzung.toLatin1());
        if (verwaltung)
            req.setRawHeader("X-Tz-Verwaltung", "1");
        const QByteArray daten = QJsonDocument(koerper).toJson(QJsonDocument::Compact);
        QNetworkReply *r = methode == "GET" ? m_netz.get(req) : m_netz.sendCustomRequest(req, methode, daten);
        QSignalSpy fertig(r, &QNetworkReply::finished);
        if (!fertig.wait(5000))
            qFatal("Zeitüberschreitung bei %s", qPrintable(pfad));
        Http h;
        h.status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        h.roh = r->readAll();
        h.json = QJsonDocument::fromJson(h.roh).object();
        h.csp = r->rawHeader("Content-Security-Policy");
        r->deleteLater();
        return h;
    }

    QString pinVon(int wrId)
    {
        for (const QJsonValue &p : sende("GET", "/api/digi/v1/verwaltung/pins").json["pins"].toArray())
            if (p.toObject()["id"].toInt() == wrId)
                return p.toObject()["pin"].toString();
        return {};
    }

    QString anmelden(int wrId, const QString &geraet)
    {
        const Http h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(wrId)}, {"geraet", geraet}, {"ersetzen", true}});
        return h.json["sitzung"].toString();
    }

    QString freigeben(int runde)
    {
        const Http h = sende("POST", "/api/digi/v1/verwaltung/freigabe", {{"turnierId", 7}, {"runde", runde}, {"frei", true}}, {},
                             true);
        return h.json["freigabe"].toString();
    }

    static QJsonArray matrix(const std::vector<std::vector<int>> &w)
    {
        QJsonArray a;
        for (const auto &z : w) {
            QJsonArray zeile;
            for (int x : z)
                zeile.append(x);
            a.append(zeile);
        }
        return a;
    }

private slots:
    void initTestCase()
    {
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

    void lokaleAdresse()
    {
        QVERIFY(istLokaleAdresse(QHostAddress("127.0.0.1")));
        QVERIFY(istLokaleAdresse(QHostAddress("::1")));
        QVERIFY(istLokaleAdresse(QHostAddress("::ffff:127.0.0.1")));
        QVERIFY(!istLokaleAdresse(QHostAddress("192.168.1.20")));
        QVERIFY(!istLokaleAdresse(QHostAddress("::ffff:10.0.0.5")));
    }

    void seiten()
    {
        const Http digi = sende("GET", "/digi");
        QCOMPARE(digi.status, 200);
        QVERIFY(digi.roh.contains("<!DOCTYPE html>"));
        QVERIFY(digi.csp.contains("default-src 'self'"));
        for (const char *pfad : {"/digi/digi.js", "/verwaltung/verwaltung.js"}) {
            const Http js = sende("GET", pfad);
            QCOMPARE(js.status, 200);
            QVERIFY2(!js.roh.contains("innerHTML"), pfad);
        }
        QCOMPARE(sende("GET", "/verwaltung/digis").status, 200);
        QCOMPARE(sende("GET", "/digi/digi.css").status, 200);
    }

    // Sprache: vor der Anmeldung nach dem Verband, danach nach dem Wertungsrichter.
    void sprachen()
    {
        Veranstaltung v = erfunden();
        const int wrId = v.wertungsrichter[0].id;
        v.wertungsrichter[0].verein.nation = "ITA";
        m_server.setzeVeranstaltung(v);
        QCOMPARE(sende("GET", "/api/digi/v1/start").json["sprache"].toString(), QString("de"));
        const QString s = anmelden(wrId, "sprachgeraet");
        const auto sprache = [&] {
            return sende("GET", "/api/digi/v1/auftrag", {}, s).json["wertungsrichter"].toObject()["sprache"].toString();
        };
        QCOMPARE(sprache(), QString("en"));
        v.wertungsrichter[0].sprache = "de"; // während der Sitzung umgestellt
        m_server.setzeVeranstaltung(v);
        QCOMPARE(sprache(), QString("de"));
        v.turniere[0].turnierform = "WDSF Open";
        m_server.setzeVeranstaltung(v);
        QCOMPARE(sende("GET", "/api/digi/v1/start").json["sprache"].toString(), QString("en"));
        sende("POST", "/api/digi/v1/abmelden", {}, s);
        m_server.setzeVeranstaltung(erfunden());
    }

    // Eine spätere App fragt unter /v2: Sie muss erfahren, dass hier nur v1 läuft.
    void andereVersion()
    {
        const auto a = sende("GET", "/api/digi/v2/auftrag");
        QCOMPARE(a.status, 404);
        QCOMPARE(a.json["fehler"].toString(), QString("version"));
        QCOMPARE(a.json["version"].toInt(), 1);
        QCOMPARE(sende("POST", "/api/digi/v2/anmelden", {}).json["version"].toInt(), 1);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag").status, 401);
    }

    // Digi-App: Turniere erscheinen erst mit der PIN-Freigabe. Die Startseite des
    // Browsers verrät davon nichts.
    void pinFreigabe()
    {
        DigiDienst &d = m_server.digi();
        d.setzePinFreigabe(7, false, "Test");
        QVERIFY(d.offeneTurniere().isEmpty());
        QVERIFY(!d.setzePinFreigabe(99, true, "Test"));
        QVERIFY(d.setzePinFreigabe(7, true, "Test"));
        QCOMPARE(d.offeneTurniere().size(), 1);
        QCOMPARE(d.offeneTurniere()[0].toObject()["name"].toString(), QString("Hgr. C Standard"));
        QCOMPARE(sende("GET", "/api/digi/v1/start").json.keys(), QStringList({"sprache", "version"}));
        // Zurückgenommen, danach gibt die Runde die PINs von selbst wieder frei.
        QVERIFY(d.setzePinFreigabe(7, false, "Test"));
        QVERIFY(!freigeben(0).isEmpty());
        QCOMPARE(d.offeneTurniere().size(), 1);
        d.sperre(7, 0);
        d.setzePinFreigabe(7, false, "Test");
    }

    void pinListe()
    {
        const QJsonArray pins = sende("GET", "/api/digi/v1/verwaltung/pins").json["pins"].toArray();
        QCOMPARE(pins.size(), 4);
        QSet<QString> gesehen;
        for (const QJsonValue &p : pins) {
            const QString pin = p.toObject()["pin"].toString();
            QCOMPARE(pin.size(), 6);
            QVERIFY(!gesehen.contains(pin));
            gesehen.insert(pin);
            QVERIFY(p.toObject()["anmeldeUrl"].toString().contains("/digi#t="));
        }
        QCOMPARE(pins[0].toObject()["kennung"].toString(), QString("A"));
        // PINs bleiben bei neuer Fassung der Veranstaltung erhalten.
        const QString vorher = pinVon(1);
        m_server.setzeVeranstaltung(erfunden());
        QCOMPARE(pinVon(1), vorher);
    }

    void anmeldungPin()
    {
        Http h = sende("POST", "/api/digi/v1/anmelden", {{"pin", "000000x"}, {"geraet", "g1"}});
        QCOMPARE(h.status, 401);
        QCOMPARE(h.json["fehler"].toString(), QString("pin_falsch"));
        h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(1)}});
        QCOMPARE(h.status, 400); // Gerätekennung fehlt
        h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(1)}, {"geraet", "g1"}});
        QCOMPARE(h.status, 200);
        QCOMPARE(h.json["wertungsrichter"].toObject()["kennung"].toString(), QString("A"));
        QCOMPARE(h.json["version"].toInt(), 1);
        const QString sitzung = h.json["sitzung"].toString();
        QVERIFY(sitzung.size() >= 32);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, sitzung).status, 200);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, "falsch").status, 401);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag").status, 401);
    }

    void anmeldungToken()
    {
        const QJsonArray pins = sende("GET", "/api/digi/v1/verwaltung/pins").json["pins"].toArray();
        const QString url = pins[2].toObject()["anmeldeUrl"].toString(); // C
        const QString token = url.section("#t=", 1);
        QCOMPARE(token.size(), 16);
        Http h = sende("POST", "/api/digi/v1/anmelden", {{"token", token}, {"geraet", "gC"}});
        QCOMPARE(h.status, 200);
        QCOMPARE(h.json["wertungsrichter"].toObject()["kennung"].toString(), QString("C"));
        // Einmal-Token: zweite Benutzung scheitert, ein neues steht bereit.
        h = sende("POST", "/api/digi/v1/anmelden", {{"token", token}, {"geraet", "gC2"}});
        QCOMPARE(h.status, 401);
        QCOMPARE(h.json["fehler"].toString(), QString("token_ungueltig"));
        const QString neu = sende("GET", "/api/digi/v1/verwaltung/pins").json["pins"].toArray()[2].toObject()["anmeldeUrl"]
                                .toString()
                                .section("#t=", 1);
        QVERIFY(!neu.isEmpty() && neu != token);
    }

    void zweitesGeraetNurNachRueckfrage()
    {
        Http h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(2)}, {"geraet", "erstes"}});
        QCOMPARE(h.status, 200);
        const QString erste = h.json["sitzung"].toString();
        h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(2)}, {"geraet", "zweites"}});
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("bereits_angemeldet"));
        QVERIFY(h.json["andererVerbunden"].toBool());
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, erste).status, 200); // erstes bleibt
        h = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(2)}, {"geraet", "zweites"}, {"ersetzen", true}});
        QCOMPARE(h.status, 200);
        const Http alt = sende("GET", "/api/digi/v1/auftrag", {}, erste);
        QCOMPARE(alt.status, 401);
        QCOMPARE(alt.json["fehler"].toString(), QString("verdraengt"));
        // Dasselbe Gerät darf sich ohne Rückfrage neu anmelden.
        QCOMPARE(sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(2)}, {"geraet", "zweites"}}).status, 200);
    }

    void verwaltungGeschuetzt()
    {
        // Schreibende Verwaltung ohne eigenen Kopf: abgelehnt.
        QCOMPARE(sende("POST", "/api/digi/v1/verwaltung/freigabe", {{"turnierId", 7}, {"runde", 0}, {"frei", true}}).status,
                 403);
        const Http h = sende("POST", "/api/digi/v1/verwaltung/freigabe", {{"turnierId", 7}, {"runde", 5}, {"frei", true}},
                             {}, true);
        QCOMPARE(h.status, 422);
        QVERIFY(!h.json["text"].toString().isEmpty());

        // Fremder Name auf diesen Rechner umgebogen: abgelehnt, „localhost“ geht.
        for (const auto &[host, status] : {std::pair("fremd.example", 403), std::pair("localhost", 200)}) {
            QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/api/digi/v1/verwaltung/pins").arg(m_port)));
            req.setRawHeader("Host", host);
            QNetworkReply *r = m_netz.get(req);
            QSignalSpy fertig(r, &QNetworkReply::finished);
            QVERIFY(fertig.wait(5000));
            QCOMPARE(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), status);
            r->deleteLater();
        }
    }

    void auftragKreuzrunde()
    {
        const QString sitzung = anmelden(1, "gA");
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, sitzung).json["runden"].toArray().size(), 0);
        m_freigabeVorrunde = freigeben(0);
        QCOMPARE(m_freigabeVorrunde.size(), 8);
        QCOMPARE(freigeben(0), m_freigabeVorrunde); // erneut freigeben: dieselbe ID

        const QJsonArray runden = sende("GET", "/api/digi/v1/auftrag?akku=57&laedt=0", {}, sitzung).json["runden"].toArray();
        QCOMPARE(runden.size(), 1);
        const QJsonObject r = runden[0].toObject();
        QCOMPARE(r["freigabe"].toString(), m_freigabeVorrunde);
        QCOMPARE(r["art"].toString(), QString("kreuze"));
        QCOMPARE(r["kreuzvorgabe"].toInt(), 3);
        QCOMPARE(r["rundenName"].toString(), QString("Vorrunde"));
        QCOMPARE(r["turnier"].toString(), QString("Hgr. C Standard"));
        QCOMPARE(r["rundenNameEn"].toString(), QString("First round")); // Sprachwahl am Gerät
        QCOMPARE(r["turnierEn"].toString(), QString("Adult C Standard"));
        QCOMPARE(r["startnummern"].toArray().size(), 6);
        const QJsonArray taenze = r["taenze"].toArray();
        QCOMPARE(taenze.size(), 2);
        QCOMPARE(taenze[1].toObject()["name"].toString(), QString("Quickstep"));
        QCOMPARE(taenze[0].toObject()["nameEn"].toString(), QString("Waltz"));
        const QJsonArray gruppen = taenze[1].toObject()["gruppen"].toArray();
        QCOMPARE(gruppen.size(), 2); // Auslosung je Tanz
        QCOMPARE(gruppen[0].toArray()[0].toInt(), 12);
        QVERIFY(r["bogen"].isNull());

        const QJsonObject status = m_server.digi().status();
        const QJsonObject a = status["freigaben"].toArray()[0].toObject()["wertungsrichter"].toArray()[0].toObject();
        QCOMPARE(a["kennung"].toString(), QString("A"));
        QVERIFY(a["verbunden"].toBool());
        QCOMPARE(a["akku"].toInt(), 57);
        QCOMPARE(a["laedt"].toBool(), false);
    }

    void rechte()
    {
        const QString d = anmelden(4, "gD"); // D ist dem Turnier nicht zugeteilt
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, d).json["runden"].toArray().size(), 0);
        const QJsonObject werte{{"revision", 1}, {"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}};
        Http h = sende("PUT", "/api/digi/v1/runde/" + m_freigabeVorrunde + "/entwurf", werte, d);
        QCOMPARE(h.status, 403);
        QCOMPARE(h.json["fehler"].toString(), QString("nicht_eingeteilt"));
        // A versucht, die Spalte von B zu schreiben.
        QJsonObject fremd = werte;
        fremd["wertungsrichterId"] = 2;
        h = sende("POST", "/api/digi/v1/runde/" + m_freigabeVorrunde + "/absenden", fremd, anmelden(1, "gA"));
        QCOMPARE(h.status, 403);
        QCOMPARE(h.json["fehler"].toString(), QString("fremde_spalte"));
        QCOMPARE(sende("PUT", "/api/digi/v1/runde/GIBTSNIX/entwurf", werte, anmelden(1, "gA")).status, 404);
    }

    void kreuzrundeBisInsModell()
    {
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde;
        // Ungültige Form/Werte.
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 1}, {"werte", matrix({{1, 0}})}}, a).status, 422);
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 1}, {"werte", matrix({{2, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}}, a)
                     .status,
                 422);
        // Entwurf: erster Tanz fertig.
        Http h = sende("PUT", pfad + "/entwurf", {{"revision", 5}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 0, 0, 0, 0, 0}})}}, a);
        QCOMPARE(h.status, 200);
        QCOMPARE(h.json["fertig"].toInt(), 1);
        // Ältere Revision kommt verspätet an: wird ignoriert.
        h = sende("PUT", pfad + "/entwurf", {{"revision", 3}, {"werte", matrix({{0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}})}}, a);
        QCOMPARE(h.status, 200);
        QVERIFY(h.json["veraltet"].toBool());
        const QJsonObject bogen = sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject()["bogen"].toObject();
        QCOMPARE(bogen["revision"].toInt(), 5);
        QCOMPARE(bogen["werte"].toArray()[0].toArray()[0].toInt(), 1);

        // Absenden mit 2 statt 3 Kreuzen im Quickstep: Warnung, dann bestätigt.
        const std::vector<std::vector<int>> werte = {{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0}};
        h = sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", matrix(werte)}}, a);
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("warnung"));
        QCOMPARE(h.json["warnungen"].toArray().size(), 1);
        QVERIFY(h.json["warnungen"].toArray()[0].toString().contains("Quickstep"));
        QVERIFY(!m_server.digi().bogen(7, 0, 1)->abgesendet);

        QSignalSpy abgesendet(&m_server.digi(), &DigiDienst::bogenAbgesendet);
        h = sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", matrix(werte)}, {"bestaetigt", true}}, a);
        QCOMPARE(h.status, 200);
        QVERIFY(h.json["abgesendet"].toBool());
        QCOMPARE(abgesendet.size(), 1);
        QCOMPARE(abgesendet[0][0].toInt(), 7);
        QCOMPARE(abgesendet[0][1].toInt(), 0);
        QCOMPARE(abgesendet[0][2].toInt(), 1);

        // Im Modell des Servers: Spalte 0 (= A), erfasster Zettel.
        const Runde &r = m_server.digi().veranstaltung().turniere[0].runden[0];
        for (std::size_t t = 0; t < 2; ++t)
            for (std::size_t s = 0; s < 6; ++s) {
                QCOMPARE(r.wertungen[t][s][0], werte[t][s]);
                QCOMPARE(r.wertungen[t][s][1], 0);
            }
        QCOMPARE(r.erfassteZettel, std::vector<int>{1});

        // Die Oberfläche übernimmt in ihr eigenes Modell (idempotent).
        Veranstaltung ui = erfunden();
        QVERIFY(m_server.digi().wendeAn(ui));
        QCOMPARE(ui.turniere[0].runden[0].wertungen, r.wertungen);
        QVERIFY(!m_server.digi().wendeAn(ui));
        QCOMPARE(ui.turniere[0].runden[0].erfassteZettel, std::vector<int>{1});

        // Neue Fassung von der Oberfläche (ohne die Wertung): Bogen bleibt eingetragen.
        m_server.setzeVeranstaltung(erfunden());
        QCOMPARE(m_server.digi().veranstaltung().turniere[0].runden[0].wertungen[1][1][0], 1);
    }

    void doppeltUndSperre()
    {
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde;
        const QJsonArray gleich = matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0}});
        Http h = sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", gleich}}, a);
        QCOMPARE(h.status, 200);
        QVERIFY(h.json["wiederholt"].toBool());
        h = sende("POST", pfad + "/absenden", {{"revision", 7}, {"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}}, a);
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("abgesendet"));
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 8}, {"werte", gleich}}, a).status, 409);

        // Turnierrechner gibt zur Korrektur frei – nur mit Begründung (Protokoll).
        QCOMPARE(sende("POST", "/api/digi/v1/verwaltung/entsperren", {{"turnierId", 7}, {"runde", 0}, {"wertungsrichterId", 1}},
                       {}, true)
                     .status,
                 422);
        {
            // R2-BC-2: Bei WDSF entsperrt die Verwaltungsseite nicht, das Kennwort der Chairperson verlangt nur das Programm.
            const Veranstaltung vorher = m_server.digi().veranstaltung();
            Veranstaltung wdsf = vorher;
            wdsf.turniere[0].turnierform = "WDSF Open";
            m_server.setzeVeranstaltung(wdsf);
            const Http w = sende("POST", "/api/digi/v1/verwaltung/entsperren",
                                 {{"turnierId", 7}, {"runde", 0}, {"wertungsrichterId", 1}, {"begruendung", "Testkorrektur"}}, {}, true);
            QCOMPARE(w.status, 403);
            QCOMPARE(w.json["fehler"].toString(), QString("chairperson"));
            m_server.setzeVeranstaltung(vorher);
        }
        QCOMPARE(sende("POST", "/api/digi/v1/verwaltung/entsperren",
                       {{"turnierId", 7}, {"runde", 0}, {"wertungsrichterId", 1}, {"begruendung", "Testkorrektur"}}, {}, true)
                     .status,
                 200);
        QVERIFY(m_server.digi().protokoll().last()["text"].toString().contains("zur Korrektur geöffnet von Verwaltungsseite (lokal)"));
        // Kein abgesendeter Bogen: nichts zu öffnen.
        const Http keiner = sende("POST", "/api/digi/v1/verwaltung/entsperren",
                                  {{"turnierId", 7}, {"runde", 0}, {"wertungsrichterId", 99}, {"begruendung", "Testkorrektur"}}, {}, true);
        QCOMPARE(keiner.status, 404);
        QVERIFY(!keiner.json["entsperrt"].toBool(true));
        const QJsonArray korrigiert = matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}});
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 9}, {"werte", korrigiert}}, a).status, 200);
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 9}, {"werte", korrigiert}}, a).status, 200);
        QCOMPARE(m_server.digi().veranstaltung().turniere[0].runden[0].wertungen[1][4][0], 1);
        QVERIFY(!m_server.digi().bogen(7, 0, 1)->warnungBestaetigt);
    }

    void endrunde()
    {
        const QString freigabe = freigeben(1);
        QVERIFY(!freigabe.isEmpty());
        const QString b = anmelden(2, "gB");
        const QJsonArray runden = sende("GET", "/api/digi/v1/auftrag", {}, b).json["runden"].toArray();
        QCOMPARE(runden.size(), 2);
        QJsonObject end;
        for (const QJsonValue &r : runden)
            if (r.toObject()["freigabe"].toString() == freigabe)
                end = r.toObject();
        QCOMPARE(end["art"].toString(), QString("plaetze"));
        QCOMPARE(end["rundenName"].toString(), QString("Endrunde"));
        QCOMPARE(end["rundenNameEn"].toString(), QString("Final"));

        const QString pfad = "/api/digi/v1/runde/" + freigabe;
        Http h = sende("POST", pfad + "/absenden", {{"werte", matrix({{1, 1, 3}, {2, 1, 3}})}, {"bestaetigt", true}}, b);
        QCOMPARE(h.status, 422); // doppelter Platz lässt sich nicht bestätigen
        QCOMPARE(h.json["fehler"].toString(), QString("plaetze"));
        QCOMPARE(h.json["meldungen"].toArray().size(), 2); // Platz 1 doppelt, Platz 2 fehlt
        QCOMPARE(sende("POST", pfad + "/absenden", {{"werte", matrix({{1, 2, 4}, {2, 1, 3}})}}, b).status, 422);
        h = sende("POST", pfad + "/absenden", {{"werte", matrix({{2, 1, 3}, {1, 3, 2}})}}, b);
        QCOMPARE(h.status, 200);
        const Runde &r = m_server.digi().veranstaltung().turniere[0].runden[1];
        QCOMPARE(r.wertungen[0][0][1], 2);
        QCOMPARE(r.wertungen[0][1][1], 1);
        QCOMPARE(r.wertungen[1][1][1], 3);
        QCOMPARE(r.wertungen[0][0][0], 0); // Spalte A unberührt
        QCOMPARE(r.erfassteZettel, std::vector<int>{2});
    }

    // Ein Paar ist ausgefallen: Die übrigen bekommen 1 bis n, das ausgefallene keinen Platz.
    void endrundeMitAusfall()
    {
        Veranstaltung v = erfunden();
        v.turniere[0].runden[1].ausfaelle.push_back({v.turniere[0].runden[1].startnummern[2], 1, Ausfallart::Aufgabe, false, {}});
        m_server.setzeVeranstaltung(v);
        const QString freigabe = freigeben(1);
        QVERIFY(!freigabe.isEmpty());
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + freigabe + "/absenden";
        Http h = sende("POST", pfad, {{"werte", matrix({{2, 1, 3}, {1, 3, 0}})}}, a);
        QCOMPARE(h.status, 422); // Tanz 2: nur noch zwei Paare, Platz 3 gibt es nicht
        h = sende("POST", pfad, {{"werte", matrix({{2, 1, 3}, {2, 1, 0}})}}, a);
        QCOMPARE(h.status, 200);
        const Runde &r = m_server.digi().veranstaltung().turniere[0].runden[1];
        QCOMPARE(r.wertungen[1][0][0], 2);
        QCOMPARE(r.wertungen[1][2][0], 0);
        QCOMPARE(std::count(r.erfassteZettel.begin(), r.erfassteZettel.end(), 1), 1);
    }

    void rundeGeaendert()
    {
        const QString b = anmelden(2, "gB");
        // Erst einen Entwurf für die Vorrunde, dann ändert der Turnierrechner das Starterfeld.
        QCOMPARE(sende("PUT", "/api/digi/v1/runde/" + m_freigabeVorrunde + "/entwurf",
                       {{"revision", 1}, {"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}}, b)
                     .status,
                 200);
        Veranstaltung v = erfunden();
        v.turniere[0].runden[0].startnummern = {11, 12, 13, 14, 15};
        m_server.setzeVeranstaltung(v);
        QVERIFY(!m_server.digi().freigaben()[0].passt);
        Http h = sende("POST", "/api/digi/v1/runde/" + m_freigabeVorrunde + "/absenden",
                       {{"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}}, b);
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("runde_geaendert"));
        // Der Bogen von A passt nicht mehr und wird nicht in die geänderte Runde geschrieben.
        QVERIFY(m_server.digi().veranstaltung().turniere[0].runden[0].erfassteZettel.empty());
        // Neue Freigabe: neue ID, alter Entwurf verworfen.
        const QString neu = freigeben(0);
        QVERIFY(!neu.isEmpty() && neu != m_freigabeVorrunde);
        QVERIFY(!m_server.digi().bogen(7, 0, 2));
        m_server.setzeVeranstaltung(erfunden());
    }

    // Auf dem Gerät wird nie eine Runde ausgewählt: Der Turnierrechner nennt genau eine.
    void vorgabeNenntGenauEineRunde()
    {
        DigiDienst d;
        Veranstaltung v = erfunden();
        v.turniere.push_back(v.turniere[0]);
        v.turniere[1].id = 8;
        d.setzeVeranstaltung(v);
        QCOMPARE(d.vorgabe(1), QString());
        const QString erste = d.gibFrei(8, 0), zweite = d.gibFrei(7, 0);
        QVERIFY(!erste.isEmpty() && !zweite.isEmpty());
        QCOMPARE(d.vorgabe(1), erste); // die am längsten freigegebene, nicht die kleinste Nummer
        QCOMPARE(d.vorgabe(4), QString()); // nicht eingeteilt
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        QVERIFY(!s.isEmpty());
        QCOMPARE(d.auftrag(s, -1, -1).inhalt["vorgabe"].toString(), erste);
        QCOMPARE(d.auftrag(s, -1, -1).inhalt["runden"].toArray().size(), 2); // zum Nachsenden und für die Prüfsumme
        const auto wertung = [](int rev) { return QJsonObject{{"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", rev}, {"bestaetigt", true}}; };
        // Begonnen geht vor: Niemand wird mitten im Tanz weggeholt.
        QCOMPARE(d.speichereEntwurf(s, zweite, wertung(1)).status, 200);
        QCOMPARE(d.vorgabe(1), zweite);
        QCOMPARE(d.vorgabe(2), erste); // je Wertungsrichter
        QCOMPARE(d.sendeAb(s, zweite, wertung(2)).status, 200);
        QCOMPARE(d.vorgabe(1), erste);
        // Zur Korrektur geöffnet: vor allem noch nicht Begonnenen.
        QVERIFY(d.entsperreBogen(7, 0, 1, QStringLiteral("Tippfehler"), QStringLiteral("TL")));
        QCOMPARE(d.vorgabe(1), zweite);
        QCOMPARE(d.speichereEntwurf(s, erste, wertung(1)).status, 200);
        QCOMPARE(d.vorgabe(1), erste);
        QCOMPARE(d.sendeAb(s, erste, wertung(2)).status, 200);
        QCOMPARE(d.sendeAb(s, zweite, wertung(3)).status, 200);
        QCOMPARE(d.vorgabe(1), zweite); // alles abgesendet: Quittung der zuletzt freigegebenen
        // Vom Papier erfasst: Die Runde hält das Gerät nicht mehr auf.
        v.turniere[1].runden[0].erfassteZettel.push_back(2);
        d.setzeVeranstaltung(v);
        QCOMPARE(d.vorgabe(2), zweite);
    }

    // R4-WT-2: Die Quittung ging verloren, inzwischen ist der Bogen zur Korrektur geöffnet. Die wiederholte alte Abgabe
    // zählt nicht als Korrektur, auch nicht von einem Gerät mit älterem Programm.
    void alteAbgabeIstKeineKorrektur()
    {
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        const QString id = d.gibFrei(7, 0);
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const auto wertung = [](int rev, int letztes) { return QJsonObject{{"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, letztes, 1 - letztes, 0, 0}})}, {"revision", rev}, {"verworfen", 0}}; };
        QCOMPARE(d.sendeAb(s, id, wertung(5, 1)).status, 200);
        QVERIFY(d.sendeAb(s, id, wertung(5, 1)).inhalt["wiederholt"].toBool()); // ohne Korrektur wie bisher
        QVERIFY(d.entsperreBogen(7, 0, 1, QStringLiteral("Tippfehler"), QStringLiteral("TL")));
        const auto h = d.sendeAb(s, id, wertung(5, 1));
        QCOMPARE(h.status, 409);
        QCOMPARE(h.inhalt["fehler"].toString(), QString("abgesendet")); // kennt jedes Gerät: nicht mehr senden, neuen Stand holen
        QVERIFY(!d.bogen(7, 0, 1)->abgesendet);
        const QJsonObject b = d.auftrag(s, -1, -1).inhalt["runden"].toArray()[0].toObject()["bogen"].toObject();
        QVERIFY(b["korrektur"].toBool() && !b["abgesendet"].toBool());
        QVERIFY(b["revision"].toInt() > 5);
        // Die Korrektur selbst geht durch, unverändert neu unterschrieben oder geändert.
        QCOMPARE(d.sendeAb(s, id, wertung(b["revision"].toInt(), 1)).status, 200);
        QVERIFY(d.entsperreBogen(7, 0, 1, QStringLiteral("Noch einmal"), QStringLiteral("TL")));
        QCOMPARE(d.sendeAb(s, id, wertung(d.bogen(7, 0, 1)->revision + 1, 0)).status, 200);
        QCOMPARE(d.bogen(7, 0, 1)->werte[1][3], 1);
    }

    // Die PIN-Freigabe genügt: Die Runde öffnet und schließt sich mit dem Ablauf, ohne eigene Freigabe.
    void pinFreigabeOeffnetDieLaufendeRunde()
    {
        DigiDienst d;
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        t.ablauf.zustand = Ablaufzustand::Laeuft;
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.ablauf.runde = 0;
        d.setzeVeranstaltung(v);
        QVERIFY(d.freigaben().isEmpty()); // ohne PIN-Freigabe wertet niemand
        QSignalSpy offen(&d, &DigiDienst::rundeFreigegeben);
        QVERIFY(d.setzePinFreigabe(7, true, QStringLiteral("TL")));
        QCOMPARE(d.freigaben().size(), 1);
        QCOMPARE(d.freigaben()[0].rundenIndex, 0);
        const QString id = d.freigaben()[0].id;
        d.setzeVeranstaltung(v);
        QCOMPARE(d.freigaben()[0].id, id); // unverändert: keine neue Freigabe
        QCOMPARE(offen.size(), 1);

        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        const QJsonObject werte{{"werte", matrix({{1, 1, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}})}, {"revision", 1}};
        QCOMPARE(d.speichereEntwurf(s, id, werte).status, 200);

        // Zurückgenommen: geschlossen auch für Angemeldete, der Entwurf überlebt.
        QVERIFY(d.setzePinFreigabe(7, false, QStringLiteral("TL")));
        QVERIFY(d.freigaben().isEmpty());
        QCOMPARE(d.sendeAb(s, id, werte).status, 404);
        d.setzeVeranstaltung(v);
        QVERIFY(d.freigaben().isEmpty());
        QVERIFY(d.setzePinFreigabe(7, true, QStringLiteral("TL")));
        QCOMPARE(d.freigaben().size(), 1);
        QVERIFY(d.bogen(7, 0, 1));
        QCOMPARE(d.bogen(7, 0, 1)->freigabeId, d.freigaben()[0].id);

        // Geänderte Runde: ohne Zutun neu geöffnet.
        const QString alt = d.freigaben()[0].id;
        t.runden[0].startnummern.pop_back();
        t.runden[0].wertungen.clear();
        d.setzeVeranstaltung(v);
        QCOMPARE(d.freigaben().size(), 1);
        QVERIFY(d.freigaben()[0].passt && d.freigaben()[0].id != alt);

        // Ein anderer Schritt öffnet nichts, Kreuzsummen auch nicht.
        d.sperre(7, 0);
        t.ablauf.schritt = Ablaufschritt::Qualifikation;
        d.setzeVeranstaltung(v);
        QVERIFY(d.freigaben().isEmpty());
        t.ablauf.schritt = Ablaufschritt::Wertung;
        t.runden[0].eingabeart = Eingabeart::Kreuzsumme;
        d.setzeVeranstaltung(v);
        QVERIFY(d.freigaben().isEmpty());
        t.ablauf.runde = 1;
        d.setzeVeranstaltung(v);
        QCOMPARE(d.freigaben().size(), 1);
        QCOMPARE(d.freigaben()[0].rundenIndex, 1);
    }

    void sperrenEntferntAuftrag()
    {
        const QString c = anmelden(3, "gC");
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, c).json["runden"].toArray().size(), 2);
        QCOMPARE(sende("POST", "/api/digi/v1/verwaltung/freigabe", {{"turnierId", 7}, {"runde", 1}, {"frei", false}}, {}, true)
                     .status,
                 200);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, c).json["runden"].toArray().size(), 1);
    }

    void verwaltungsStatus()
    {
        const Http h = sende("GET", "/api/digi/v1/verwaltung/status");
        QCOMPARE(h.status, 200);
        QCOMPARE(h.json["runden"].toArray().size(), 2);
        // UX B4: Spalte „Turnier“ trägt den Anzeigenamen.
        QCOMPARE(h.json["runden"].toArray()[0].toObject()["turnier"].toString(), QString("Hgr. C Standard"));
        QVERIFY(h.json["adressen"].isArray());
        QCOMPARE(h.json["status"].toObject()["wertungsrichter"].toArray().size(), 4);
        const Http svg = sende("GET", "/api/digi/v1/verwaltung/qr?text=" + QUrl::toPercentEncoding("http://10.0.0.2:8080/digi"));
        QCOMPARE(svg.status, 200);
        QVERIFY(svg.roh.startsWith("<svg"));
        const Http png = sende("GET", "/api/digi/v1/verwaltung/qr?format=png&text=abc");
        QVERIFY(png.roh.startsWith("\x89PNG"));
    }

    void verwaltungAktionenUndBindung()
    {
        // WR D ist in den vorherigen Fällen nicht fest gebunden und eignet
        // sich als isolierter HTTP-Regressionsfall für die neue Aktionroute.
        sende("POST", "/api/digi/v1/verwaltung/aktion",
              {{"aktion", "sitzung_beenden"}, {"wertungsrichterId", 4}, {"wer", "Testleitung"}}, {}, true);
        const Http angemeldet = sende("POST", "/api/digi/v1/anmelden",
                                     {{"pin", pinVon(4)}, {"geraet", "bind-geraet"}});
        QCOMPARE(angemeldet.status, 200);
        const QString sitzung = angemeldet.json["sitzung"].toString();
        QVERIFY(!sitzung.isEmpty());

        Http h = sende("POST", "/api/digi/v1/verwaltung/aktion",
                       {{"aktion", "binden"}, {"wertungsrichterId", 4}, {"name", "Tablet D"}, {"wer", "Testleitung"}},
                       {}, true);
        QCOMPARE(h.status, 200);
        QVERIFY(h.json["ok"].toBool());
        QVERIFY(m_server.digi().gebunden(4));
        QCOMPARE(m_server.digi().geraetename(4), QString("Tablet D"));

        h = sende("POST", "/api/digi/v1/anmelden",
                  {{"pin", pinVon(4)}, {"geraet", "anderes-geraet"}, {"ersetzen", true}});
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("geraet_gebunden"));

        h = sende("POST", "/api/digi/v1/verwaltung/aktion",
                  {{"aktion", "sitzung_beenden"}, {"wertungsrichterId", 4}, {"wer", "Testleitung"}}, {}, true);
        QCOMPARE(h.status, 200);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, sitzung).json["fehler"].toString(), QString("sitzung_beendet"));

        h = sende("POST", "/api/digi/v1/verwaltung/aktion",
                  {{"aktion", "loesen"}, {"wertungsrichterId", 4}, {"wer", "Testleitung"}}, {}, true);
        QCOMPARE(h.status, 200);
        QVERIFY(!m_server.digi().gebunden(4));
        QCOMPARE(sende("POST", "/api/digi/v1/anmelden",
                       {{"pin", pinVon(4)}, {"geraet", "anderes-geraet"}}).status,
                 200);
    }

    // Der WebSocket steht jedem im Netz offen: Er sagt, dass sich etwas geändert
    // hat, aber nichts über Wertungsrichter und ihre Geräte.
    void websocketVerraetNichts()
    {
        QWebSocket ws;
        QSignalSpy offen(&ws, &QWebSocket::connected);
        ws.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(m_server.websocketPort())));
        QVERIFY(offen.wait(5000));
        QSignalSpy nachricht(&ws, &QWebSocket::textMessageReceived);
        freigeben(1);
        QCOMPARE(m_server.digi().freigaben().size(), 2);
        m_server.setzeVeranstaltung(erfunden());
        QVERIFY(!nachricht.isEmpty() || nachricht.wait(5000));
        for (const auto &n : std::as_const(nachricht))
            QCOMPARE(n.first().toString(), QString("{\"ereignis\":\"geaendert\"}"));
    }

    // Browserweg aus: unverschlüsselt geht nichts mehr, und die Sitzung endet,
    // weil ihre Kennung offen durchs Netz ging. Gesendetes bleibt am Rechner.
    void browserwegAusgeschaltet()
    {
        const QString freigabe = freigeben(0);
        const QString s = anmelden(1, "gX");
        const QString pfad = "/api/digi/v1/runde/" + freigabe;
        const int davor = m_server.browserDigis(); // aus den Tests davor
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, s).status, 200);
        QCOMPARE(m_server.browserDigis(), davor + 1);
        const QString neu = anmelden(1, "gZ"); // verdrängt gX
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, s).status, 401);
        QCOMPARE(m_server.browserDigis(), davor);
        QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, neu).status, 200);
        const QString token = m_server.digi().anmeldeToken(2);
        const DigiBogen *vorher = m_server.digi().bogen(7, 0, 1);
        const int revision = vorher ? vorher->revision : 0;

        m_server.setzeBrowserwertung(false);
        QCOMPARE(m_server.browserDigis(), 0);
        const Http start = sende("GET", "/api/digi/v1/start");
        QCOMPARE(start.status, 403);
        QCOMPARE(start.json["fehler"].toString(), QString("nur_app"));
        QVERIFY(!start.json["sprache"].toString().isEmpty());
        for (const auto &[methode, ziel] : {std::pair{"GET", QString("/api/digi/v1/auftrag")}, std::pair{"PUT", pfad + "/entwurf"},
                                            std::pair{"POST", pfad + "/absenden"}, std::pair{"POST", QString("/api/digi/v1/anmelden")}}) {
            const Http h = sende(methode, ziel, {{"pin", m_server.digi().pin(1)}, {"geraet", "gX"}, {"revision", 99}}, neu);
            QCOMPARE(h.status, 403);
            QCOMPARE(h.json["fehler"].toString(), QString("nur_app"));
        }
        const DigiBogen *danach = m_server.digi().bogen(7, 0, 1);
        QCOMPARE(danach ? danach->revision : 0, revision);
        QCOMPARE(m_server.digi().auftrag(neu, -1, -1).status, 401);
        const QJsonObject status = sende("GET", "/api/digi/v1/verwaltung/status").json;
        QCOMPARE(status["browser"].toBool(true), false);
        QVERIFY(status["adressen"].toArray().isEmpty());
        for (const QJsonValue &p : sende("GET", "/api/digi/v1/verwaltung/pins").json["pins"].toArray())
            QVERIFY(!p.toObject().contains("anmeldeUrl"));

        m_server.setzeBrowserwertung(true);
        QCOMPARE(sende("GET", "/api/digi/v1/start").status, 200);
        QVERIFY(!anmelden(1, "gX").isEmpty());
        QCOMPARE(sende("POST", "/api/digi/v1/anmelden", {{"token", token}, {"geraet", "gY"}, {"ersetzen", true}}).status, 200);
    }

    // Ohne HTTP, mit gestellter Uhr: Verbindungsabbruch und Neuverbinden.
    void verbindungUndUhr()
    {
        DigiDienst d;
        qint64 uhr = 1'000'000;
        d.setzeUhr([&uhr] { return uhr; });
        d.setzeVeranstaltung(erfunden());
        const DigiDienst::Antwort a = d.anmelden({{"pin", d.pin(3)}, {"geraet", "x"}}, QHostAddress("192.168.1.30"));
        QCOMPARE(a.status, 200);
        const QString s = a.inhalt["sitzung"].toString();
        const auto wrC = [&d] {
            for (const QJsonValue &w : d.status()["wertungsrichter"].toArray())
                if (w.toObject()["id"].toInt() == 3)
                    return w.toObject();
            return QJsonObject();
        };
        QVERIFY(wrC()["verbunden"].toBool());
        QCOMPARE(wrC()["adresse"].toString(), QString("192.168.1.30"));

        QSignalSpy geaendert(&d, &DigiDienst::statusGeaendert);
        uhr += 11'000;
        d.pruefeVerbindungen();
        QCOMPARE(geaendert.size(), 1);
        QVERIFY(!wrC()["verbunden"].toBool());
        QVERIFY(wrC()["angemeldet"].toBool());
        QCOMPARE(wrC()["sekundenSeitKontakt"].toInt(), 11);
        d.pruefeVerbindungen();
        QCOMPARE(geaendert.size(), 1); // keine doppelte Meldung

        QCOMPARE(d.auftrag(s, 80, 1).status, 200); // Gerät meldet sich wieder
        QVERIFY(wrC()["verbunden"].toBool());
        QCOMPARE(wrC()["akku"].toInt(), 80);
        QVERIFY(wrC()["laedt"].toBool());
        QCOMPARE(d.abmelden(s).status, 200);
        QVERIFY(!wrC()["angemeldet"].toBool());
    }

    // Rückmeldung 2027-01-01: Die Eingaben eines Digis ohne Netz waren auf dem Ersatzgerät nicht zu bekommen. Seitdem
    // zeigt es sie als QR-Film, den nur der Turnierrechner öffnet.
    void qrFilmWirdGeoeffnet()
    {
        QFile datei(QFileInfo(QStringLiteral(__FILE__)).dir().filePath(QStringLiteral("../../tests/digi-film.json")));
        QVERIFY(datei.open(QIODevice::ReadOnly));
        const QJsonObject o = QJsonDocument::fromJson(datei.readAll()).object();
        const auto roh = [&](const char *k) { return QByteArray::fromBase64(o[k].toString().toLatin1(), QByteArray::Base64UrlEncoding); };
        const QByteArray film = roh("film");
        const QString sitzung = o["sitzung"].toString();
        const auto inhalt = oeffneFilm(film, sitzung);
        QVERIFY(inhalt);
        QCOMPARE(*inhalt, o["inhalt"].toObject());
        QCOMPARE(filmKennungAus(film), filmKennung(sitzung));
        QVERIFY(!oeffneFilm(film, sitzung + "x"));
        QVERIFY(!oeffneFilm(film.chopped(1), sitzung));
        QVERIFY(!oeffneFilm({}, sitzung));
        for (const qsizetype stelle : {qsizetype(0), qsizetype(1), qsizetype(9), qsizetype(40), film.size() - 1}) {
            QByteArray anders = film;
            anders[stelle] = char(anders[stelle] ^ 1);
            QVERIFY2(!oeffneFilm(anders, sitzung), qPrintable(QString::number(stelle)));
        }
    }

    // Der Weg über HTTP: ohne Anmeldung nichts, Unsinn gibt eine Meldung, zu Großes wird nicht gelesen.
    void qrFilmUeberHttp()
    {
        QCOMPARE(sende("POST", "/api/digi/v1/film", {{"film", "AAAA"}}).status, 401);
        const QString s = sende("POST", "/api/digi/v1/anmelden", {{"pin", pinVon(1)}, {"geraet", "film"}, {"ersetzen", true}}).json["sitzung"].toString();
        const Http h = sende("POST", "/api/digi/v1/film", {{"film", "AAAA"}}, s);
        QCOMPARE(h.status, 422);
        QCOMPARE(h.json["fehler"].toString(), QString("film_ungueltig"));
        QCOMPARE(sende("POST", "/api/digi/v1/film", {{"film", QString(3 * kFilmHoechstens, 'A')}}, s).status, 413);
    }

    // Derselbe Anlass: Das Ersatzgerät ist angemeldet, die alte Sitzung damit verdrängt. Ihren Film bekommt nur der
    // Wertungsrichter, dem er gehört, und gebucht wird durch das Lesen nichts.
    void qrFilmAmErsatzgeraet()
    {
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        const QHostAddress von(QStringLiteral("10.0.0.9"));
        const auto melde = [&](int wr, const char *geraet) {
            return d.anmelden({{"pin", d.pin(wr)}, {"geraet", geraet}, {"ersetzen", true}}, von).inhalt["sitzung"].toString();
        };
        const QString alt = melde(1, "alt"), fremd = melde(2, "fremd");
        const QJsonObject inhalt{{"v", "v"}, {"wr", 1}, {"boegen", QJsonArray{QJsonObject{{"freigabe", "k"}}}}};
        const QJsonObject film{{"film", QString::fromLatin1(verschluessleFilm(inhalt, alt).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals))}};
        const QString neu = melde(1, "neu");
        QCOMPARE(d.auftrag(alt, -1, -1).inhalt["fehler"].toString(), QString("verdraengt"));

        const DigiDienst::Antwort a = d.oeffneFilmVon(neu, film);
        QCOMPARE(a.status, 200);
        QCOMPARE(a.inhalt["inhalt"].toObject(), inhalt);
        QCOMPARE(d.oeffneFilmVon(fremd, film).inhalt["fehler"].toString(), QString("film_fremd"));
        QCOMPARE(d.oeffneFilmVon(alt, film).status, 401); // das alte Gerät ist abgemeldet
        QCOMPARE(d.oeffneFilmVon({}, film).status, 401);
        const QJsonObject unbekannt{{"film", QString::fromLatin1(verschluessleFilm(inhalt, "gibt-es-nicht").toBase64(QByteArray::Base64UrlEncoding))}};
        QCOMPARE(d.oeffneFilmVon(neu, unbekannt).inhalt["fehler"].toString(), QString("film_unbekannt"));
        QCOMPARE(d.oeffneFilmVon(neu, {{"film", "TZF1"}}).inhalt["fehler"].toString(), QString("film_ungueltig"));

        // Auch nach „Sitzung beenden“ am Turnierrechner und mit neuen PINs bleibt der Film lesbar.
        const QJsonObject zweiter{{"film", QString::fromLatin1(verschluessleFilm(inhalt, neu).toBase64(QByteArray::Base64UrlEncoding))}};
        QVERIFY(d.beendeSitzung(1, "Test"));
        QCOMPARE(d.oeffneFilmVon(melde(1, "drittes"), zweiter).status, 200);
        d.erzeugePins();
        QCOMPARE(d.oeffneFilmVon(melde(1, "viertes"), film).status, 200);
    }

    void zuVieleFehlversuche()
    {
        DigiDienst d;
        qint64 uhr = 5'000'000;
        d.setzeUhr([&uhr] { return uhr; });
        d.setzeVeranstaltung(erfunden());
        const QHostAddress von("192.168.1.99");
        for (int i = 0; i < 5; ++i)
            QCOMPARE(d.anmelden({{"pin", "999999x"}, {"geraet", "x"}}, von).status, 401);
        const DigiDienst::Antwort gesperrt = d.anmelden({{"pin", d.pin(1)}, {"geraet", "x"}}, von);
        QCOMPARE(gesperrt.status, 429);
        QVERIFY(gesperrt.inhalt["sekunden"].toInt() > 0);
        QCOMPARE(d.anmelden({{"pin", d.pin(1)}, {"geraet", "y"}}, QHostAddress("192.168.1.98")).status, 200);
        uhr += 31'000;
        QCOMPARE(d.anmelden({{"pin", d.pin(1)}, {"geraet", "x"}, {"ersetzen", true}}, von).status, 200);
    }

    // R2-DS-1: Jede gültige PIN löschte die Fehlversuche der Adresse. Wer eine eigene hatte, konnte fremde ohne Ende
    // durchprobieren, wenn er sich zwischendurch anmeldete.
    void gueltigePinLoeschtFehlversucheNicht()
    {
        DigiDienst d;
        qint64 uhr = 5'000'000;
        d.setzeUhr([&uhr] { return uhr; });
        d.setzeVeranstaltung(erfunden());
        d.setzePinFreigabe(7, true, "Test");
        const QHostAddress von("192.168.1.99");
        // Vier falsche, die eigene, vier falsche, die eigene …: spätestens in der zweiten Folge ist Schluss.
        const auto probiere = [&](int grenze, const auto &falsch, const auto &eigene) {
            int versuche = 0;
            for (int folge = 0; folge < 5; ++folge) {
                for (int i = 0; i < grenze - 1; ++i, ++versuche)
                    if (falsch())
                        return versuche;
                if (!eigene())
                    return versuche;
            }
            return versuche;
        };
        const auto anmelden = [&](const QString &pin) {
            return d.anmelden({{"pin", pin}, {"geraet", "x"}, {"ersetzen", true}}, von).status;
        };
        QCOMPARE(probiere(5, [&] { return anmelden("999999x") == 429; }, [&] { return anmelden(d.pin(1)) == 200; }), 6);
        const auto fragen = [&](const QString &pin) { return d.fragePin(pin, "g", von); };
        QCOMPARE(probiere(10, [&] { return fragen("999999x").contains("sekunden"); }, [&] { return fragen(d.pin(1))["gefunden"].toBool(); }), 11);
        // Mit der Zeit vergehen sie: Wer sich ab und zu vertippt, wird nicht gesperrt.
        uhr += 31'000;
        for (int i = 0; i < 20; ++i, uhr += 16'000)
            QCOMPARE(anmelden("999999x"), 401);
        QCOMPARE(anmelden(d.pin(1)), 200);
    }

    // Mehrere Wertungsrichter hinter einer Adresse (NAT, gemeinsamer Zugangspunkt): Jeder vertippt sich einmal und kommt dann hinein.
    void vieleWertungsrichterHinterEinerAdresse()
    {
        DigiDienst d;
        qint64 uhr = 5'000'000;
        d.setzeUhr([&uhr] { return uhr; });
        Veranstaltung v = erfunden();
        for (int id = 101; id <= 112; ++id) {
            Wertungsrichter w = v.wertungsrichter.front();
            w.id = id;
            v.wertungsrichter.push_back(w);
            v.turniere[0].wertungsrichterIds.push_back(id);
        }
        d.setzeVeranstaltung(v);
        d.setzePinFreigabe(7, true, "Test");
        const QHostAddress von("192.168.1.99");
        for (int id = 101; id <= 112; ++id, uhr += 1'000) {
            const QString geraet = QString::number(id);
            QCOMPARE(d.anmelden({{"pin", "999999x"}, {"geraet", geraet}}, von).status, 401);
            QCOMPARE(d.anmelden({{"pin", d.pin(id)}, {"geraet", geraet}}, von).status, 200);
            QVERIFY(!d.fragePin("999999x", geraet, von).contains("sekunden"));
            QCOMPARE(d.fragePin(d.pin(id), geraet, von)["gefunden"].toBool(), true);
        }
    }

    void neuePinsBeendenSitzungen()
    {
        DigiDienst d;
        d.setzeVeranstaltung(erfunden());
        const QString alt = d.pin(1);
        const QString s = d.anmelden({{"pin", alt}, {"geraet", "x"}}, QHostAddress::LocalHost).inhalt["sitzung"].toString();
        d.erzeugePins();
        QCOMPARE(d.auftrag(s, -1, -1).status, 401);
        QCOMPARE(d.anmelden({{"pin", alt}, {"geraet", "x"}}, QHostAddress::LocalHost).status,
                 d.pin(1) == alt ? 200 : 401);
    }

    void kreuzsummenRundeNichtFreigebbar()
    {
        DigiDienst d;
        Veranstaltung v = erfunden();
        v.turniere[0].runden[0].eingabeart = Eingabeart::Kreuzsumme;
        d.setzeVeranstaltung(v);
        QString fehler;
        QVERIFY(d.gibFrei(7, 0, &fehler).isEmpty());
        QVERIFY(fehler.contains("Einzelkreuze"));
    }

    // Schnappschuss der Runde (Regel-Engine Schritt 6) gehört zur Freigabe:
    // ändert er sich danach, passt die Freigabe nicht mehr. Ohne Schnappschuss
    // (bzw. ohne gespeicherten Abdruck) bleibt alles wie bisher.
    void schnappschussGehoertZurFreigabe()
    {
        DigiDienst d;
        Veranstaltung v = erfunden();
        v.turniere[0].runden[0].schnappschuss.ablauf = "einzel";
        v.turniere[0].runden[0].schnappschuss.bausteine = {{Facette::Auswertung, "kreuzsumme@1", {}}};
        d.setzeVeranstaltung(v);
        QString fehler;
        const QString id = d.gibFrei(7, 0, &fehler);
        QVERIFY2(!id.isEmpty(), qPrintable(fehler));
        QCOMPARE(d.freigaben().size(), 1);
        QVERIFY(d.freigaben()[0].passt);
        QVERIFY(!d.freigaben()[0].bausteinAbdruck.empty());
        d.setzeVeranstaltung(v); // unverändert: passt weiter, gleiche ID
        QVERIFY(d.freigaben()[0].passt);
        QCOMPARE(d.gibFrei(7, 0, &fehler), id);
        v.turniere[0].runden[0].schnappschuss.wertung = "andere";
        d.setzeVeranstaltung(v);
        QVERIFY(!d.freigaben()[0].passt);
        // Ohne Schnappschuss: Abdruck leer, wie bisher.
        DigiDienst ohne;
        ohne.setzeVeranstaltung(erfunden());
        QVERIFY(!ohne.gibFrei(7, 0, &fehler).isEmpty());
        QVERIFY(ohne.freigaben()[0].bausteinAbdruck.empty());
    }

    // Regel-Engine Schritt 8: Starterbezeichnung der Wettbewerbsart. Die
    // Verwaltungsübersicht sendet „starter“ nur bei abweichender Bezeichnung
    // (Einzel-Nutzlast unverändert); Meldungen nennen „Formationen“.
    void starterbezeichnung()
    {
        Veranstaltung v = erfunden();
        v.turniere.front().runden.back().startnummern.clear(); // Endrunde ohne Starter: Meldung beim Freigeben
        {
            DigiDienst d;
            d.setzeVeranstaltung(v);
            for (const QJsonValue &r : d.rundenUebersicht())
                QVERIFY(!r.toObject().contains("starter"));
            QString fehler;
            d.gibTanzFrei(7, 1, -1, &fehler);
            QCOMPARE(fehler, QStringLiteral("Die Runde hat noch keine Paare."));
        }
        // Testregelwerk Schema 2 mit Art „Formation“ (bezeichnungen) als
        // eingebettete Fassung (nicht im Katalog).
        QFile datei(QFileInfo(QStringLiteral(__FILE__)).dir().filePath(
            QStringLiteral("../../tests/daten/regelwerke/schema2/formation-dtv.json")));
        QVERIFY2(datei.open(QIODevice::ReadOnly), qPrintable(datei.fileName()));
        Regelwerk r;
        QString ladefehler;
        QVERIFY2(ladeRegelwerk(datei.readAll(), r, &ladefehler), qPrintable(ladefehler));
        r.herkunft = Regelherkunft::Eingebettet;
        r.pruefsumme = "test-digi-formation";
        std::string fehlerText;
        QVERIFY2(registriereRegelwerk(r, &fehlerText), fehlerText.c_str());
        v.regelwerk.tso = r.fassung;
        v.regelwerk.tsoPruefsumme = r.pruefsumme;
        v.turniere.front().wettbewerbsart = "Formation";
        QCOMPARE(::tz::starterbezeichnung(v.turniere.front(), regelnDesTurniers(v, v.turniere.front())).mehrzahl,
                 std::string("Formationen"));
        DigiDienst d;
        d.setzeVeranstaltung(v);
        const QJsonArray runden = d.rundenUebersicht();
        QCOMPARE(runden.size(), 2);
        for (const QJsonValue &x : runden)
            QCOMPARE(x.toObject()["starter"].toString(), QStringLiteral("Formationen"));
        QString fehler;
        d.gibTanzFrei(7, 1, -1, &fehler);
        QCOMPARE(fehler, QStringLiteral("Die Runde hat noch keine Formationen."));
    }

    // DTV-Zertifizierung 1.9.2: Bei Formationen prüft der Turnierrechner die Kreuze gegen die Vorgabe
    // und gegen die Summen über die Wertungsgebiete (kern/punktzettel.h).
    void punkteJeWertungsgebiet()
    {
        // Mitgelieferte Regeldatei als eingebettete Fassung
        QFile datei(QFileInfo(QStringLiteral(__FILE__)).dir().filePath(QStringLiteral("../../regelwerk/dtv-tso-2027.json")));
        QVERIFY(datei.open(QIODevice::ReadOnly));
        Regelwerk regeln;
        QString ladefehler;
        QVERIFY2(ladeRegelwerk(datei.readAll(), regeln, &ladefehler), qPrintable(ladefehler));
        regeln.herkunft = Regelherkunft::Eingebettet;
        regeln.pruefsumme = "test-digi-punkte";
        std::string regelfehler;
        QVERIFY2(registriereRegelwerk(regeln, &regelfehler), regelfehler.c_str());

        Veranstaltung v = erfunden();
        v.regelwerk.tso = regeln.fassung;
        v.regelwerk.tsoPruefsumme = regeln.pruefsumme;
        Turnier &t = v.turniere.front();
        t.wettbewerbsart = "Formation";
        t.turnierform = "LT";
        t.taenze = {"Vortrag"};
        t.wertungsrichterIds = {1, 2, 3, 4};
        for (Runde &r : t.runden) {
            r.einzelvortrag = true;
            r.auslosung = {};
            r.wrGruppen = {{"untere", {"TQ", "MM"}, {1, 2}}, {"obere", {"TS", "CP"}, {}}};
        }
        t.runden[0].startnummern = {11, 12, 13, 14};
        t.runden[0].zuQualifizieren = 2;

        DigiDienst d;
        d.setzeVeranstaltung(v);
        QString fehler;
        QVERIFY(d.gibFrei(7, 0, &fehler).isEmpty()); // WR-Gruppen nicht vollständig gelost
        QCOMPARE(fehler, QStringLiteral("Die WR-Gruppen passen nicht zum Wertungsgericht: bitte neu losen."));
        for (Runde &r : t.runden)
            r.wrGruppen[1].wertungsrichterIds = {3, 4};
        d.setzeVeranstaltung(v);
        const QString id = d.gibFrei(7, 0, &fehler);
        QVERIFY2(!id.isEmpty(), qPrintable(fehler));
        const auto anmeldung = [&](int wr) {
            const QHostAddress a(QStringLiteral("127.0.0.1"));
            return d.anmelden({{"pin", d.pin(wr)}, {"geraet", QStringLiteral("g%1").arg(wr)}}, a).inhalt["sitzung"].toString();
        };
        const QString s1 = anmeldung(1), s2 = anmeldung(2), s3 = anmeldung(3);
        QVERIFY(!s1.isEmpty() && !s3.isEmpty());
        const auto auftrag = [&](const QString &s) { return d.auftrag(s, -1, -1).inhalt["runden"].toArray()[0].toObject(); };
        QCOMPARE(auftrag(s1)["gebiete"].toArray().size(), 2);
        QCOMPARE(auftrag(s1)["gebiete"].toArray()[0].toObject()["name"].toString(), QStringLiteral("Technical Quality"));
        QVERIFY(auftrag(s1)["gebiete"].toArray()[0].toObject()["null"].toBool());
        QCOMPARE(auftrag(s3)["gebiete"].toArray()[1].toObject()["kuerzel"].toString(), QStringLiteral("CP"));
        QCOMPARE(auftrag(s1)["taenze"].toArray()[0].toObject()["gruppen"].toArray().size(), 1);

        const QJsonArray unten{"TQ", "MM"};
        const auto anfrage = [&](int rev, const std::vector<int> &kreuze, const std::vector<std::vector<int>> &punkte, bool bestaetigt = false) {
            return QJsonObject{{"revision", rev}, {"werte", matrix({kreuze})}, {"gebiete", unten}, {"punkte", matrix(punkte)}, {"bestaetigt", bestaetigt}};
        };
        const std::vector<std::vector<int>> gut = {{8, 6, 9, 5}, {7, 6, 8, 6}}; // 15, 12, 17, 11
        QCOMPARE(d.speichereEntwurf(s1, id, anfrage(1, {0, 0, 0, 0}, {{8, -1, -1, -1}, {-1, -1, -1, -1}})).status, 200);
        QCOMPARE(auftrag(s1)["bogen"].toObject()["punkte"].toArray()[0].toArray()[0].toInt(), 8);
        // Werte außerhalb 1–10, 0 in MM, falsche Form
        QCOMPARE(d.sendeAb(s1, id, anfrage(2, {1, 0, 1, 0}, {{11, 6, 9, 5}, {7, 6, 8, 6}})).status, 422);
        QCOMPARE(d.sendeAb(s1, id, anfrage(2, {1, 0, 1, 0}, {{8, 6, 9, 5}, {0, 6, 8, 6}})).status, 422);
        QCOMPARE(d.sendeAb(s1, id, anfrage(2, {1, 0, 1, 0}, {{8, 6, 9}, {7, 6, 8}})).status, 422);
        // Kreuzzahl stimmt, passt aber nicht zu den Summen
        const auto falsch = d.sendeAb(s1, id, anfrage(2, {1, 1, 0, 0}, gut));
        QCOMPARE(falsch.status, 409);
        QCOMPARE(falsch.inhalt["fehler"].toString(), QStringLiteral("warnung"));
        QCOMPARE(falsch.inhalt["text"].toString(), QStringLiteral("Die Wertung passt nicht zu den Punkten."));
        QCOMPARE(falsch.inhalt["warnungen"].toArray().size(), 2);
        // Zu viele Kreuze: Vorgabe verletzt, Summen passen
        const auto zuviel = d.sendeAb(s1, id, anfrage(2, {1, 1, 1, 0}, gut));
        QCOMPARE(zuviel.status, 409);
        QCOMPARE(zuviel.inhalt["warnungen"].toArray(), QJsonArray{QStringLiteral("Vortrag: 3 statt 2 Kreuze.")});
        // Punkte fehlen oder gehören zu anderen Gebieten (WR-Gruppen neu gelost)
        QCOMPARE(d.sendeAb(s1, id, anfrage(2, {1, 0, 1, 0}, {{8, 6, 9, 5}, {7, 6, 8, -1}})).status, 409);
        QCOMPARE(d.sendeAb(s3, id, anfrage(2, {1, 0, 1, 0}, gut)).status, 409);
        QCOMPARE(d.sendeAb(s1, id, anfrage(2, {1, 0, 1, 0}, gut)).status, 200);
        QCOMPARE(d.bogen(7, 0, 1)->punkte, gut);
        QVERIFY(!d.bogen(7, 0, 1)->warnungBestaetigt);
        QVERIFY(d.rundenstand(7, 0).befunde.isEmpty());
        // Ausdrücklich bestätigt: angenommen, die Turnierleitung sieht die Abweichung
        QCOMPARE(d.sendeAb(s2, id, anfrage(1, {1, 1, 0, 0}, {{0, 6, 9, 5}, {7, 6, 8, 6}}, true)).status, 200);
        QVERIFY(d.bogen(7, 0, 2)->warnungBestaetigt);
        QVERIFY(d.rundenstand(7, 0).befunde.join(u'\n').contains(QStringLiteral("Nr. 11 hat 7 Punkte und ein Kreuz, Nr. 13 hat 17 Punkte und keines.")));
        QVERIFY(!d.rundenstand(7, 0).befunde.join(u'\n').contains(QStringLiteral("Lift"))); // erst 1 von 2
        // Mehrzahl der unteren Wertungsrichter gibt 0 in TQ (G I 17.6)
        QVERIFY(d.entsperreBogen(7, 0, 1, QStringLiteral("Test"), QStringLiteral("Test")));
        const QString neu = anmeldung(1);
        QCOMPARE(d.sendeAb(neu.isEmpty() ? s1 : neu, id, anfrage(3, {0, 1, 1, 0}, {{0, 6, 9, 5}, {7, 6, 8, 6}})).status, 200);
        QVERIFY(d.rundenstand(7, 0).befunde.join(u'\n').contains(QStringLiteral("Nr. 11: 2 von 2 Wertungsrichtern geben 0 Punkte in TQ (Lift).")));
        // App ohne Punkteingabe: keine Rückfrage am Gerät, Hinweis an die Turnierleitung
        QCOMPARE(d.sendeAb(s3, id, {{"revision", 2}, {"werte", matrix({{1, 0, 1, 0}})}}).status, 200);
        QVERIFY(d.rundenstand(7, 0).befunde.join(u'\n').contains(QStringLiteral("Punkte je Wertungsgebiet fehlen bei Nr. 11, 12, 13, 14.")));

        // Übersteht einen Neustart
        QTemporaryDir dir;
        const QString ablage = dir.filePath(QStringLiteral("v.json"));
        d.setzeAblage(ablage);
        QVERIFY(d.speichereAblage());
        DigiDienst nach;
        nach.setzeVeranstaltung(v);
        nach.setzeAblage(ablage);
        QVERIFY(nach.bogen(7, 0, 2) && nach.bogen(7, 0, 2)->punkte.size() == 2 && nach.bogen(7, 0, 2)->gebiete.front() == "TQ");

        // Endrunde: Plätze gegen die Summen
        const QString ende = d.gibFrei(7, 1, &fehler);
        QVERIFY2(!ende.isEmpty(), qPrintable(fehler));
        const std::vector<std::vector<int>> drei = {{8, 6, 9}, {7, 6, 8}};
        QCOMPARE(d.sendeAb(s2, ende, anfrage(1, {1, 3, 2}, drei)).status, 409);
        QCOMPARE(d.sendeAb(s2, ende, anfrage(1, {2, 3, 1}, drei)).status, 200);
    }

    // WDSF 7.17 und 7.21: Merkpunkte (alle Turniere) nur am Gerät, fehlendes Paar melden, der Bogen wächst mit.
    void fehlendesPaarMelden()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere[0];
        const std::vector<int> felder = t.runden[0].startnummern;
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        m_freigabeVorrunde = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde;
        const QJsonObject national = sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject();
        QVERIFY(national["merkpunkte"].toBool() && !national.contains("paarMelden"));
        // Rückmeldung 2027-01-01: Merkpunkte dürfen auf Nachfrage Kreuze auffüllen, bei allen Verbänden. 7.7 der WDSF verbietet nur das Umwandeln von selbst.
        QVERIFY(national["merkKreuze"].toBool());
        const std::string verband = t.verband;
        t.verband = "TAF";
        m_server.setzeVeranstaltung(v);
        QVERIFY(sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject()["merkKreuze"].toBool());
        t.verband = verband;
        m_server.setzeVeranstaltung(v);
        QCOMPARE(sende("POST", pfad + "/paar", {{"startnummer", 999}}, a).status, 409); // DTV: gibt es nicht
        t.zulassung = "WDSF";
        Meldung m = t.meldungen.front();
        m.startnummer = felder.front() + 500;
        m.anwesenheit = Anwesenheit::FehltUnentschuldigt;
        t.meldungen.push_back(m);
        m_server.setzeVeranstaltung(v);
        const QJsonObject runde = sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject();
        QVERIFY(runde["merkpunkte"].toBool() && runde["paarMelden"].toBool() && runde["merkKreuze"].toBool());
        QSignalSpy gemeldet(&m_server.digi(), &DigiDienst::paarFehlt);
        QCOMPARE(sende("POST", pfad + "/paar", {{"startnummer", felder.front()}}, a).status, 422);
        QCOMPARE(sende("POST", pfad + "/paar", {{"startnummer", 9999}}, a).status, 422);
        QCOMPARE(gemeldet.size(), 0);
        QCOMPARE(sende("POST", pfad + "/paar", {{"startnummer", m.startnummer}}, a).status, 200);
        QCOMPARE(gemeldet.size(), 1);
        QCOMPARE(gemeldet[0][3].toInt(), m.startnummer);

        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 20}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}})}}, a).status, 200);
        const int revision = m_server.digi().bogen(7, 0, 1)->revision;
        QVERIFY(nimmFehlendesPaarAuf(t, 0, m.startnummer));
        QVERIFY(!nimmFehlendesPaarAuf(t, 0, m.startnummer));
        QVERIFY(startet(t.meldungen.back()));
        QVERIFY(t.runden[0].nachgerueckt.empty());
        m_server.setzeVeranstaltung(v);
        const QString neu = m_server.digi().gibFrei(7, 0);
        QVERIFY(!neu.isEmpty() && neu != m_freigabeVorrunde);
        const DigiBogen *b = m_server.digi().bogen(7, 0, 1);
        QVERIFY(b);
        QCOMPARE(b->freigabeId, neu);
        QCOMPARE(b->startnummern, t.runden[0].startnummern);
        QCOMPARE(b->werte, (std::vector<std::vector<int>>{{1, 0, 1, 0, 1, 0, 0}, {0, 1, 0, 1, 1, 0, 0}}));
        QVERIFY(b->revision > revision);
        const QJsonArray runden = sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray();
        QCOMPARE(runden[0].toObject()["bogen"].toObject()["werte"].toArray()[0].toArray().size(), 7);
    }

    // WDSF-Zertifizierung 7.20, TSO F I 6.7.5: Mehrere Paare auf dem letzten Platz, wenn sie aufgehört haben zu tanzen.
    void mehrereLetzte()
    {
        const auto vorlage = [](const char *zulassung) {
            Veranstaltung v = erfunden();
            v.turniere[0].zulassung = zulassung;
            return v;
        };
        for (const char *zulassung : {"", "WDSF"}) {
            m_server.digi().zuruecksetzen();
            m_server.setzeVeranstaltung(vorlage(zulassung));
            const QString freigabe = m_server.digi().gibFrei(7, 1);
            QVERIFY(!freigabe.isEmpty());
            const QString a = anmelden(1, "gA");
            QCOMPARE(sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject()["mehrereLetzte"].toBool(), true);
            const QString pfad = "/api/digi/v1/runde/" + freigabe + "/absenden";
            const auto werte = matrix({{3, 1, 3}, {2, 1, 3}});
            Http h = sende("POST", pfad, {{"werte", werte}}, a);
            QCOMPARE(h.status, 409); // erst mit Rückfrage
            QCOMPARE(h.json["fehler"].toString(), QString("warnung"));
            QCOMPARE(h.json["warnungen"].toArray().size(), 1);
            // Doppelt vergeben, aber nicht hinten: bleibt ein Fehler, auch bestätigt.
            QCOMPARE(sende("POST", pfad, {{"werte", matrix({{1, 1, 3}, {2, 1, 3}})}, {"bestaetigt", true}}, a).status, 422);
            h = sende("POST", pfad, {{"werte", werte}, {"bestaetigt", true}}, a);
            QCOMPARE(h.status, 200);
            QCOMPARE(m_server.digi().veranstaltung().turniere[0].runden[1].wertungen[0][0][0], 3);
        }
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(erfunden());
    }

    // TSO F I 6.7.2: In jeder Runde kann der Wertungsrichter „L“ werten; Kreuze bleiben, wie sie sind.
    void liftInDerVorrunde()
    {
        DigiDienst &d = m_server.digi();
        d.zuruecksetzen();
        m_server.setzeVeranstaltung(mitTso(erfunden()));
        const QString freigabe = d.gibFrei(7, 0);
        const QString a = anmelden(1, "gA"), b = anmelden(2, "gB");
        const QString pfad = "/api/digi/v1/runde/" + freigabe;
        const auto ohneLift = matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}});
        const auto kreuze = matrix({{1, 1, 1, 0, 1, 0}, {0, 1, 1, 1, 1, 0}}); // je eins zu viel, das „L“ an die Stelle eines Kreuzes setzt
        const auto runde = [&](const QString &s) { return sende("GET", "/api/digi/v1/auftrag", {}, s).json["runden"].toArray()[0].toObject(); };
        QVERIFY(runde(a)["lift"].toBool());
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 1}, {"werte", kreuze}, {"lifts", matrix({{12, 11, 12}, {}})}}, a).status, 200);
        QCOMPARE(d.bogen(7, 0, 1)->lifts, (std::vector<std::vector<int>>{{11, 12}, {}}));
        QCOMPARE(runde(a)["bogen"].toObject()["lifts"].toArray(), matrix({{11, 12}, {}}));
        // Unbekannte Startnummer oder falsche Zahl der Tänze: abgelehnt.
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 2}, {"werte", kreuze}, {"lifts", matrix({{99}, {}})}}, a).status, 422);
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 2}, {"werte", kreuze}, {"lifts", matrix({{11}})}}, a).status, 422);
        // Eine Digi-App ohne Liftwertung nennt keine: Was schon dasteht, bleibt.
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 3}, {"werte", kreuze}}, a).status, 200);
        QCOMPARE(d.bogen(7, 0, 1)->lifts, (std::vector<std::vector<int>>{{11, 12}, {}}));
        // Bestätigter Tanz: Auch ein „L“ ist dann fest.
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 4}, {"werte", kreuze}, {"lifts", matrix({{11}, {}})}, {"fest", QJsonArray{runde(a)["taenze"].toArray()[0].toObject()["stand"], 0}}}, a).status, 200);
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 5}, {"werte", kreuze}, {"lifts", QJsonArray()}}, a).json["fehler"].toString(), QString("tanz_bestaetigt"));
        QCOMPARE(sende("PUT", pfad + "/entwurf", {{"revision", 5}, {"werte", kreuze}, {"lifts", matrix({{11}, {14}})}}, a).status, 200);

        // „L“ zählt nicht als Kreuz: Sonst fehlt eins, und der Turnierrechner fragt nach.
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", matrix({{1, 1, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}})}, {"lifts", matrix({{11}, {14}})}}, a).json["fehler"].toString(), QString("warnung"));
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", kreuze}, {"lifts", matrix({{11}, {14}})}}, a).status, 200);
        const auto r = [&]() -> const Runde & { return d.veranstaltung().turniere[0].runden[0]; };
        QCOMPARE(r().lifts.size(), std::size_t(2));
        QCOMPARE(r().wertungen[0][0][0], 0); // „L“ statt Kreuz
        QCOMPARE(r().wertungen[0][2][0], 1);
        QVERIFY(sende("POST", pfad + "/absenden", {{"revision", 6}, {"werte", kreuze}, {"lifts", matrix({{11}, {14}})}}, a).json["wiederholt"].toBool());
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 7}, {"werte", kreuze}, {"lifts", QJsonArray()}}, a).status, 409);
        // Einer von dreien ist ein Hinweis, zwei sind die Mehrheit.
        QVERIFY(d.rundenstand(7, 0).befunde.contains("Langsamer Walzer, Nr. 11: 1 von 3 Wertungsrichtern werten Lift."));
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 1}, {"werte", matrix({{1, 1, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}})}, {"lifts", matrix({{11}, {}})}}, b).status, 200);
        QCOMPARE(r().lifts.size(), std::size_t(3));
        QVERIFY(d.rundenstand(7, 0).befunde.contains("Langsamer Walzer, Nr. 11: 2 von 3 Wertungsrichtern werten Lift. Disqualifikation Pflicht (TSO F I 6.7.2)."));
        // Wieder geöffnet: Die Lifts dieses Wertungsrichters verlassen die Runde, der Bogen behält sie.
        QVERIFY(d.entsperreBogen(7, 0, 1, "Verschrieben", "Testleitung"));
        Veranstaltung v = d.veranstaltung(); // die Runde ändert das Hauptfenster
        nimmBogenHeraus(v, 7, 0, 1, -1, "2026-12-28T10:05:00", "Verschrieben", "Testleitung");
        QCOMPARE(v.turniere[0].runden[0].lifts.size(), std::size_t(1));
        QCOMPARE(v.turniere[0].runden[0].lifts[0].wertungsrichterId, 2);
        QCOMPARE(d.bogen(7, 0, 1)->lifts, (std::vector<std::vector<int>>{{11}, {14}}));
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 20}, {"werte", ohneLift}, {"lifts", QJsonArray()}}, a).status, 200);
        QCOMPARE(r().lifts.size(), std::size_t(1));
    }

    // Finale mit Solotänzen unter Skating: Das Gerät bekommt die Startfolge des Solotanzes, der Gruppentanz keine.
    void solofolgeImAuftrag()
    {
        Veranstaltung v = erfunden();
        Turnier &t = v.turniere.front();
        Runde &r = t.runden[1];
        r.solotaenze = {"Quickstep"};
        QVERIFY(setzeSolofolgen(t, r, {{13, 11, 12}}, ""));
        DigiDienst d;
        d.setzeVeranstaltung(v);
        QString fehler;
        QVERIFY2(!d.gibFrei(7, 1, &fehler).isEmpty(), qPrintable(fehler));
        const QString s = d.anmelden({{"pin", d.pin(1)}, {"geraet", "g1"}}, QHostAddress(QStringLiteral("127.0.0.1"))).inhalt["sitzung"].toString();
        const QJsonArray taenze = d.auftrag(s, -1, -1).inhalt["runden"].toArray()[0].toObject()["taenze"].toArray();
        QCOMPARE(taenze.size(), 2);
        QVERIFY(!taenze[0].toObject().contains("solofolge") && !taenze[0].toObject().contains("solo"));
        QCOMPARE(taenze[1].toObject()["solofolge"].toArray(), (QJsonArray{13, 11, 12}));
    }

    // In der Endrunde hat das Paar mit „L“ keinen Platz und zählt als Letztes, die übrigen teilen sich die Plätze davor.
    void liftInDerEndrunde()
    {
        DigiDienst &d = m_server.digi();
        d.zuruecksetzen();
        m_server.setzeVeranstaltung(mitTso(erfunden()));
        const QString freigabe = d.gibFrei(7, 1);
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + freigabe + "/absenden";
        QCOMPARE(sende("POST", pfad, {{"werte", matrix({{1, 3, 2}, {2, 1, 3}})}, {"lifts", matrix({{12}, {}})}}, a).status, 200);
        const Turnier &t = d.veranstaltung().turniere[0];
        QCOMPARE(t.runden[1].wertungen[0][0][0], 1);
        QCOMPARE(t.runden[1].wertungen[0][2][0], 2);
        QVERIFY(feldIstLift(t, t.runden[1], 0, 1, 0));
        QVERIFY(!feldIstLift(t, t.runden[1], 1, 1, 0));
        QCOMPARE(d.bogen(7, 1, 1)->werte[0], (std::vector<int>{1, 0, 2}));
    }

    // Rückmeldung 2027-01-01: Neben einem Lift gibt es den letzten Platz der Runde weiter, auch für ein Paar, das
    // aufgehört hat zu tanzen. Wie jeder geteilte letzte Platz erst nach Rückfrage.
    void letzterPlatzNebenLift()
    {
        DigiDienst &d = m_server.digi();
        d.zuruecksetzen();
        m_server.setzeVeranstaltung(mitTso(erfunden()));
        const QString freigabe = d.gibFrei(7, 1);
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + freigabe;
        const auto sendeAb = [&](const QJsonArray &werte, bool bestaetigt) {
            return sende("POST", pfad + "/absenden", {{"revision", 5}, {"werte", werte}, {"lifts", matrix({{12}, {}})}, {"bestaetigt", bestaetigt}}, a);
        };
        // Eine Lücke davor oder alle auf dem letzten Platz: falsch, auch bestätigt.
        for (const QJsonArray &werte : {matrix({{2, 0, 3}, {2, 1, 3}}), matrix({{3, 0, 3}, {2, 1, 3}}), matrix({{1, 0, 1}, {2, 1, 3}})})
            QCOMPARE(sendeAb(werte, true).status, 422);
        const QJsonArray werte = matrix({{1, 0, 3}, {2, 1, 3}});
        const Http h = sendeAb(werte, false);
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("warnung"));
        QVERIFY(h.json["warnungen"].toArray()[0].toString().contains("Platz 3 für 2 Paare, Lift mitgezählt"));
        const Http gut = sendeAb(werte, true);
        QCOMPARE(gut.status, 200);
        QCOMPARE(gut.json["fertig"].toInt(), 2);
        QCOMPARE(d.bogen(7, 1, 1)->werte[0], (std::vector<int>{1, 0, 3}));
        const Turnier &t = d.veranstaltung().turniere[0];
        QCOMPARE(t.runden[1].wertungen[0][2][0], 3);
        QVERIFY(feldIstLift(t, t.runden[1], 0, 1, 0));
    }

    // WDSF, Formation und absolute Wertung kennen das „L“ des Wertungsrichters nicht.
    void keinLiftBeiWdsf()
    {
        Veranstaltung v = erfunden();
        v.turniere[0].zulassung = "WDSF";
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        const QString freigabe = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA");
        QVERIFY(!sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject().contains("lift"));
        QCOMPARE(sende("PUT", "/api/digi/v1/runde/" + freigabe + "/entwurf", {{"revision", 1}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 0, 0, 0, 0, 0}})}, {"lifts", matrix({{11}, {}})}}, a).status, 200);
        QVERIFY(m_server.digi().bogen(7, 0, 1)->lifts.empty());
    }

    // WDSF-Zertifizierung 7.18: Bei WDSF-Turnieren hilft auch „Trotzdem bestätigen“ nicht.
    void kreuzzahlMussBeiWdsfStimmen()
    {
        Veranstaltung v = erfunden();
        v.turniere[0].zulassung = "WDSF";
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        m_freigabeVorrunde = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA");
        const QString pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde + "/absenden";
        QVERIFY(sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject()["kreuzzahlFest"].toBool());
        const Http h = sende("POST", pfad, {{"revision", 6}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0}})}, {"bestaetigt", true}}, a);
        QCOMPARE(h.status, 422);
        QCOMPARE(h.json["fehler"].toString(), QString("kreuzzahl"));
        QVERIFY(h.json["meldungen"].toArray()[0].toString().contains("Quickstep"));
        const DigiBogen *b = m_server.digi().bogen(7, 0, 1);
        QVERIFY(!b || !b->abgesendet);
        QCOMPARE(sende("POST", pfad, {{"revision", 7}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 1, 0}})}}, a).status, 200);
    }

    // Battle: In jeder Paarung bekommt einer das Kreuz (TAF E.1.7.4).
    void einKreuzJeBegegnung()
    {
        Veranstaltung v = erfunden();
        v.turniere[0].runden[0].begegnungen = true;
        v.turniere[0].runden[0].auslosung.gruppen = {{{11, 12}, {13, 14}, {15, 16}}, {{11, 12}, {13, 14}, {15, 16}}};
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        m_freigabeVorrunde = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA"), pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde;
        const QJsonObject battle = sende("GET", "/api/digi/v1/auftrag", {}, a).json["runden"].toArray()[0].toObject();
        QVERIFY(battle["begegnungen"].toBool() && !battle.contains("merkKreuze"));
        const QJsonArray falsch = matrix({{1, 1, 1, 0, 0, 0}, {1, 0, 1, 0, 1, 0}}), richtig = matrix({{1, 0, 1, 0, 0, 1}, {1, 0, 1, 0, 1, 0}});
        // Bestätigt gilt der falsche Tanz nicht, sonst ließe er sich nicht mehr berichtigen.
        const Http entwurf = sende("PUT", pfad + "/entwurf", {{"revision", 1}, {"werte", falsch}, {"fest", QJsonArray{4, 4}}}, a);
        QCOMPARE(entwurf.status, 200);
        QCOMPARE(m_server.digi().bogen(7, 0, 1)->fest.front(), 0);
        const Http h = sende("POST", pfad + "/absenden", {{"revision", 2}, {"werte", falsch}, {"bestaetigt", true}}, a);
        QCOMPARE(h.status, 422);
        QCOMPARE(h.json["meldungen"].toArray().size(), 1);
        QVERIFY(h.json["meldungen"].toArray()[0].toString().contains("Nr. 11 gegen Nr. 12"));
        QCOMPARE(sende("POST", pfad + "/absenden", {{"revision", 3}, {"werte", richtig}}, a).status, 200);
    }

    // Ein Kreuz für ein Paar, das gar nicht angetreten ist, fällt beim Absenden auf und zählt erst nach Bestätigung als abgegeben.
    void kreuzFuerNichtAngetretenes()
    {
        Veranstaltung v = erfunden();
        const int soll = v.turniere[0].runden[0].zuQualifizieren;
        QCOMPARE(soll, 3);
        Rundenausfall x;
        x.startnummer = 12;
        v.turniere[0].runden[0].ausfaelle = {x};
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        m_freigabeVorrunde = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA"), pfad = "/api/digi/v1/runde/" + m_freigabeVorrunde + "/absenden";
        const QJsonArray mit = matrix({{1, 1, 1, 0, 0, 0}, {1, 0, 1, 0, 1, 0}});
        const Http h = sende("POST", pfad, {{"revision", 1}, {"werte", mit}}, a);
        QCOMPARE(h.status, 409);
        QCOMPARE(h.json["fehler"].toString(), QString("warnung"));
        QVERIFY(h.json["warnungen"].toArray()[0].toString().contains("12"));
        QCOMPARE(sende("POST", pfad, {{"revision", 2}, {"werte", mit}, {"bestaetigt", true}}, a).status, 200);
    }

    // Ein Tanz fällt weg: Die Kreuze der übrigen Tänze bleiben, zu bestätigen ist neu.
    void weggelassenerTanzBehaeltKreuze()
    {
        Veranstaltung v = erfunden();
        m_server.digi().zuruecksetzen();
        m_server.setzeVeranstaltung(v);
        m_freigabeVorrunde = m_server.digi().gibFrei(7, 0);
        const QString a = anmelden(1, "gA");
        QCOMPARE(sende("PUT", "/api/digi/v1/runde/" + m_freigabeVorrunde + "/entwurf",
                       {{"revision", 1}, {"werte", matrix({{1, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 1}})}, {"fest", QJsonArray{4, 4}}}, a).status, 200);
        const std::vector<std::string> alle = effektiveTaenze(v.turniere[0], v.turniere[0].runden[0]);
        QCOMPARE(alle.size(), std::size_t(2));
        Veranstaltung ohne = v;
        ohne.turniere[0].runden[0].taenze = {alle[1]};
        ohne.turniere[0].runden[0].auslosung.gruppen.erase(ohne.turniere[0].runden[0].auslosung.gruppen.begin());
        m_server.setzeVeranstaltung(ohne);
        QVERIFY(!m_server.digi().gibFrei(7, 0).isEmpty());
        const DigiBogen *b = m_server.digi().bogen(7, 0, 1);
        QVERIFY(b);
        QCOMPARE(b->werte, (std::vector<std::vector<int>>{{0, 1, 0, 1, 0, 1}}));
        QVERIFY(b->fest.empty());
        QCOMPARE(b->revision, 2);
        // Kommt er wieder dazu, ist nur er leer.
        m_server.setzeVeranstaltung(v);
        QVERIFY(!m_server.digi().gibFrei(7, 0).isEmpty());
        QCOMPARE(m_server.digi().bogen(7, 0, 1)->werte, (std::vector<std::vector<int>>{{0, 0, 0, 0, 0, 0}, {0, 1, 0, 1, 0, 1}}));
    }

    void cleanupTestCase() { m_server.stoppe(); }
};

QTEST_GUILESS_MAIN(TstDigi)
#include "tst_digi.moc"
