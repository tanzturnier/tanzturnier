// Self-Service-Check-in: Suche und Verweis an den Schalter, Kopplung, Trennung
// vom Tablet der Turnierleitung und Buchung. Alle Daten sind erfunden; der
// Kopplungscode ist ein Testwert.
#include "server/checkinterminal.h"
#include "server/leitungszugang.h"
#include "server/webserver.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTest>

using namespace tz;

namespace {

const QString kTestCode = QStringLiteral("TESTCODE");
const std::string kTag = "2026-12-20";

void starter(Veranstaltung &v, int id, const char *herr, const char *dame, const char *verein = "TC Beispiel")
{
    Starter s;
    s.id = id;
    s.partner.vorname = "Pat";
    s.partner.nachname = herr;
    s.partner.dtvId = "DE1000" + std::to_string(id);
    s.partnerin.vorname = "Kim";
    s.partnerin.nachname = dame;
    s.verein.name = verein;
    v.starter.push_back(s);
}

void melde(Turnier &t, int starterId, int nr, Anwesenheit a = Anwesenheit::Offen)
{
    Meldung m;
    m.starterId = starterId;
    m.startnummer = nr;
    m.anwesenheit = a;
    t.meldungen.push_back(m);
}

// Zwei Turniere heute, eines morgen. Paar 1 „Müller/Groß“ tanzt alle drei.
Veranstaltung veranstaltung(const std::string &heute = kTag, const std::string &morgen = "2026-12-21")
{
    Veranstaltung v;
    v.kennung = "terminal-test";
    v.titel = "Frühlingsball (Testdaten)";
    v.checkin.codeSchluessel = "testgeheimnis";
    v.datumVon = heute;
    v.datumBis = morgen;
    starter(v, 1, "Müller", "Groß");
    starter(v, 2, "Muster", "Probe");
    starter(v, 3, "Muster", "Beispiel", "TSC Musterstadt");
    starter(v, 4, "Morgen", "Erst");
    Wertungsrichter w;
    w.id = 1;
    w.kennung = "A";
    w.name = "Wera Wertung";
    w.verbandsId = "WR-77";
    v.wertungsrichter.push_back(w);
    for (int id = 1; id <= 3; ++id) {
        Turnier t;
        t.id = id;
        t.titel = "Turnier " + std::to_string(id);
        t.datum = id == 3 ? morgen : heute;
        t.uhrzeit = "10:00";
        t.taenze = {"Langsamer Walzer"};
        v.turniere.push_back(t);
    }
    for (int i = 0; i < 3; ++i)
        melde(v.turniere[static_cast<std::size_t>(i)], 1, 11);
    melde(v.turniere[0], 2, 12);
    melde(v.turniere[0], 3, 13);
    melde(v.turniere[2], 4, 14);
    return v;
}

QString art(const Veranstaltung &v, const QString &eingabe, const Terminaleinstellung &e = {})
{
    const QJsonObject o = terminalSuche(v, kTag, e, eingabe);
    return o["art"].toString() == QLatin1String("paar") ? QStringLiteral("paar%1").arg(o["paar"]["id"].toInt()) : o["art"].toString();
}

QJsonObject turnierIm(const QJsonObject &paar, int id)
{
    for (const QJsonValue &t : paar["turniere"].toArray())
        if (t["id"].toInt() == id)
            return t.toObject();
    return {};
}

} // namespace

class TstTerminal : public QObject {
    Q_OBJECT

private:
    struct Antwort {
        int status = 0;
        QByteArray inhalt;
        QJsonObject json() const { return QJsonDocument::fromJson(inhalt).object(); }
    };
    QNetworkAccessManager m_netz;

    Antwort anfrage(quint16 port, const QString &pfad, const QString &sitzung = {}, const QByteArray &post = {})
    {
        QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(pfad)));
        if (!sitzung.isEmpty())
            req.setRawHeader("Authorization", "Bearer " + sitzung.toLatin1());
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        QNetworkReply *r = post.isNull() ? m_netz.get(req) : m_netz.post(req, post);
        QSignalSpy fertig(r, &QNetworkReply::finished);
        if (!fertig.wait(5000))
            qFatal("Zeitüberschreitung");
        Antwort a{r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), r->readAll()};
        r->deleteLater();
        return a;
    }

    static quint16 starte(Webserver &s)
    {
        for (int versuch = 0; versuch < 20; ++versuch) {
            QTcpServer probe;
            if (!probe.listen(QHostAddress::LocalHost, 0))
                continue;
            const quint16 p = probe.serverPort();
            probe.close();
            if (s.starte(p))
                return p;
        }
        return 0;
    }

    QString kopple(quint16 port, const QString &weg)
    {
        return anfrage(port, QStringLiteral("/api/kopplung/") + weg, {}, R"({"code":"TESTCODE","geraet":"Eingang"})").json()["sitzung"].toString();
    }

private slots:
    void sucheFindetDasPaar()
    {
        const Veranstaltung v = veranstaltung();
        for (const char *e : {"Müller", "mueller", "MULLER", "Groß", "gross", "Pat Müller", "müller groß", "11", "DE10001", "de10001", " Müller "})
            QCOMPARE(art(v, QString::fromUtf8(e)), QStringLiteral("paar1"));
        QCOMPARE(art(v, QString::fromStdString(checkincodeStarter(v, 1))), QStringLiteral("paar1")); // gedruckter Code
        QCOMPARE(art(v, QStringLiteral("TZ-S-1")), QStringLiteral("paar1")); // alte Liste, so viel wert wie die Startnummer
        QCOMPARE(art(v, QStringLiteral("TZ-S-1BCDFG")), QStringLiteral("altcode"));
        QCOMPARE(art(v, QStringLiteral("  ")), QStringLiteral("leer"));
        QCOMPARE(art(v, QStringLiteral("Pat")), QStringLiteral("keine")); // nur Vorname reicht nicht
        QCOMPARE(art(v, QStringLiteral("Mü")), QStringLiteral("keine"));  // zu kurz
        QCOMPARE(art(v, QStringLiteral("Morgen")), QStringLiteral("keine")); // tanzt erst am nächsten Tag
        QCOMPARE(art(v, QStringLiteral("TZ-S-4")), QStringLiteral("keine"));
        QCOMPARE(art(v, QStringLiteral("0")), QStringLiteral("keine"));
        QCOMPARE(art(v, QStringLiteral("WR-77")), QStringLiteral("wertungsrichter"));
    }

    // Gesperrte Paare und Wertungsrichter findet die Suche nicht; wer noch keine Startnummer hat, ist nicht „0“.
    void sucheFindetNicht()
    {
        Veranstaltung v = veranstaltung();
        QCOMPARE(art(v, QString::fromStdString(checkincodeWertungsrichter(v, 1))), QStringLiteral("wertungsrichter"));
        v.turniere[0].meldungen[1].startnummer = 0;
        QCOMPARE(art(v, QStringLiteral("0")), QStringLiteral("keine"));
        v.starter[0].gesperrt = true;
        QCOMPARE(art(v, QStringLiteral("Müller")), QStringLiteral("keine"));
        QCOMPARE(art(v, QStringLiteral("DE10001")), QStringLiteral("keine"));
        v.starter[1].gesperrt = true; // von zweien mit demselben Namen bleibt eines
        QCOMPARE(art(v, QStringLiteral("Muster")), QStringLiteral("paar3"));
    }

    void mehrereTreffer()
    {
        Veranstaltung v = veranstaltung();
        const QJsonObject o = terminalSuche(v, kTag, {}, QStringLiteral("Muster"));
        QCOMPARE(o["art"].toString(), QStringLiteral("auswahl"));
        QCOMPARE(o["treffer"].toArray().size(), 2);
        // Zum Unterscheiden genügen Name und Verein; mehr verrät das Terminal nicht.
        QCOMPARE(o["treffer"][0].toObject().keys(), (QStringList{"id", "name", "verein"}));
        for (int i = 0; i < kTerminalTreffer; ++i) {
            starter(v, 100 + i, "Muster", "Weitere");
            melde(v.turniere[0], 100 + i, 100 + i);
        }
        QCOMPARE(terminalSuche(v, kTag, {}, QStringLiteral("Muster")), (QJsonObject{{"art", "viele"}}));
    }

    void nurMitKennung()
    {
        const Veranstaltung v = veranstaltung();
        const Terminaleinstellung e{true, false, {}};
        QCOMPARE(art(v, QStringLiteral("Müller"), e), QStringLiteral("keine"));
        QCOMPARE(art(v, QStringLiteral("11"), e), QStringLiteral("keine"));
        QCOMPARE(art(v, QStringLiteral("DE10001"), e), QStringLiteral("paar1"));
        QCOMPARE(art(v, QString::fromStdString(checkincodeStarter(v, 1)), e), QStringLiteral("paar1"));
        // Hochzählen hilft nicht.
        for (const char *c : {"TZ-S-1", "TZ-S-2", "TZ-S-1BCDFG", "TZ-S-99"})
            QCOMPARE(art(v, QString::fromLatin1(c), e), QStringLiteral("altcode"));
    }

    void wasAnDenSchalterGeht()
    {
        Veranstaltung v = veranstaltung();
        QJsonObject p = terminalPaar(v, kTag, {}, 1);
        QCOMPARE(p["turniere"].toArray().size(), 2); // das Turnier morgen fehlt
        QCOMPARE(turnierIm(p, 1)["lage"].toString(), QStringLiteral("offen"));

        v.turniere[0].meldungen[0].anwesenheit = Anwesenheit::FehltEntschuldigt;
        v.turniere[1].runden.emplace_back();
        p = terminalPaar(v, kTag, {}, 1);
        QCOMPARE(turnierIm(p, 1)["warum"].toString(), QStringLiteral("abwesend"));
        QCOMPARE(turnierIm(p, 2)["warum"].toString(), QStringLiteral("begonnen"));
        QVERIFY(!terminalBuchung(v, kTag, {}, 1, {1, 2, 3}, "2026-12-20T09:00:00"));
        QVERIFY(terminalPaar(v, kTag, {}, 4).isEmpty());
        QVERIFY(terminalPaar(v, kTag, {}, 999).isEmpty());
    }

    void offenesStartgeld()
    {
        Veranstaltung v = veranstaltung();
        for (Turnier &t : v.turniere)
            t.startgeld = 1000;
        QJsonObject p = terminalPaar(v, kTag, {}, 1);
        QVERIFY(p["startgeldOffen"].toBool());
        QCOMPARE(turnierIm(p, 1)["warum"].toString(), QStringLiteral("startgeld"));
        QVERIFY(!terminalBuchung(v, kTag, {}, 1, {1}, "2026-12-20T09:00:00"));
        const Terminaleinstellung e{false, true, {}};
        QCOMPARE(turnierIm(terminalPaar(v, kTag, e, 1), 1)["lage"].toString(), QStringLiteral("offen"));
        QVERIFY(terminalBuchung(v, kTag, e, 1, {1}, "2026-12-20T09:00:00"));
    }

    void buchungNurGewaehlte()
    {
        Veranstaltung v = veranstaltung();
        const auto b = terminalBuchung(v, kTag, {}, 1, {2, 3, 77}, "2026-12-20T09:15:00"); // 3 ist morgen
        QVERIFY(b);
        QCOMPARE(b->eintraege.size(), std::size_t(1));
        QCOMPARE(b->eintraege[0].turnierId, 2);
        QCOMPARE(bucheCheckin(v, *b), std::string());
        const QJsonObject p = terminalPaar(v, kTag, {}, 1);
        QCOMPARE(turnierIm(p, 2)["lage"].toString(), QStringLiteral("da"));
        QCOMPARE(turnierIm(p, 2)["um"].toString(), QStringLiteral("09:15"));
        QCOMPARE(turnierIm(p, 1)["lage"].toString(), QStringLiteral("offen"));
    }

    void kopplungGiltBisZumEnde()
    {
        qint64 uhr = QDateTime(QDate(2026, 12, 20), QTime(9, 0)).toMSecsSinceEpoch();
        Leitungszugang terminal, tablet;
        terminal.setzeBisVeranstaltungsende(true);
        QStringList sitzungen;
        for (Leitungszugang *z : {&terminal, &tablet}) {
            z->setzeUhr([&] { return uhr; });
            z->setzeVeranstaltung(veranstaltung());
            z->setzeCode(kTestCode);
            sitzungen << z->koppeln(kTestCode, {}, QHostAddress(QStringLiteral("192.168.1.50"))).sitzung;
        }
        uhr = QDateTime(QDate(2026, 12, 21), QTime(12, 0)).toMSecsSinceEpoch(); // zweiter Tag
        QVERIFY(terminal.pruefe(sitzungen[0]));
        QVERIFY(!tablet.pruefe(sitzungen[1]));
        uhr = QDateTime(QDate(2026, 12, 22), QTime(5, 1)).toMSecsSinceEpoch();
        QVERIFY(!terminal.pruefe(sitzungen[0]));
    }

    void ueberHttp()
    {
        const std::string heute = QDate::currentDate().toString(Qt::ISODate).toStdString();
        Veranstaltung v = veranstaltung(heute, QDate::currentDate().addDays(1).toString(Qt::ISODate).toStdString());
        Webserver s;
        s.setzeVeranstaltung(v);
        s.setzeTerminal({false, false, QStringLiteral("Startnummern am Schalter")});
        s.terminals().setzeCode(kTestCode);
        s.leitung().setzeCode(kTestCode);
        const quint16 port = starte(s);
        QVERIFY(port);

        for (const char *pfad : {"/checkin", "/checkin.css", "/checkin.js"})
            QCOMPARE(anfrage(port, QLatin1String(pfad)).status, 200);
        // Ohne Kopplung: nichts, auch nicht mit erfundener Sitzung.
        QCOMPARE(anfrage(port, QStringLiteral("/api/terminal/start")).status, 401);
        for (const char *weg : {"suche", "paar", "einchecken"})
            for (const QString &sitzung : {QString(), QStringLiteral("erfunden")}) {
                const Antwort a = anfrage(port, QStringLiteral("/api/terminal/") + QLatin1String(weg), sitzung, R"({"eingabe":"Müller","id":1,"turniere":[1]})");
                QCOMPARE(a.status, 401);
                QVERIFY(a.inhalt.isEmpty());
            }
        QCOMPARE(anfrage(port, QStringLiteral("/api/kopplung/terminal"), {}, R"({"code":"FALSCH22"})").json()["sitzung"], QJsonValue());

        const QString terminal = kopple(port, QStringLiteral("terminal")), tablet = kopple(port, QStringLiteral("leitung"));
        QVERIFY(!terminal.isEmpty() && !tablet.isEmpty());
        // Terminal liest keine Leitungsdaten, das Tablet bucht keinen Check-in.
        QCOMPARE(anfrage(port, QStringLiteral("/api/leitung/uebersicht"), terminal).status,
                 anfrage(port, QStringLiteral("/api/leitung/uebersicht")).status);
        QVERIFY(anfrage(port, QStringLiteral("/api/leitung/uebersicht"), tablet).status
                != anfrage(port, QStringLiteral("/api/leitung/uebersicht"), terminal).status);
        QCOMPARE(anfrage(port, QStringLiteral("/api/terminal/start"), tablet).status, 401);
        QCOMPARE(anfrage(port, QStringLiteral("/api/terminal/start"), terminal).json()["veranstaltung"].toString(), QString::fromStdString(v.titel));

        const auto post = [&](const char *weg, const QByteArray &k) { return anfrage(port, QStringLiteral("/api/terminal/") + QLatin1String(weg), terminal, k); };
        const Antwort suche = post("suche", R"({"eingabe":"mueller"})");
        QCOMPARE(suche.json().value("paar")["id"].toInt(), 1);
        QVERIFY(!suche.inhalt.contains("DE1000")); // Kennungen gehen nicht hinaus
        QCOMPARE(post("paar", R"({"id":4})").status, 404);
        // Nur was die letzte Suche fand, nicht jede Nummer.
        QCOMPARE(post("paar", R"({"id":1})").status, 200);
        QCOMPARE(post("paar", R"({"id":2})").status, 404);
        QCOMPARE(post("einchecken", R"({"id":2,"turniere":[1]})").status, 409);

        // Ohne Rückruf (nicht am Hauptrechner) und bei Ablehnung: 409, kein Erfolg.
        QCOMPARE(post("einchecken", R"({"id":1,"turniere":[1,2]})").status, 409);
        s.bucheCheckin = [](const Checkinbuchung &) { return QStringLiteral("geht nicht"); };
        QCOMPARE(post("einchecken", R"({"id":1,"turniere":[1,2]})").status, 409);

        int gebucht = 0;
        s.bucheCheckin = [&](const Checkinbuchung &b) {
            ++gebucht;
            const std::string e = tz::bucheCheckin(v, b);
            s.setzeVeranstaltung(v);
            return QString::fromStdString(e);
        };
        const QJsonObject fertig = post("einchecken", R"({"id":1,"turniere":[1]})").json();
        QCOMPARE(turnierIm(fertig, 1)["lage"].toString(), QStringLiteral("da"));
        QCOMPARE(turnierIm(fertig, 2)["lage"].toString(), QStringLiteral("offen"));
        QCOMPARE(fertig["hinweis"].toString(), QStringLiteral("Startnummern am Schalter"));
        // Schon eingecheckt (doppelt getippt oder am Schalter): Erfolg ohne zweite Buchung.
        const Antwort nochmal = post("einchecken", R"({"id":1,"turniere":[1]})");
        QCOMPARE(nochmal.status, 200);
        QCOMPARE(turnierIm(nochmal.json(), 1)["lage"].toString(), QStringLiteral("da"));
        QCOMPARE(post("einchecken", R"({"id":1})").status, 409);
        QCOMPARE(gebucht, 1);
        // Am Tag vor dem Turnier aufgebaut: noch niemand kann einchecken.
        Veranstaltung spaeter = v;
        for (Turnier &t : spaeter.turniere)
            t.datum = QDate::currentDate().addDays(1).toString(Qt::ISODate).toStdString();
        s.setzeVeranstaltung(spaeter);
        QCOMPARE(post("suche", R"({"eingabe":"mueller"})").json()["art"].toString(), QStringLiteral("keine"));
        QCOMPARE(post("einchecken", R"({"id":1,"turniere":[2]})").status, 409);
        QCOMPARE(gebucht, 1);

        s.terminals().widerrufeAlle();
        QCOMPARE(anfrage(port, QStringLiteral("/api/terminal/start"), terminal).status, 401);
    }
};

QTEST_GUILESS_MAIN(TstTerminal)
#include "tst_terminal.moc"
