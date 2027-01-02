// ESV-Schnittstelle im Netz: Leser der Antworten,
// Schutz der Zugangsdaten, Fehlercodes, Uploads, Import.
// Gegenstelle ist der Nachbau (esvattrappe). Daten erfunden.
#include "abgleich/antwortaufzeichnung.h"
#include "esv/esvaufzeichnung.h"
#include "esv/esvbestand.h"
#include "esv/esvattrappe.h"
#include "esv/esvclient.h"
#include "esv/esvtoken.h"
#include "esv/esvimport.h"
#include "esv/esvrangliste.h"
#include "esv/esvjson.h"
#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/stammdaten.h"

#include <QDir>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>

using namespace tz;

namespace {

const QByteArray kBenutzer = "verein-42", kKennwort = "streng:geheim", kToken = "kennschluessel-123";

struct Aufbau {
    EsvAttrappe api{kBenutzer, kKennwort, kToken};
    EsvClient client;
    Aufbau()
    {
        QVERIFY(api.starte());
        QVERIFY(client.setzeBasis(QUrl(api.basis())));
        client.setzeProgramm(QStringLiteral("Tanzturnier"), QStringLiteral("27.0314.0900"));
        client.setzeZugang({QString::fromLatin1(kBenutzer), QString::fromLatin1(kKennwort), QString::fromLatin1(kToken)});
    }
};

// Ruft auf und wartet auf die Antwort.
template <typename T, typename F>
EsvErgebnis<T> hole(F aufruf)
{
    EsvErgebnis<T> e;
    bool da = false;
    aufruf([&](const EsvErgebnis<T> &r) {
        e = r;
        da = true;
    });
    [&] { QTRY_VERIFY_WITH_TIMEOUT(da, 10000); }();
    return e;
}

const QByteArray kErgebnis = R"({"endergebnis":true,"taenze":["LW","TG","QU"],"starter":[]})";
const QByteArray kErgebnisOhneFeld = R"({"taenze":["LW","TG","QU"],"starter":[]})";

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

// Vergabetabelle 4.2.4.5, soweit die Tests sie brauchen; die mitgelieferte prüft tst_rundenablauf.
static tz::Regelwerk sternregeln()
{
    tz::Regelwerk r;
    r.regeln.sternchen.vorhanden = true;
    r.regeln.sternchen.formen = {"DM", "RLT"};
    r.regeln.sternchen.tabelle = {{18, 22, 4, 0}, {80, 87, 8, 8}};
    return r;
}

class TstEsvClient : public QObject {
    Q_OBJECT
private slots:
    void bausteine()
    {
        QCOMPARE(esvZahl(QJsonValue(12)), 12);
        QCOMPARE(esvZahl(QJsonValue(QStringLiteral("12"))), 12);
        QCOMPARE(esvZahl(QJsonValue(), -1), -1);
        QCOMPARE(esvZahl(QJsonValue(QStringLiteral("x")), -1), -1);
        QCOMPARE(esvZahl(QJsonValue(1e300)), 0);
        QCOMPARE(esvKommazahl(QJsonValue(QStringLiteral("10,5"))), 10.5);
        QCOMPARE(esvKommazahl(QJsonValue(10.5)), 10.5);
        QCOMPARE(esvDatum(QJsonValue(QStringLiteral("2027-03-13T00:00:00+01:00"))), QDate(2027, 3, 13));
        QVERIFY(!esvDatum(QJsonValue()).isValid());
    }

    void adresse()
    {
        QString grund;
        QVERIFY(!esvBasis(QString(), &grund).isValid()); // die Doku nennt keinen Host
        QVERIFY(grund.contains(QStringLiteral("fehlt")));
        QCOMPARE(esvBasis(QStringLiteral("esv.example.org")).toString(), QStringLiteral("https://esv.example.org"));
        QCOMPARE(esvBasis(QStringLiteral("https://esv.example.org/api/v1/")).toString(), QStringLiteral("https://esv.example.org"));
        QCOMPARE(esvBasis(QStringLiteral("https://esv.example.org/sandbox/api/v1")).toString(), QStringLiteral("https://esv.example.org/sandbox"));
        QVERIFY(!esvBasis(QStringLiteral("http://esv.example.org"), &grund).isValid()); // Zugangsdaten nie offen
        QVERIFY(grund.contains(QStringLiteral("https")));
        QVERIFY(esvBasis(QStringLiteral("http://localhost:8097")).isValid());
        QVERIFY(!esvBasis(QStringLiteral("https://nutzer:pw@esv.example.org")).isValid());
    }

    // Nur in Bauten mit TANZTURNIER_ESV_TOKEN gefüllt, dann lesbares ASCII
    void eingebauterToken()
    {
        const QString t = eingebauterEsvToken();
        QVERIFY(std::all_of(t.begin(), t.end(), [](QChar c) { return c.unicode() > 0x20 && c.unicode() < 0x7f; }));
        if (const QByteArray soll = qgetenv("TANZTURNIER_ESV_TOKEN_SOLL"); !soll.isEmpty()) // gegen einen Bau mit bekanntem Wert
            QVERIFY(t.toLatin1() == soll);
    }

    void koepfe()
    {
        QCOMPARE(esvUserAgent(QStringLiteral("Tanzturnier"), QStringLiteral("1.0"), QStringLiteral("abc")), QByteArray("Tanzturnier/1.0; Token=abc"));
        // Nichts, was einen weiteren Kopf einschleusen könnte
        QVERIFY(!esvUserAgent(QStringLiteral("A B"), QStringLiteral("1\r\nX: y"), QStringLiteral("t\nZ: 1")).contains('\n'));
        // Frei eingetragene Kennung: der Kennschlüssel kommt immer aus dem eigenen Feld
        QCOMPARE(esvUserAgentAus(QStringLiteral("MeinProgramm/2.1"), QStringLiteral("abc")), QByteArray("MeinProgramm/2.1; Token=abc"));
        QCOMPARE(esvUserAgentAus(QStringLiteral(" MeinProgramm/2.1; Token=fremd "), QStringLiteral("abc")), QByteArray("MeinProgramm/2.1; Token=abc"));
        QCOMPARE(esvUserAgentAus(QStringLiteral("Mein Programm 2 (Test)"), QStringLiteral("abc")), QByteArray("Mein Programm 2 (Test); Token=abc"));
        QCOMPARE(esvUserAgentAus(QString(), QStringLiteral("abc")), QByteArray("Tanzturnier/0; Token=abc"));
        QVERIFY(!esvUserAgentAus(QStringLiteral("A/1\r\nX-Fremd: 1"), QStringLiteral("t")).contains('\n'));
        QCOMPARE(esvMedientyp("ergebnis"), QByteArray("application/vnd.tanzsport.esv.v1.ergebnis.l2+json"));
    }

    void aufzeichnung()
    {
        QTemporaryDir tmp;
        const QString ordner = tmp.filePath(QStringLiteral("antworten"));
        Aufbau a;
        (void)hole<EsvVeranstaltung>([&](auto r) { a.client.veranstaltung(EsvAttrappe::kVeranstaltung, r); });
        QVERIFY(!QDir(ordner).exists()); // Vorgabe: aus
        a.client.setzeAufzeichnung(ordner);
        const auto v = hole<EsvVeranstaltung>([&](auto r) { a.client.veranstaltung(EsvAttrappe::kVeranstaltung, r); });
        QVERIFY(v.ok());
        QStringList l = QDir(ordner).entryList(QDir::Files);
        QCOMPARE(l.size(), 1);
        QVERIFY2(l[0].contains(QStringLiteral("_turniere-%1_200.json").arg(EsvAttrappe::kVeranstaltung)), qPrintable(l[0]));
        QFile f(QDir(ordner).filePath(l[0]));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray inhalt = f.readAll();
        QCOMPARE(liesEsvVeranstaltung(inhalt).turniere.size(), v.wert.turniere.size());
#ifndef Q_OS_WIN
        QVERIFY(!(f.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
#endif
        // Gesamtlisten nicht, Gesendetes nicht; eine Fehlerantwort schon.
        QVERIFY(hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(0, r); }).ok());
        QVERIFY(hole<EsvStartliste>([&](auto r) { a.client.startlisteWettbewerbsart(QStringLiteral("Einzel"), r); }).ok());
        (void)hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QCOMPARE(QDir(ordner).entryList(QDir::Files).size(), 1);
        QVERIFY(!hole<EsvVeranstaltung>([&](auto r) { a.client.veranstaltung(999999, r); }).ok());
        QCOMPARE(QDir(ordner).entryList({QStringLiteral("*_turniere-999999_4*")}, QDir::Files).size(), 1);
        QVERIFY(esvAntwortAufzeichenbar(QStringLiteral("/funktionaere/2027"), 400));
        QVERIFY(!esvAntwortAufzeichenbar(QStringLiteral("/funktionaere/2027"), 200));
        QVERIFY(esvAntwortAufzeichenbar(QStringLiteral("/funktionaer/DE100"), 200));
    }

    void aufzeichnungLaeuftAb()
    {
        QTemporaryDir tmp;
        const QDateTime da(QDate(2026, 12, 30), QTime(14, 15, 2, 123));
        const QString pfad = QStringLiteral("/startliste/veranstaltung/4711");
        QCOMPARE(antwortDateiname(pfad, 200, "{}", da), QStringLiteral("2026-12-30_141502-123_startliste-veranstaltung-4711_200.json"));
        QVERIFY(antwortDateiname(QStringLiteral("/../x"), 500, "<html>", da).endsWith(QStringLiteral("123_x_500.txt")));
        QVERIFY(schreibeAntwort(tmp.path(), pfad, 200, "{}", da));
        QFile fremd(tmp.filePath(QStringLiteral("notiz.json")));
        QVERIFY(fremd.open(QIODevice::WriteOnly));
        fremd.close();
        QCOMPARE(loescheAbgelaufeneAntworten(tmp.path(), da.addDays(7).addSecs(-1)), 0);
        QVERIFY(schreibeAntwort(tmp.path(), pfad, 200, "{}", da.addDays(6))); // der ältere Abruf bleibt daneben
        QCOMPARE(QDir(tmp.path()).entryList(QDir::Files).size(), 3);
        QCOMPARE(loescheAbgelaufeneAntworten(tmp.path(), da.addDays(7)), 1);
        QVERIFY(QFile::exists(fremd.fileName())); // Fremdes nie
    }

    void aufzeichnungUeberschreibtNicht()
    {
        QTemporaryDir tmp;
        const QDateTime da(QDate(2026, 12, 30), QTime(14, 15, 2, 123));
        QVERIFY(schreibeAntwort(tmp.path(), QStringLiteral("/x"), 200, "[1]", da));
        QVERIFY(schreibeAntwort(tmp.path(), QStringLiteral("/x"), 200, "[2]", da));
        QCOMPARE(QDir(tmp.path()).entryList(QDir::Files).size(), 2);
        // Räumt beim Schreiben auf, sobald die letzte Runde eine Stunde her ist
        QVERIFY(schreibeAntwort(tmp.path(), QStringLiteral("/x"), 200, "[3]", da.addDays(8)));
        QCOMPARE(QDir(tmp.path()).entryList(QDir::Files).size(), 1);
    }

    void geheimnisWirdVerdeckt()
    {
        const QString geheim = QStringLiteral("a+b/c\"dü");
        const auto ohne = [&](QByteArray t) {
            verdeckeGeheimnis(t, geheim);
            return t;
        };
        QCOMPARE(ohne("Ä [a+b/c\"dü] ß"), QByteArray("Ä [***] ß"));
        const QByteArray json = "{\"t\":\"***\"}";
        QCOMPARE(ohne("{\"t\":\"a\\u002Bb\\/c\\\"d\\u00fc\"}"), json);
        QCOMPARE(ohne("{\"t\":\"a\\u002bb/c\\u0022dü\"}"), json);
        QCOMPARE(ohne("?t=a%2Bb%2fc%22d%C3%BC&x"), QByteArray("?t=***&x"));
        QCOMPARE(ohne("A+b/c\"dü"), QByteArray("A+b/c\"dü"));
        QByteArray t = "abc";
        verdeckeGeheimnis(t, QString());
        QCOMPARE(t, QByteArray("abc"));
    }

    void aufzeichnungOhneZugangsdaten()
    {
        // Ein Server, der die Anmeldung in der Fehlermeldung wiederholt.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [s] {
                s->readAll();
                const QByteArray rumpf = "{\"fehler\":\"" + kKennwort + " " + kToken + " " + (kBenutzer + ":" + kKennwort).toBase64() + "\"}";
                s->write("HTTP/1.1 400 Bad\r\nContent-Length: " + QByteArray::number(rumpf.size()) + "\r\nConnection: close\r\n\r\n" + rumpf);
                s->disconnectFromHost();
            });
        });
        QTemporaryDir tmp;
        EsvClient c;
        QVERIFY(c.setzeBasis(QUrl(QStringLiteral("http://localhost:%1").arg(server.serverPort()))));
        c.setzeZugang({QString::fromLatin1(kBenutzer), QString::fromLatin1(kKennwort), QString::fromLatin1(kToken)});
        c.setzeAufzeichnung(tmp.path());
        const auto e = hole<QList<EsvLizenztraeger>>([&](auto r) { c.funktionaere(2027, r); });
        QVERIFY(!e.ok());
        // Auch die Meldung nennt den Wortlaut nur ohne Zugangsdaten.
        QVERIFY2(e.fehler.text.contains(QStringLiteral("*** *** ***")), qPrintable(e.fehler.text));
        const QStringList l = QDir(tmp.path()).entryList(QDir::Files);
        QCOMPARE(l.size(), 2); // mit Jahr und, weil abgelehnt, ohne
        QCOMPARE(l.filter(QStringLiteral("_funktionaere-2027_400.json")).size(), 1);
        QCOMPARE(l.filter(QStringLiteral("_funktionaere_400.json")).size(), 1);
        for (const QString &name : l) {
            QFile f(tmp.filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), QByteArray("{\"fehler\":\"*** *** ***\"}"));
        }
    }

    void formWirdGeprueft()
    {
        bool ok = true;
        liesEsvVeranstaltungen("{\"id\":1}", &ok);
        QVERIFY(!ok); // Objekt statt Liste
        liesEsvVeranstaltung("[]", &ok);
        QVERIFY(!ok);
        liesEsvStartliste("<html>Wartung</html>", &ok);
        QVERIFY(!ok);
        QCOMPARE(liesEsvVeranstaltungen("[]", &ok).size(), 0);
        QVERIFY(ok);
        // Fremde Namen: keine Zeilenumbrüche oder Steuerzeichen in Listen und Ausdrucken
        const auto l = liesEsvVeranstaltungen("[{\"id\":\"7\",\"ort\":\"Muster\\nstadt\\t \"}]", &ok);
        QCOMPARE(l.at(0).id, 7);
        QCOMPARE(l.at(0).ort, QStringLiteral("Muster stadt"));
        const EsvAntwort a = liesEsvAntwort("{\"code\":\"604\",\"fehler\":\"unvollständig\",\"detail\":\"starter[3]\"}");
        QCOMPARE(a.code, 604);
        QCOMPARE(a.detail, QStringLiteral("starter[3]"));
        QCOMPARE(liesEsvAntwort("").code, 0);
    }

    void veranstaltungen()
    {
        Aufbau a;
        const auto l = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QVERIFY2(l.ok(), qPrintable(l.fehler.text));
        QCOMPARE(l.wert.size(), 2);
        QCOMPARE(l.wert.at(0).id, EsvAttrappe::kVeranstaltung);
        QCOMPARE(l.wert.at(0).von, QDate(2027, 3, 13));
        QCOMPARE(l.wert.at(0).ort, QStringLiteral("Musterstadt"));
        QVERIFY(l.wert.at(1).titel.isEmpty());
        QCOMPARE(a.api.anfragen, QStringList{"GET /api/v1/veranstaltungen"});
        QCOMPARE(a.api.userAgents.at(0), QByteArray("Tanzturnier/27.0314.0900; Token=" + kToken));
        QCOMPARE(a.api.annehmen, QByteArray("application/vnd.tanzsport.esv.v1.veranstaltungsliste.l2+json"));
    }

    void eigeneKennung()
    {
        Aufbau a;
        a.client.setzeKennung(QStringLiteral("MeinProgramm/2.1"));
        QVERIFY(hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); }).ok());
        QCOMPARE(a.api.userAgents.last(), QByteArray("MeinProgramm/2.1; Token=" + kToken));
        a.client.setzeKennung(QString()); // wieder die Vorgabe
        QVERIFY(hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); }).ok());
        QCOMPARE(a.api.userAgents.last(), QByteArray("Tanzturnier/27.0314.0900; Token=" + kToken));
    }

    void veranstaltung()
    {
        Aufbau a;
        const auto v = hole<EsvVeranstaltung>([&](auto r) { a.client.veranstaltung(EsvAttrappe::kVeranstaltung, r); });
        QVERIFY2(v.ok(), qPrintable(v.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/turniere/4711")); // der Pfad heißt „turniere“
        QCOMPARE(v.wert.titel, QStringLiteral("Frühjahrsturnier Musterstadt"));
        QCOMPARE(v.wert.staetteOrt, QStringLiteral("Musterstadt"));
        QVERIFY(v.wert.bemerkung.contains(QLatin1Char('\n'))); // Freitext behält Zeilen
        QCOMPARE(v.wert.ausrichter.email, QStringLiteral("turnier@tsc-erfunden.example"));
        QCOMPARE(v.wert.ausrichter.ltv.name, QStringLiteral("TBW"));
        QCOMPARE(v.wert.flaechen.size(), 1);
        QCOMPARE(v.wert.flaechen.at(0).laenge, 16.5); // „16,5“
        QCOMPARE(v.wert.wertungsrichter.size(), 3);
        QCOMPARE(v.wert.wertungsrichter.at(0).nachname, QStringLiteral("Ahorn")); // Feld „nachame“ der Doku
        QCOMPARE(v.wert.wertungsrichter.at(0).titel, QStringLiteral("Dr."));
        QCOMPARE(v.wert.wertungsrichter.at(2).wdsfMin, QStringLiteral("10090003"));
        QCOMPARE(v.wert.wertungsrichter.at(0).lizenzen, (QStringList{"WR-A-Std", "WR-A-Lat"}));
        QCOMPARE(v.wert.turniere.size(), 7); // Level 2: mit Formation, JMC und Mannschaft
        QCOMPARE(v.wert.turniere.at(3).wettbewerbsart, QStringLiteral("FormationJMC"));
        QCOMPARE(v.wert.turniere.at(3).startklasseLiga, QStringLiteral("VL"));
        const EsvTurnier &t = v.wert.turniere.at(1);
        QCOMPARE(t.id, EsvAttrappe::kTurnierLatein);
        QCOMPARE(t.startzeit, QStringLiteral("15:00"));
        QCOMPARE(t.startzeitKorrigiert, QStringLiteral("15:30"));
        QCOMPARE(t.flaeche, QStringLiteral("A"));
        QCOMPARE(t.turnierart, QStringLiteral("Lat"));
        QCOMPARE(t.startklasseLiga, QStringLiteral("C"));
        QCOMPARE(t.zulassung, QStringList{"DTV"});
        QCOMPARE(t.turnierrang, 2);
        QVERIFY(t.aufstiegsturnier && !t.wanderpokal);
        QCOMPARE(t.startgebuehr, QStringLiteral("12.5"));
        QCOMPARE(t.wertungsrichter.size(), 3);
        QCOMPARE(t.turnierleiter, QStringLiteral("DE100000007"));
        QVERIFY(t.chairman.isEmpty() && t.ranglistenId.isEmpty());
        QCOMPARE(v.wert.turniere.at(2).startgebuehr, QStringLiteral("frei"));

        const auto fehlt = hole<EsvVeranstaltung>([&](auto r) { a.client.veranstaltung(1, r); });
        QCOMPARE(fehlt.fehler.art, EsvFehler::Art::NichtGefunden);
        QCOMPARE(fehlt.fehler.code, 404);
    }

    void startliste()
    {
        Aufbau a;
        const auto l = hole<EsvStartliste>([&](auto r) { a.client.startliste(EsvAttrappe::kVeranstaltung, r); });
        QVERIFY2(l.ok(), qPrintable(l.fehler.text));
        QCOMPARE(a.api.annehmen, QByteArray("application/vnd.tanzsport.esv.v1.startliste.l2+json"));
        QCOMPARE(l.wert.status, 1);
        QCOMPARE(l.wert.nachmeldungen, QList<int>{EsvAttrappe::kTurnierStandard});
        QCOMPARE(l.wert.starter.size(), 7); // drei Paare, Formation, JMC-Formation, Solistin, Duo
        const EsvStarter &s = l.wert.starter.at(0);
        QCOMPARE(s.id, 70001);
        QVERIFY(!s.team);
        QCOMPARE(s.personen.size(), 2);
        QCOMPARE(s.personen.at(0).id, QStringLiteral("DE200000001"));
        QCOMPARE(s.personen.at(1).nachname, QStringLiteral("Beispiel"));
        QCOMPARE(s.personen.at(1).geschlecht, QStringLiteral("w"));
        QCOMPARE(s.club.ltv.name, QStringLiteral("TBW"));
        QCOMPARE(s.staat, QStringLiteral("GER"));
        QCOMPARE(s.meldungen.size(), 2);
        QCOMPARE(s.meldungen.at(0).turnierId, EsvAttrappe::kTurnierStandard);
        QVERIFY(s.meldungen.at(0).meldung && !s.meldungen.at(0).startsperre);
        QVERIFY(s.meldungen.at(0).bestaetigt.isValid());
        QCOMPARE(s.startbuch.size(), 2);
        QCOMPARE(s.startbuch.at(0).turnierart, QStringLiteral("Std"));
        QCOMPARE(s.startbuch.at(0).startklasse, QStringLiteral("D"));
        QCOMPARE(s.startbuch.at(0).naechsteStartklasse, QStringLiteral("C"));
        QCOMPARE(s.startbuch.at(0).punkteIst, 95);
        QCOMPARE(s.startbuch.at(0).punkteZiel, 100);
        QCOMPARE(s.startbuch.at(0).platzierungBis, 5);
        QVERIFY(s.startbuch.at(0).laufzettel);
        QCOMPARE(s.startbuch.at(0).wettbewerbsart, QStringLiteral("Einzel"));
        QVERIFY(!l.wert.starter.at(1).meldungen.at(1).meldung); // Abmeldung
        QVERIFY(l.wert.starter.at(2).meldungen.at(0).startsperre);
        const EsvStarter &team = l.wert.starter.at(3);
        QVERIFY(team.team);
        QCOMPARE(team.teamName, QStringLiteral("TSC Erfunden A"));
        QCOMPARE(team.trainer, QStringLiteral("Toni Trainer"));
        QCOMPARE(team.musikTitel, QStringLiteral("Stadt im Licht"));
        QCOMPARE(team.meldungen.at(0).startNr, 12);
        QCOMPARE(team.aufstellungMin, 6);
        QCOMPARE(team.aufstellungAusland, -1);
        QVERIFY(team.personen.at(0).startaufstellung && !team.personen.at(3).startaufstellung);
        QCOMPARE(team.startbuch.at(0).startliga, QStringLiteral("OL"));
        QCOMPARE(team.startbuch.at(0).punkteIst, -1);
    }

    void gesamtstartliste()
    {
        Aufbau a;
        const auto l = hole<EsvStartliste>([&](auto r) { a.client.startlisteWettbewerbsart(QStringLiteral("Einzel"), r); });
        QVERIFY(l.ok());
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/startliste/wettbewerbsart/Einzel"));
        QCOMPARE(l.wert.status, -1); // NULL in der Gesamtliste
        QVERIFY(l.wert.nachmeldungen.isEmpty());
        QCOMPARE(l.wert.starter.size(), 3);
        QCOMPARE(l.wert.starter.at(0).personen.at(0).vorname, QStringLiteral("Max"));
        QCOMPARE(l.wert.starter.at(0).personen.at(0).id, QStringLiteral("DE200000001"));
        QVERIFY(l.wert.starter.at(0).meldungen.isEmpty());
        const auto f = hole<EsvStartliste>([&](auto r) { a.client.startlisteWettbewerbsart(QStringLiteral("FormationStdLat"), r); });
        QVERIFY(f.ok());
        QCOMPARE(f.wert.starter.size(), 1);
    }

    void ranglisten()
    {
        Aufbau a;
        const auto l = hole<QList<EsvRangliste>>([&](auto r) { a.client.ranglisten({"Hgr-Std", " Hgr-Lat "}, QDate(), r); });
        QVERIFY2(l.ok(), qPrintable(l.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/ranglisten/Hgr-Std,Hgr-Lat"));
        QCOMPARE(l.wert.size(), 2);
        QCOMPARE(l.wert.at(1).id, QStringLiteral("Hgr-Lat"));
        QCOMPARE(l.wert.at(0).stand, QDate(2027, 3, 1));
        const EsvRanglistenplatz &p = l.wert.at(0).starter.at(0);
        QCOMPARE(p.rang, 1);
        QCOMPARE(p.rangDm, 3);
        QCOMPARE(p.punkte, 1234.5);
        QCOMPARE(p.anzahlTurniere, 6);
        QCOMPARE(p.personen.at(0).nachname, QStringLiteral("Muster"));
        // Stichtag als ttmmjjjj vor den Kennungen
        const auto s = hole<QList<EsvRangliste>>([&](auto r) { a.client.ranglisten({"Hgr-Std"}, QDate(2027, 1, 15), r); });
        QVERIFY(s.ok());
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/ranglisten/15012027/Hgr-Std"));
        QCOMPARE(s.wert.at(0).stand, QDate(2027, 1, 15));
    }

    void funktionaere()
    {
        Aufbau a;
        const auto f = hole<EsvLizenztraeger>([&](auto r) { a.client.funktionaer(QStringLiteral("DE100000007"), 0, r); });
        QVERIFY2(f.ok(), qPrintable(f.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/funktionaer/DE100000007")); // Jahr ist optional
        QCOMPARE(f.wert.nachname, QStringLiteral("Tanne"));
        QCOMPARE(f.wert.lizenzen, QStringList{"TL"});
        const auto vorjahr = hole<EsvLizenztraeger>([&](auto r) { a.client.funktionaer(QStringLiteral("DE100000007"), 2026, r); });
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/funktionaer/DE100000007/2026"));
        QVERIFY(vorjahr.ok() && vorjahr.wert.lizenzen.isEmpty());
        const auto alle = hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(2027, r); });
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/funktionaere/2027"));
        QCOMPARE(alle.wert.size(), 6);
        QCOMPARE(alle.wert.at(5).nachname, QStringLiteral("Zeder")); // Feld „nachname“ des Schemas
        QCOMPARE(alle.wert.at(0).vorname, QStringLiteral("Anna"));
    }

    // Rückmeldung aus der Praxis: Der Abruf der Lizenzträger scheiterte mit 400. Das Testsystem lehnt jedes Jahr im Pfad ab.
    void jahrAbgelehnt()
    {
        Aufbau a;
        a.api.lehneJahrAb = true;
        const int heuer = QDate::currentDate().year(), gefragt = heuer + 1;
        const auto liste = hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(gefragt, r); });
        QVERIFY2(liste.ok(), qPrintable(liste.fehler.text));
        QCOMPARE(a.api.anfragen, QStringList({QStringLiteral("GET /api/v1/funktionaere/%1").arg(gefragt), QStringLiteral("GET /api/v1/funktionaere")}));
        QCOMPARE(liste.wert.size(), 6);
        QCOMPARE(liste.jahr, heuer); // nie als die des gefragten Jahres
        QVERIFY2(liste.ablehnung.contains(QStringLiteral("Jahr %1 nicht zulässig").arg(gefragt)), qPrintable(liste.ablehnung));
        const QString hinweis = esvJahrhinweis(gefragt, liste.jahr, liste.ablehnung);
        QVERIFY(hinweis.contains(QString::number(heuer)) && hinweis.contains(QString::number(gefragt)) && hinweis.contains(QStringLiteral("nicht zulässig")));
        QVERIFY(esvJahrhinweis(heuer, heuer, liste.ablehnung).isEmpty());

        a.api.anfragen.clear();
        const QString id = QStringLiteral("DE100000007");
        const auto einer = hole<EsvLizenztraeger>([&](auto r) { a.client.funktionaer(id, gefragt, r); });
        QVERIFY(einer.ok() && einer.wert.lizenzen == QStringList{"TL"});
        QCOMPARE(einer.jahr, heuer);
        QCOMPARE(a.api.anfragen, QStringList({QStringLiteral("GET /api/v1/funktionaer/%1/%2").arg(id).arg(gefragt), QStringLiteral("GET /api/v1/funktionaer/") + id}));
        // Unbekannt beim zweiten Versuch bleibt unbekannt, aber nur für das laufende Jahr.
        const auto fremd = hole<EsvLizenztraeger>([&](auto r) { a.client.funktionaer(QStringLiteral("DE199999999"), gefragt, r); });
        QCOMPARE(fremd.fehler.art, EsvFehler::Art::NichtGefunden);
        QCOMPARE(fremd.jahr, heuer);

        // Nimmt die ESV das Jahr an, bleibt es bei einem Abruf und beim gefragten Jahr.
        a.api.lehneJahrAb = false;
        a.api.anfragen.clear();
        const auto gut = hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(gefragt, r); });
        QVERIFY(gut.ok() && gut.ablehnung.isEmpty());
        QCOMPARE(gut.jahr, gefragt);
        QCOMPARE(a.api.anfragen.size(), 1);
    }

    void jahrAbgelehntNurBei400UndEinmal()
    {
        Aufbau a;
        const int gefragt = QDate::currentDate().year() + 1;
        const auto frage = [&](int code) {
            a.api.antworteMit = code;
            a.api.anfragen.clear();
            return hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(gefragt, r); });
        };
        const auto beide = frage(400);
        QCOMPARE(a.api.anfragen.size(), 2); // kein dritter Versuch
        QCOMPARE(beide.fehler.art, EsvFehler::Art::Ungueltig);
        QVERIFY2(beide.fehler.text.contains(QStringLiteral("Datenkonstrukt ungültig")), qPrintable(beide.fehler.text));
        QVERIFY2(beide.fehler.text.contains(QStringLiteral("ohne Angabe des Jahres")), qPrintable(beide.fehler.text));
        for (const int code : {403, 404, 406, 500, 601}) {
            QVERIFY(!frage(code).ok());
            QVERIFY2(a.api.anfragen.size() == 1, qPrintable(QString::number(code)));
        }
        // Ohne Jahr gibt es nichts wegzulassen, andere Abrufe haben kein Jahr.
        a.api.antworteMit = 400;
        a.api.anfragen.clear();
        QVERIFY(!hole<QList<EsvLizenztraeger>>([&](auto r) { a.client.funktionaere(0, r); }).ok());
        QVERIFY(!hole<EsvStartliste>([&](auto r) { a.client.startliste(1, r); }).ok());
        QVERIFY(!hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); }).ok());
        QCOMPARE(a.api.anfragen.size(), 3);
    }

    // Veranstaltung im nächsten Jahr, die ESV gibt nur die Lizenzen des laufenden heraus.
    void importMitAbgelehntemJahr()
    {
        Aufbau a;
        a.api.lehneJahrAb = true;
        const int heuer = QDate::currentDate().year(), gefragt = heuer + 1;
        QJsonObject o = EsvAttrappe::vorlageVeranstaltung();
        o["datumVon"] = o["datumBis"] = QStringLiteral("%1-03-13T00:00:00+01:00").arg(gefragt);
        a.api.ersatz["veranstaltung"] = QJsonDocument(o).toJson();
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        QCOMPARE(daten.lizenztraeger.size(), 6);
        QCOMPARE(daten.lizenzjahr, heuer);
        QCOMPARE(daten.lizenzjahrGefragt, gefragt);
        QCOMPARE(daten.hinweise.size(), 1);
        QVERIFY2(daten.hinweise.at(0).contains(QStringLiteral("nicht zulässig")), qPrintable(daten.hinweise.at(0)));
        Veranstaltung v = veranstaltungAusEsv(daten);
        QVERIFY(!v.funktionaere.empty());
        QCOMPARE(v.funktionaere[0].esvLizenzen.jahr, heuer);

        // Noch einmal im selben Lader: nicht neu geladen, der Hinweis bleibt
        const auto abrufe = [&] { return a.api.anfragen.filter(QStringLiteral("/funktionaere")).size(); };
        QCOMPARE(abrufe(), 2);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 2);
        QCOMPARE(abrufe(), 2);
        daten = geladen.at(1).at(0).value<EsvVeranstaltungsdaten>();
        QCOMPARE(daten.hinweise.size(), 1);
        QCOMPARE(daten.lizenzjahr, heuer);

        // Ein Stand für das Jahr der Veranstaltung wird nicht durch den des laufenden ersetzt.
        v.funktionaere[0].esvLizenzen.jahr = gefragt;
        v.funktionaere[0].esvLizenzen.lizenzen = {"WR-C"};
        QVERIFY(aktualisiereAusEsv(v, daten).fehler.isEmpty());
        QCOMPARE(v.funktionaere[0].esvLizenzen.jahr, gefragt);
        QCOMPARE(v.funktionaere[0].esvLizenzen.lizenzen, std::vector<std::string>{"WR-C"});
    }

    // Der Bestand merkt sich die Frage, damit nicht jeder Vorgang neu lädt.
    void bestandMitAnderemJahr()
    {
        QTemporaryDir ordner;
        const QString datei = ordner.filePath(QStringLiteral("bestand.tze"));
        EsvLizenztraeger l;
        l.id = QStringLiteral("DE100000007");
        EsvBestand b, z;
        b.setzeLizenztraeger({l}, 2027, 2028);
        b.geladen = QDateTime::currentDateTimeUtc();
        QVERIFY(speichereEsvBestand(b, QByteArray(32, 'k'), datei) && ladeEsvBestand(z, QByteArray(32, 'k'), datei));
        QCOMPARE(z.lizenzjahr(), 2027);
        QVERIFY(z.beantwortet(2027, 2027) && z.beantwortet(2028, 2027) && !z.beantwortet(2026, 2027) && !z.beantwortet(0, 2027));
        QVERIFY(!z.beantwortet(2028, 2028)); // nach dem Jahreswechsel liefert die ESV ohne Jahr etwas Neues
        b.setzeLizenztraeger({l}, 2028, 2028);
        QVERIFY(b.beantwortet(2028, 2027) && !b.beantwortet(2027, 2027));
        b.setzeLizenztraeger({}, 2027, 2028);
        QVERIFY(!b.beantwortet(2028, 2027));
    }

    void stammdatenUebernehmen()
    {
        Aufbau a;
        const auto l = hole<EsvLizenztraeger>([&](auto r) { a.client.funktionaer(QStringLiteral("DE100000003"), 0, r); });
        QVERIFY2(l.ok(), qPrintable(l.fehler.text));
        Wertungsrichter w;
        w.name = "C. Kastanie"; // von Hand getippt
        w.verbandsId = "DE100000003";
        w.kennung = "C";
        QVERIFY(uebernimmEsvStammdaten(w, l.wert));
        QCOMPARE(w.name, std::string("Clara Castanie"));
        QCOMPARE(w.verein.name, std::string("TSC Erfunden Musterstadt"));
        QCOMPARE(w.verein.ltv, std::string("TBW"));
        QCOMPARE(w.verein.nation, std::string("GER"));
        QCOMPARE(w.wdsfId, std::string("10090003"));
        QCOMPARE(w.verbandsId, std::string("DE100000003"));
        QCOMPARE(w.kennung, std::string("C"));
        QVERIFY(!uebernimmEsvStammdaten(w, l.wert)); // schon gleich
        // Was die ESV nicht nennt, bleibt stehen (hier: ohne Namen)
        Funktionaer f;
        f.name = "Theo Tanne";
        f.wdsfId = "10000001";
        EsvLizenztraeger ohne;
        ohne.id = QStringLiteral("DE100000007");
        QVERIFY(!uebernimmEsvStammdaten(f, ohne));
        QVERIFY(w.ausEsv && !f.ausEsv); // ohne Namen der ESV nicht gesperrt
        QCOMPARE(f.name, std::string("Theo Tanne"));
        QCOMPARE(f.wdsfId, std::string("10000001"));
    }

    void aufstiegstabellen()
    {
        Aufbau a;
        const auto t = hole<QList<EsvAufstiegstabellen>>([&](auto r) { a.client.aufstiegstabellen(QStringLiteral("Einzel"), 2027, r); });
        QVERIFY2(t.ok(), qPrintable(t.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("GET /api/v1/aufstiegstabelle/Einzel/2027"));
        QCOMPARE(t.wert.at(0).ltv, (QStringList{"TBW", "HTV"}));
        QCOMPARE(t.wert.at(0).minPunkte, 2);
        const EsvAufstiegstabelle &tab = t.wert.at(0).tabellen.at(0);
        QCOMPARE(tab.startgruppen, (QStringList{"Hgr", "HgrII"}));
        QCOMPARE(tab.kriterien.size(), 4);
        QVERIFY(tab.kriterien.at(0).zielklasse.isEmpty()); // BSW: kein Aufstieg
        QCOMPARE(tab.kriterien.at(1).zielklasse, QStringLiteral("C"));
        QCOMPARE(tab.kriterien.at(1).punkte, 100);
        QCOMPARE(tab.kriterien.at(1).bisPlatz, 5);
        QVERIFY(tab.kriterien.at(3).doppelstart);
    }

    void ergebnis()
    {
        Aufbau a;
        const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QVERIFY2(e.ok(), qPrintable(e.fehler.text));
        QCOMPARE(e.wert.code, 200);
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("POST /api/v1/ergebnis/9001"));
        QCOMPARE(a.api.rumpf, kErgebnis); // genau diese Bytes
        QCOMPARE(a.api.inhaltstyp, QByteArray("application/vnd.tanzsport.esv.v1.ergebnis.l2+json"));
        QCOMPARE(a.api.endergebnisse, 1);
        // Ohne Feld `endergebnis`: ungültig
        const auto u = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnisOhneFeld, r); });
        QCOMPARE(u.fehler.art, EsvFehler::Art::Ungueltig);
        QCOMPARE(u.fehler.detail, QStringLiteral("endergebnis fehlt"));
        const auto fremd = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(1, kErgebnis, r); });
        QCOMPARE(fremd.fehler.art, EsvFehler::Art::NichtGefunden);
    }

    void weitereUploads()
    {
        Aufbau a;
        const QByteArray ausfall = R"({"vorkommnisse":"Zu wenige Paare."})";
        // Ohne Daten geht nichts hinaus (Sperre für TAF-Turniere, esv/ergebnis.cpp).
        for (const auto &leer : {hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, {}, r); }),
                                 hole<EsvAntwort>([&](auto r) { a.client.sendeAusfall(EsvAttrappe::kTurnierLatein, {}, r); })}) {
            QCOMPARE(leer.fehler.art, EsvFehler::Art::Ungueltig);
            QCOMPARE(leer.fehler.code, 0); // keine Antwort eines Servers
        }
        const auto x = hole<EsvAntwort>([&](auto r) { a.client.sendeAusfall(EsvAttrappe::kTurnierLatein, ausfall, r); });
        QVERIFY2(x.ok(), qPrintable(x.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("POST /api/v1/ausgefallen/9002"));
        QCOMPARE(a.api.inhaltstyp, QByteArray("application/vnd.tanzsport.esv.v1.turnierausfall.l2+json"));
        QCOMPARE(a.api.rumpf, ausfall);

        const auto d = hole<EsvAntwort>([&](auto r) { a.client.sendeWrZettelDigital(EsvAttrappe::kTurnierLatein, QStringLiteral("F"), "[null]", r); });
        QVERIFY2(d.ok(), qPrintable(d.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("POST /api/v1/wrzetteldigi/9002/F"));
        QCOMPARE(a.api.inhaltstyp, QByteArray("application/vnd.tanzsport.esv.v1.wrzettel.l2+json"));

        const QByteArray pdf1 = "%PDF-1.4\n\x01\x02\r\n--tz\r\n", pdf2 = "%PDF-1.7 zwei";
        const auto p = hole<EsvAntwort>([&](auto r) {
            a.client.sendeWrZettelPdf(EsvAttrappe::kTurnierLatein, {{QStringLiteral("WR \"A\".pdf"), pdf1}, {QString(), pdf2}}, r);
        });
        QVERIFY2(p.ok(), qPrintable(p.fehler.text));
        QCOMPARE(a.api.anfragen.last(), QStringLiteral("POST /api/v1/wrzettelpdf/9002"));
        QVERIFY(a.api.inhaltstyp.startsWith("multipart/form-data; boundary="));
        const QByteArray grenze = a.api.inhaltstyp.mid(a.api.inhaltstyp.indexOf('=') + 1);
        QCOMPARE(a.api.rumpf.count("--" + grenze + "\r\n"), 2);
        QVERIFY(a.api.rumpf.endsWith("--" + grenze + "--\r\n"));
        QVERIFY(a.api.rumpf.contains("filename=\"WR _A_.pdf\"\r\nContent-Type: application/pdf\r\n\r\n" + pdf1 + "\r\n"));
        QVERIFY(a.api.rumpf.contains("filename=\"wrzettel2.pdf\""));
        QVERIFY(a.api.rumpf.contains(pdf2));
    }

    void fehlercodes_data()
    {
        QTest::addColumn<int>("code");
        QTest::addColumn<int>("art");
        using A = EsvFehler::Art;
        const auto zeile = [](int code, A art) { QTest::addRow("%d", code) << code << int(art); };
        zeile(400, A::Ungueltig);
        zeile(403, A::Anmeldung);
        zeile(404, A::NichtGefunden);
        zeile(405, A::ZuFrueh);
        zeile(406, A::Medientyp);
        zeile(415, A::ProgrammVeraltet);
        zeile(601, A::Token);
        zeile(602, A::Geschlossen);
        zeile(603, A::NachFrist);
        zeile(604, A::Unvollstaendig);
        zeile(605, A::NichtStartberechtigt);
        zeile(606, A::Empfang);
        zeile(610, A::Sandbox);
        zeile(418, A::Abgewiesen);
        zeile(503, A::Server);
    }
    void fehlercodes()
    {
        QFETCH(int, code);
        QFETCH(int, art);
        Aufbau a;
        a.api.antworteMit = code;
        const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QCOMPARE(int(e.fehler.art), art);
        QCOMPARE(e.fehler.code, code);
        QCOMPARE(e.wert.code, code);
        QVERIFY(!e.fehler.text.isEmpty());
        const auto l = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QCOMPARE(int(l.fehler.art), art);
        QVERIFY(l.wert.isEmpty());
    }

    // R2-ESV-6: Lehnt die ESV eine Meldung ab, steht ihr Grund in der Meldung des Programms.
    void ablehnungNenntGrund_data()
    {
        QTest::addColumn<int>("code");
        QTest::addColumn<QString>("grund");
        QTest::newRow("405") << 405 << "Turnierbeginn";
        QTest::newRow("602") << 602 << "geschlossen";
        QTest::newRow("603") << 603 << "nächsten Woche";
        QTest::newRow("604") << 604 << "Ergebnisdatensatz";
        QTest::newRow("605") << 605 << "angefragter Turnierart";
        QTest::newRow("606") << 606 << "Datenempfang";
    }
    void ablehnungNenntGrund()
    {
        QFETCH(int, code);
        QFETCH(QString, grund);
        Aufbau a;
        a.api.antworteMit = code;
        const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QVERIFY2(e.fehler.text.contains(QStringLiteral("Grund laut ESV: ")) && e.fehler.text.contains(grund), qPrintable(e.fehler.text));
    }

    // R4-ESV-8: Wiederholt die ESV Zugangsdaten in „fehler“ oder „detail“, stehen sie in keiner Meldung.
    void fehlertextOhneZugangsdaten_data()
    {
        QTest::addColumn<int>("code");
        for (const int code : {400, 401, 403, 404, 409, 418, 602, 604})
            QTest::addRow("%d", code) << code;
    }
    void fehlertextOhneZugangsdaten()
    {
        QFETCH(int, code);
        Aufbau a;
        for (const QByteArray &wort : {QByteArray("Abgelehnt"), QByteArray("Token")}) {
            a.api.schreibantwort = QJsonDocument(QJsonObject{{"code", code},
                                                             {"fehler", QString::fromUtf8(wort + ": " + kToken + " / " + kKennwort)},
                                                             {"detail", QString::fromUtf8("Kopf " + kToken + ", " + kKennwort)}}).toJson();
            const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
            QCOMPARE(e.fehler.code, code);
            const QString alles = e.fehler.text + u'\n' + e.fehler.detail + u'\n' + e.wert.fehler + u'\n' + e.wert.detail;
            QVERIFY2(!alles.contains(QString::fromUtf8(kToken)) && !alles.contains(QString::fromUtf8(kKennwort)), qPrintable(alles));
            QVERIFY(e.fehler.detail.contains(QStringLiteral("***")));
            if (code == 403) // der Wortlaut entscheidet weiter, woran es liegt
                QCOMPARE(e.fehler.art, wort == "Token" ? EsvFehler::Art::Token : EsvFehler::Art::Anmeldung);
        }
    }

    // Ebenso beim Abruf einer Startaufstellung, deren Ablehnung (404) im Wortlaut der ESV erscheint (R4-ESV-8).
    void ablehnungDerStartaufstellungOhneZugangsdaten()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [s] {
                if (!s->readAll().contains("\r\n\r\n"))
                    return;
                const QByteArray inhalt = "{\"code\":404,\"fehler\":\"Keine Aufstellung fuer " + QByteArray(kToken) + "\"}";
                s->write("HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                         + QByteArray::number(inhalt.size()) + "\r\n\r\n" + inhalt);
                s->disconnectFromHost();
            });
        });
        Aufbau a;
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()))));
        const auto e = hole<EsvStartaufstellung>([&](auto r) { a.client.startaufstellung(EsvAttrappe::kTurnierFormation, 1, 1, {}, {}, r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::NichtGefunden);
        QVERIFY2(e.fehler.text.contains(QStringLiteral("Keine Aufstellung")) && !e.fehler.text.contains(QString::fromUtf8(kToken)), qPrintable(e.fehler.text));
    }

    // R2-ESV-7: Bricht die Verbindung nach dem Empfang ab, geht die Meldung kein zweites Mal hinaus.
    void meldungNurEinmal_data()
    {
        QTest::addColumn<bool>("verbindungSchonOffen");
        QTest::newRow("neu") << false;
        QTest::newRow("wiederverwendet") << true;
    }
    void meldungNurEinmal()
    {
        QFETCH(bool, verbindungSchonOffen);
        Abbrecher server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        Aufbau a;
        QVERIFY(a.client.setzeBasis(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()))));
        a.client.setzeZugang({QString::fromLatin1(kBenutzer), QString::fromLatin1(kKennwort), QString::fromLatin1(kToken)});
        if (verbindungSchonOffen)
            (void)hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QVERIFY(!e.ok());
        QTest::qWait(300);
        QCOMPARE(server.meldungen, 1);
        // Für den Anwender: offen, ob angekommen; nichts vom Zurückspulen, das Qt meldet.
        QCOMPARE(e.fehler.art, EsvFehler::Art::Netz);
        QVERIFY2(e.fehler.text.contains(QStringLiteral("angekommen")), qPrintable(e.fehler.text));
    }

    void tokenFehlerMit403()
    {
        // So antwortet das Arbeitssystem ohne gültigen Kennschlüssel (beobachtet 2026-12-24).
        const EsvAntwort a = liesEsvAntwort("{\n \"code\": 403,\n \"fehler\": \"Kein g\\u00fcltiges API-Token\",\n \"detail\": null\n}");
        QCOMPARE(a.code, 403);
        QCOMPARE(a.fehler, QStringLiteral("Kein gültiges API-Token"));
        Aufbau auf;
        auf.api.antworteMit = 403;
        auf.api.fehlertextFuer403 = QStringLiteral("Kein gültiges API-Token");
        const auto e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { auf.client.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Token);
        QVERIFY(e.fehler.text.contains(QStringLiteral("Kein gültiges API-Token")));
        QCOMPARE(esvBasis(kEsvArbeitssystem).toString(), kEsvArbeitssystem);
    }

    void fehlerNurImRumpf()
    {
        // HTTP 200, aber das Antwortobjekt meldet 604: gilt als Fehler
        Aufbau a;
        a.api.fehlerImRumpf = true;
        const auto e = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Unvollstaendig);
        QCOMPARE(e.fehler.code, 604);
        QCOMPARE(e.fehler.detail, QStringLiteral("starter[0].ergebnis fehlt"));
    }

    // Prüfrunde 2026-12-31, R2-ESV-1: HTTP 200 ohne Antwortobjekt galt als angenommen.
    void schreibenOhneAntwortobjekt_data()
    {
        QTest::addColumn<QByteArray>("rumpf");
        QTest::newRow("html") << QByteArray("<!DOCTYPE html><html><body>Wartungsarbeiten</body></html>");
        QTest::newRow("leer") << QByteArray();
        QTest::newRow("abgeschnitten") << QByteArray("{\"code\":604,\"fehler\":\"Erg");
        QTest::newRow("abgeschnittener Erfolg") << QByteArray("{\"code\":200,\"fehler\":\"O");
        QTest::newRow("ohne code") << QByteArray(R"({"fehler":"OK","detail":null})");
        QTest::newRow("Liste") << QByteArray("[]");
        QTest::newRow("code 302") << QByteArray(R"({"code":302,"fehler":""})");
    }
    void schreibenOhneAntwortobjekt()
    {
        QFETCH(QByteArray, rumpf);
        Aufbau a;
        const QByteArray zettel = "[null]";
        const auto alle = [&] {
            return QList<EsvErgebnis<EsvAntwort>>{
                hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); }),
                hole<EsvAntwort>([&](auto r) { a.client.sendeAusfall(EsvAttrappe::kTurnierStandard, "{}", r); }),
                hole<EsvAntwort>([&](auto r) { a.client.sendeWrZettelPdf(EsvAttrappe::kTurnierStandard, {{QStringLiteral("a.pdf"), "%PDF-1.4"}}, r); }),
                hole<EsvAntwort>([&](auto r) { a.client.sendeWrZettelDigital(EsvAttrappe::kTurnierStandard, QStringLiteral("1"), zettel, r); })};
        };
        a.api.schreibantwort = rumpf;
        for (const auto &e : alle()) {
            QVERIFY(!e.ok());
            QCOMPARE(e.fehler.art, EsvFehler::Art::Antwort);
            QCOMPARE(e.fehler.code, 200);
            QVERIFY2(e.fehler.text.contains(QStringLiteral("ist offen")), qPrintable(e.fehler.text));
        }
        // Noch einmal senden geht, und mit Antwortobjekt gilt es als angenommen.
        a.api.schreibantwort.reset();
        for (const auto &e : alle()) {
            QVERIFY2(e.ok(), qPrintable(e.fehler.text));
            QCOMPARE(e.wert.code, 200);
        }
    }

    void zugangsdaten()
    {
        Aufbau a;
        // Falsches Kennwort
        a.client.setzeZugang({QString::fromLatin1(kBenutzer), QStringLiteral("falsch"), QString::fromLatin1(kToken)});
        auto e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Anmeldung);
        // Falscher Kennschlüssel
        a.client.setzeZugang({QString::fromLatin1(kBenutzer), QString::fromLatin1(kKennwort), QStringLiteral("fremd")});
        e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Token);
        QVERIFY(!e.fehler.text.contains(QStringLiteral("fremd")));
        // Unvollständig: es geht nichts hinaus
        const qsizetype vorher = a.api.anfragen.size();
        a.client.setzeZugang({QString::fromLatin1(kBenutzer), QString::fromLatin1(kKennwort), QString()});
        e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::KeinZugang);
        QVERIFY(e.fehler.text.contains(QStringLiteral("Kennschlüssel")));
        const auto s = hole<EsvAntwort>([&](auto r) { a.client.sendeErgebnis(EsvAttrappe::kTurnierStandard, kErgebnis, r); });
        QCOMPARE(s.fehler.art, EsvFehler::Art::KeinZugang);
        QCOMPARE(a.api.anfragen.size(), vorher);
        // Ohne Adresse ebenso
        EsvClient ohne;
        ohne.setzeZugang({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
        QVERIFY(!ohne.bereit());
        QVERIFY(!ohne.setzeBasis(QUrl(QStringLiteral("http://esv.example.org"))));
        e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { ohne.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::KeinZugang);
    }

    void pruefen()
    {
        Aufbau a;
        bool ok = false, da = false;
        QString text;
        a.client.pruefeVerbindung([&](bool o, const QString &t) { ok = o; text = t; da = true; });
        QTRY_VERIFY(da);
        QVERIFY2(ok, qPrintable(text));
        QVERIFY(text.startsWith(QStringLiteral("Verbunden")));
        QVERIFY(!text.contains(QString::fromLatin1(kKennwort)) && !text.contains(QString::fromLatin1(kToken)));
        // Fassung 2.0 nicht freigeschaltet: klare Auskunft
        a.api.antworteMit = 406;
        da = false;
        a.client.pruefeVerbindung([&](bool o, const QString &t) { ok = o; text = t; da = true; });
        QTRY_VERIFY(da);
        QVERIFY(!ok && text.contains(QStringLiteral("406")));
    }

    void weiterleitungWirdNichtBefolgt()
    {
        Aufbau a;
        a.api.leiteWeiter = true;
        const auto e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { a.client.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Antwort);
        QCOMPARE(a.api.fremd, 0); // Zugangsdaten gehen an keine andere Adresse
    }

    void nichtErreichbar()
    {
        EsvClient c;
        QVERIFY(c.setzeBasis(QUrl(QStringLiteral("http://localhost:1"))));
        c.setzeZugang({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
        const auto e = hole<QList<EsvVeranstaltungKurz>>([&](auto r) { c.veranstaltungen(r); });
        QCOMPARE(e.fehler.art, EsvFehler::Art::Netz);
    }

    void reihenfolgeUndAbbruch()
    {
        Aufbau a;
        QSignalSpy spion(&a.client, &EsvClient::wartendGeaendert);
        int fertig = 0;
        a.client.veranstaltungen([&](const auto &) { ++fertig; });
        a.client.veranstaltung(EsvAttrappe::kVeranstaltung, [&](const auto &) { ++fertig; });
        a.client.startliste(EsvAttrappe::kVeranstaltung, [&](const auto &) { ++fertig; });
        QCOMPARE(a.client.wartend(), 3);
        QTRY_COMPARE(fertig, 3);
        QCOMPARE(a.api.anfragen, (QStringList{"GET /api/v1/veranstaltungen", "GET /api/v1/turniere/4711", "GET /api/v1/startliste/veranstaltung/4711"}));
        QVERIFY(spion.size() >= 6);
        a.client.veranstaltungen([&](const auto &) { ++fertig; });
        a.client.veranstaltungen([&](const auto &) { ++fertig; });
        a.client.abbrechen();
        QCOMPARE(a.client.wartend(), 0);
        QTest::qWait(200);
        QCOMPARE(fertig, 3); // keine Rückrufe nach dem Abbruch
    }

    // Rückmeldung aus der Praxis, 2027-01-01: Die Kennung von Solo und Duo Standard/Latein kommt mit dem Turnier aus
    // der ESV und geht unverändert zurück, auch wenn danach Angaben der WDSF dazukommen.
    void esvKennungBleibt_data()
    {
        QTest::addColumn<QString>("kennung");
        QTest::addColumn<QString>("art");
        QTest::newRow("Solo") << "Solo" << "Std";
        QTest::newRow("Solo m") << "SoloMaennlich" << "Std";
        QTest::newRow("Solo w") << "SoloWeiblich" << "Lat";
        QTest::newRow("Duo") << "Duo" << "Lat";
    }

    void esvKennungBleibt()
    {
        QFETCH(QString, kennung);
        QFETCH(QString, art);
        EsvVeranstaltungsdaten daten;
        EsvTurnier e;
        e.id = 77;
        e.wettbewerbsart = kennung;
        e.turnierart = art;
        e.startgruppe = QStringLiteral("Hgr");
        e.startklasseLiga = QStringLiteral("A");
        e.turnierform = QStringLiteral("OT");
        daten.veranstaltung.turniere = {e};
        Veranstaltung v = veranstaltungAusEsv(daten);
        QCOMPARE(v.turniere.size(), size_t(1));
        Turnier &t = v.turniere.front();
        QCOMPARE(QString::fromStdString(t.wettbewerbsart),
                 kennung == QStringLiteral("Duo") ? QStringLiteral("Synchro Duo") : QStringLiteral("SoloStdLat"));
        QCOMPARE(esvWettbewerbsartSchluessel(t), kennung);
        // Ergänzung durch die WDSF: Deren Arten heißen anders, die Kennung der ESV bleibt.
        t.turnierform = "WDSF Open";
        t.wettbewerbsart = kennung == QStringLiteral("Duo") ? "Synchro Duo weiblich" : "SoloWeiblich";
        QCOMPARE(esvWettbewerbsartSchluessel(t), kennung);
        if (kennung == QStringLiteral("Solo") || kennung == QStringLiteral("Duo")) {
            // Vor dem Feld geladen (damals nur „Solo“ und „Duo“), danach um die WDSF ergänzt.
            t.esvWettbewerbsart.clear();
            QCOMPARE(esvWettbewerbsartSchluessel(t), kennung);
        }
        t.wettbewerbsart = "Einzel"; // von Hand zu etwas anderem gemacht: die alte Kennung passt nicht mehr
        QCOMPARE(esvWettbewerbsartSchluessel(t), QStringLiteral("Einzel"));
    }

    // Bis die ESV umstellt, kommt JMC noch unter dem alten Namen; im Programm steht nur JMC.
    void alterNameJmdWirdJmc()
    {
        const EsvVeranstaltung v = liesEsvVeranstaltung(R"({"id": 1, "turniere": [{"id": 5, "wettbewerbsart": "FormationJMD", "turnierart": "JMD"}],
            "funktionaere": [{"id": "DE100000001", "lizenzen": ["TL-JMD", "TL"]}]})");
        QCOMPARE(v.turniere.size(), 1);
        QCOMPARE(v.turniere.front().wettbewerbsart, QStringLiteral("FormationJMC"));
        QCOMPARE(v.turniere.front().turnierart, QStringLiteral("JMC"));
        QCOMPARE(v.funktionaere.size(), 1);
        QCOMPARE(v.funktionaere.front().lizenzen, QStringList({"TL-JMC", "TL"}));
    }

    void begriffe()
    {
        QCOMPARE(esvStartgruppeLang(QStringLiteral("Hgr")), QStringLiteral("Hauptgruppe"));
        QCOMPARE(esvStartgruppeLang(QStringLiteral("SenIII")), QStringLiteral("Senioren III"));
        QCOMPARE(esvStartgruppeLang(QStringLiteral("Jug/Hgr")), QStringLiteral("Jugend/Hauptgruppe"));
        QCOMPARE(esvStartgruppeLang(QStringLiteral("Neu")), QStringLiteral("Neu"));
        QCOMPARE(esvTurnierartLang(QStringLiteral("Kmb")), QStringLiteral("Kombination"));
        QCOMPARE(esvTurnierartLang(QStringLiteral("JMC")), QStringLiteral("JMC"));
        // Klasse E: Die ESV nennt den Tanz als Turnierart (am echten System gesehen, 2026-12-30).
        for (const auto &[kurz, name, art] : {std::tuple{"LW", "Langsamer Walzer", "Standard"}, std::tuple{"TG", "Tango", "Standard"},
                                              std::tuple{"QU", "Quickstep", "Standard"}, std::tuple{"JV", "Jive", "Latein"}}) {
            EsvTurnier e;
            e.wettbewerbsart = QStringLiteral("Einzel");
            e.startgruppe = QStringLiteral("Hgr");
            e.startklasseLiga = QStringLiteral("E");
            e.turnierart = QLatin1String(kurz);
            QVERIFY2(esvTurnierUebernehmbar(e), kurz);
            QCOMPARE(esvTurnierartLang(e.turnierart), QLatin1String(art));
            QCOMPARE(esvTurnierKurz(e), QStringLiteral("Hauptgruppe E %1").arg(QLatin1String(name)));
            e.wettbewerbsart = QStringLiteral("Solo");
            QVERIFY2(esvTurnierUebernehmbar(e) && !esvIstJmc(e.wettbewerbsart, e.turnierart), kurz);
            QCOMPARE(esvWettbewerbsartIntern(e.wettbewerbsart, e.turnierart), QStringLiteral("SoloStdLat"));
            e.wettbewerbsart = QStringLiteral("FormationStdLat");
            QVERIFY2(!esvTurnierUebernehmbar(e), kurz);
        }
        EsvTurnier t;
        t.wettbewerbsart = QStringLiteral("Mannschaft");
        t.turnierart = QStringLiteral("Lat");
        QString grund;
        QVERIFY(!esvTurnierUebernehmbar(t, &grund) && grund.contains(QStringLiteral("Mannschaft")));
        t.wettbewerbsart = QStringLiteral("Einzel");
        QVERIFY(esvTurnierUebernehmbar(t));
        t.turnierart = QStringLiteral("JMC");
        QVERIFY(!esvTurnierUebernehmbar(t)); // JMC gibt es nicht als Paarturnier
        // Formation Standard/Latein und die JMC-Wettbewerbe
        t.wettbewerbsart = QStringLiteral("FormationStdLat");
        QVERIFY(!esvTurnierUebernehmbar(t));
        t.turnierart = QStringLiteral("Lat");
        t.startgruppe = QStringLiteral("Hgr");
        t.startklasseLiga = QStringLiteral("1BL");
        t.turnierform = QStringLiteral("LT");
        QVERIFY(esvTurnierUebernehmbar(t));
        QCOMPARE(esvTurnierKurz(t), QStringLiteral("Formation Hauptgruppe 1. Bundesliga Latein"));
        QCOMPARE(esvWettbewerbsartIntern(t.wettbewerbsart), QStringLiteral("Formation"));
        QCOMPARE(esvTurnierformIntern(t), QStringLiteral("LT1"));
        t.turnierform = QStringLiteral("AT"); // D 8.1.9: auch der Aufstieg zur 1. Bundesliga
        QCOMPARE(esvTurnierformIntern(t), QStringLiteral("AT1"));
        for (const char *art : {"FormationJMC", "SmallGroup", "Solo", "SoloMaennlich", "SoloWeiblich", "Duo"}) {
            t.wettbewerbsart = QLatin1String(art);
            t.turnierart = QStringLiteral("JMC");
            QVERIFY2(esvTurnierUebernehmbar(t) && esvIstJmc(t.wettbewerbsart), art);
            QCOMPARE(esvWettbewerbsartIntern(t.wettbewerbsart), t.wettbewerbsart);
            t.turnierart = QStringLiteral("Std");
            // Nur Solo und Duo gibt es auch in Standard und Latein (TSO F III). Rückmeldung aus der Praxis,
            // 2027-01-01: Die ESV gibt die Kennung vor, auch „SoloMaennlich“ und „SoloWeiblich“.
            const bool stdLat = qstrncmp(art, "Solo", 4) == 0 || qstrcmp(art, "Duo") == 0;
            QVERIFY2(esvTurnierUebernehmbar(t) == stdLat, art);
            QVERIFY2(esvIstJmc(t.wettbewerbsart, t.turnierart) != stdLat, art);
            t.turnierart = QStringLiteral("Kmb");
            QVERIFY2(!esvTurnierUebernehmbar(t), art);
        }
        QCOMPARE(esvWettbewerbsartIntern(QStringLiteral("Solo"), QStringLiteral("Std")), QStringLiteral("SoloStdLat"));
        QCOMPARE(esvWettbewerbsartIntern(QStringLiteral("Duo"), QStringLiteral("Lat")), QStringLiteral("Synchro Duo"));
        QCOMPARE(esvWettbewerbsartIntern(QStringLiteral("Duo"), QStringLiteral("JMC")), QStringLiteral("Duo"));
        QCOMPARE(esvLigaLang(QStringLiteral("2BL")), QStringLiteral("2. Bundesliga"));
        QCOMPARE(esvLigaLang(QStringLiteral("OL")), QStringLiteral("Oberliga"));
        QCOMPARE(esvLigaLang(QStringLiteral("D")), QStringLiteral("D"));
    }

    void uebernahme()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy liste(&lader, &EsvVeranstaltungslader::listeGeladen);
        lader.ladeListe();
        QTRY_COMPARE(liste.size(), 1);
        QCOMPARE(liste.at(0).at(0).value<QList<EsvVeranstaltungKurz>>().size(), 2);

        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        const auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        EsvImportbericht b;
        const Veranstaltung v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.titel, std::string("Frühjahrsturnier Musterstadt"));
        QCOMPARE(v.datumVon, std::string("2027-03-13"));
        QCOMPARE(v.turnierstaette.ort, std::string("Musterstadt"));
        QCOMPARE(v.ausrichter.name, std::string("TSC Erfunden Musterstadt"));
        QCOMPARE(v.ausrichter.ltv, std::string("TBW"));
        QCOMPARE(v.flaechen.size(), std::size_t(1));
        QCOMPARE(v.flaechen[0].kuerzel, std::string("A"));
        QCOMPARE(v.flaechen[0].laenge, 16.5);

        // Paarturniere, Formation und JMC kommen mit; die Mannschaft bleibt weg und steht im Bericht
        QCOMPARE(b.turniere, 6);
        QCOMPARE(v.turniere.size(), std::size_t(6));
        QVERIFY(b.hinweise.join(QLatin1Char('\n')).contains(QStringLiteral("„Mannschaft“")));
        const Turnier &std = v.turniere[0], &lat = v.turniere[1];
        QCOMPARE(std.turnierNummer, std::string("9001")); // ESV-Turnier-ID für den Upload
        QCOMPARE(std.turnierform, std::string("OT"));
        QCOMPARE(std.startgruppe, std::string("Hauptgruppe"));
        QCOMPARE(std.startklasse, std::string("D"));
        QCOMPARE(std.turnierart, std::string("Standard"));
        QCOMPARE(std.datum, std::string("2027-03-13"));
        QCOMPARE(std.uhrzeit, std::string("14:00"));
        QCOMPARE(lat.uhrzeit, std::string("15:30")); // korrigierte Startzeit
        QCOMPARE(std.zulassung, std::string("DTV"));
        QCOMPARE(std.startgeld, Cent(1250));
        QCOMPARE(std.flaecheId, v.flaechen[0].id);
        QCOMPARE(std.ablauf.turnierrang, std::string("II"));
        QVERIFY(!std.taenze.empty());

        // Wertungsrichter und Turnierleitung
        QCOMPARE(b.wertungsrichter, 3);
        QCOMPARE(std.wertungsrichterIds.size(), std::size_t(3));
        QCOMPARE(v.wertungsrichter[0].kennung, std::string("A"));
        QCOMPARE(v.wertungsrichter[0].name, std::string("Dr. Anna Ahorn"));
        QCOMPARE(v.wertungsrichter[0].verbandsId, std::string("DE100000001"));
        QCOMPARE(v.wertungsrichter[0].verein.ltv, std::string("TBW"));
        QCOMPARE(v.wertungsrichter[2].wdsfId, std::string("10090003")); // MIN in ihr eigenes Feld
        QVERIFY(v.wertungsrichter[0].wdsfId.empty());
        QCOMPARE(v.funktionaere.size(), std::size_t(2)); // dieselben Personen in beiden Turnieren
        QCOMPARE(findeFunktionaer(v, std.rollen.turnierleiterId)->name, std::string("Theo Tanne"));
        QCOMPARE(findeFunktionaer(v, std.rollen.beisitzerIds.at(0))->verbandsId, std::string("DE100000008"));
        QCOMPARE(lat.rollen.turnierleiterId, std.rollen.turnierleiterId);
        QCOMPARE(std.rollen.chairmanId, 0);

        // Starter und Meldungen
        QCOMPARE(b.starter, 6); // 70003 hat nur eine Meldung, und die ist gesperrt
        QCOMPARE(b.meldungen, 7);
        const Starter &s = v.starter[0];
        QCOMPARE(s.paarId, std::string("70001"));
        QCOMPARE(s.partner.nachname, std::string("Muster"));
        QCOMPARE(s.partner.dtvId, std::string("DE200000001"));
        QCOMPARE(s.partnerin.vorname, std::string("Erika"));
        QCOMPARE(s.verein.nation, std::string("GER"));
        QCOMPARE(s.startbuch.size(), std::size_t(2));
        QCOMPARE(s.startbuch[0].turnierart, std::string("Standard"));
        QCOMPARE(s.startbuch[0].startgruppe, std::string("Hauptgruppe"));
        QCOMPARE(s.startbuch[0].startklasse, std::string("D"));
        QCOMPARE(s.startbuch[0].punkte, 95);
        QCOMPARE(s.startbuch[0].zielPunkte, 100);
        QCOMPARE(s.startbuch[0].platzierungBis, 5);
        QCOMPARE(std.meldungen.size(), std::size_t(2));
        QCOMPARE(lat.meldungen.size(), std::size_t(2));
        QVERIFY(meldungVon(std, s.id) && meldungVon(std, s.id)->startnummer > 0);
        QCOMPARE(meldungVon(lat, v.starter[1].id)->status, Meldestatus::Abgemeldet);
        const QString hinweise = b.hinweise.join(QLatin1Char('\n'));
        QVERIFY2(hinweise.contains(QStringLiteral("Startsperre")) && hinweise.contains(QStringLiteral("Nirgends")), qPrintable(hinweise));
        QVERIFY(hinweise.contains(QStringLiteral("noch nicht final")));

        // Formation Standard/Latein: Team mit Trainer und Musiktitel, Liga und Art des Regelwerks
        const Turnier &fo = v.turniere[2];
        QCOMPARE(fo.turnierNummer, std::string("9003"));
        QCOMPARE(fo.wettbewerbsart, std::string("Formation"));
        QCOMPARE(fo.startklasse, std::string("Oberliga"));
        QCOMPARE(fo.turnierart, std::string("Latein"));
        QCOMPARE(fo.turnierform, std::string("LT"));
        QCOMPARE(fo.taenze, std::vector<std::string>{"Vortrag"});
        QCOMPARE(fo.meldungen.size(), std::size_t(1));
        const Starter &team = v.starter[2];
        QCOMPARE(team.art, StarterArt::Team);
        QCOMPARE(team.teamname, std::string("TSC Erfunden A"));
        QCOMPARE(team.trainer, std::string("Toni Trainer"));
        QCOMPARE(team.musikthema, std::string("Stadt im Licht"));
        QCOMPARE(team.paarId, std::string("80001"));
        QVERIFY(team.partner.nachname.empty());
        QCOMPARE(team.startbuch[0].startklasse, std::string("Oberliga"));
        QCOMPARE(meldungVon(fo, team.id)->startnummer, 12);
        // JMC: Formation als Team, Solistin, Duo; Wettbewerbsart mit dem Schlüssel der ESV
        const Turnier &jf = v.turniere[3], &solo = v.turniere[4], &duo = v.turniere[5];
        QCOMPARE(jf.wettbewerbsart, std::string("FormationJMC"));
        QCOMPARE(jf.startgruppe, std::string("Jugend"));
        QCOMPARE(jf.startklasse, std::string("Verbandsliga"));
        QCOMPARE(jf.turnierart, std::string("JMC"));
        QCOMPARE(jf.taenze, std::vector<std::string>{"Vortrag"});
        QCOMPARE(v.starter[3].art, StarterArt::Team);
        QCOMPARE(v.starter[3].teamname, std::string("Jazzwerk"));
        QCOMPARE(meldungVon(jf, v.starter[3].id)->startnummer, 7);
        QCOMPARE(solo.wettbewerbsart, std::string("SoloWeiblich"));
        QCOMPARE(v.starter[4].art, StarterArt::Einzel);
        QCOMPARE(v.starter[4].partner.nachname, std::string("Solo"));
        QVERIFY(meldungVon(solo, v.starter[4].id));
        QCOMPARE(duo.wettbewerbsart, std::string("Duo"));
        QCOMPARE(v.starter[5].art, StarterArt::Paar);
        QCOMPARE(v.starter[5].partner.nachname, std::string("Duett"));
        QCOMPARE(v.starter[5].partnerin.nachname, std::string("Zweit"));
        // Aufstellung aus der Startliste
        QCOMPARE(team.aufstellung.size(), std::size_t(4));
        QCOMPARE(team.aufstellung[0].person.nachname, std::string("Nachname0"));
        QVERIFY(team.aufstellung[0].startet && !team.aufstellung[3].startet);
        QCOMPARE(team.aufstellungMin, 6);
        QCOMPARE(team.aufstellungMax, 8);
        QCOMPARE(team.aufstellungAusland, -1);
        QCOMPARE(v.esv.veranstaltung, EsvAttrappe::kVeranstaltung);
        QCOMPARE(v.esv.status, 1);
        QVERIFY(std.ausEsv && std.esvNachmeldung && !lat.esvNachmeldung);

        // Auswahl: nur ein Turnier, nur dessen Starter
        const Veranstaltung nur = veranstaltungAusEsv(daten, {EsvAttrappe::kTurnierStandard}, &b);
        QCOMPARE(nur.turniere.size(), std::size_t(1));
        QCOMPARE(b.starter, 2);
        QCOMPARE(b.meldungen, 2);

        // Alle Lizenzträger kommen mit der Startliste (DTV 1.4) und stehen bei den Beteiligten
        QVERIFY(a.api.anfragen.join(QLatin1Char('\n')).contains(QStringLiteral("GET /api/v1/funktionaere/2027")));
        QCOMPARE(daten.lizenzjahr, 2027);
        // Starterliste der Wettbewerbsart nur, weil 9001 Nachmeldungen erlaubt (DTV 5.1)
        QVERIFY(a.api.anfragen.contains(QStringLiteral("GET /api/v1/startliste/wettbewerbsart/Einzel")));
        QCOMPARE(daten.nachmelder.keys(), QStringList{QStringLiteral("Einzel")});
        QVERIFY(!daten.nachmelder.value(QStringLiteral("Einzel")).isEmpty());
        QVERIFY(daten.hinweise.isEmpty() && daten.lizenztraeger.size() >= 3);
        QCOMPARE(findeFunktionaer(v, std.rollen.turnierleiterId)->esvLizenzen.lizenzen, std::vector<std::string>{"TL"});
        QCOMPARE(findeFunktionaer(v, std.rollen.turnierleiterId)->esvLizenzen.jahr, 2027);

        // Fehler beim Laden
        QSignalSpy fehler(&lader, &EsvVeranstaltungslader::fehlgeschlagen);
        lader.ladeDaten(1);
        QTRY_COMPARE(fehler.size(), 1);
        QCOMPARE(geladen.size(), 1);
    }

    // DTV 1.4, 1.4.1: verschlüsselt, nur mit DE-Nummer, nach sieben Tagen gelöscht
    void bestandDerLizenztraeger()
    {
        QTemporaryDir ordner;
        const QString datei = ordner.filePath(QStringLiteral("esv/bestand.tze"));
        const QByteArray schluessel(32, 'k');
        EsvLizenztraeger l;
        l.id = QStringLiteral("DE100000007");
        l.titel = QStringLiteral("Dr.");
        l.vorname = QStringLiteral("Theo");
        l.nachname = QStringLiteral("Tanne");
        l.wdsfMin = QStringLiteral("10090007");
        l.club.name = QStringLiteral("TSC Erfunden");
        l.club.ltv.name = QStringLiteral("TBW");
        l.staat = QStringLiteral("GER");
        l.lizenzen = QStringList{QStringLiteral("TL"), QStringLiteral("WR-A-Std")};
        EsvBestand b, zurueck;
        b.setzeLizenztraeger({l}, 2027);
        b.geladen = QDateTime(QDate(2027, 3, 1), QTime(12, 0), Qt::UTC);
        QVERIFY(!speichereEsvBestand(b, "kurz", datei));
        QVERIFY(speichereEsvBestand(b, schluessel, datei));
        QFile f(datei);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray roh = f.readAll();
        f.close();
        QVERIFY(!roh.contains("Tanne") && !roh.contains("DE1000") && qUncompress(roh.mid(31)).isEmpty());

        const QDateTime tag3 = b.geladen.addDays(3);
        QVERIFY(ladeEsvBestand(zurueck, schluessel, datei, tag3));
        QCOMPARE(zurueck.lizenzjahr(), 2027);
        QCOMPARE(zurueck.geladen, b.geladen);
        const EsvLizenztraeger *x = zurueck.lizenztraeger(QStringLiteral(" de100000007 "));
        QVERIFY(x && x->nachname == l.nachname && x->titel == l.titel && x->club.ltv.name == l.club.ltv.name && x->lizenzen == l.lizenzen
                && x->wdsfMin == l.wdsfMin && x->staat == l.staat);
        // Weder Name noch Teil der Nummer finden etwas
        for (const char *s : {"Tanne", "Theo Tanne", "DE10000000", "100000007", ""})
            QVERIFY(!zurueck.lizenztraeger(QString::fromLatin1(s)));
        // Falscher Schlüssel, veränderte Datei
        QVERIFY(!ladeEsvBestand(zurueck, QByteArray(32, 'x'), datei, tag3) && !zurueck.hatLizenztraeger());
        roh[40] = static_cast<char>(roh.at(40) ^ 1);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(roh) == roh.size());
        f.close();
        QVERIFY(!ladeEsvBestand(zurueck, schluessel, datei, tag3) && !zurueck.hatLizenztraeger());
        // Frist: am siebten Tag weg, auch ohne Schlüssel
        QVERIFY(speichereEsvBestand(b, schluessel, datei));
        QVERIFY(!loescheAbgelaufenenEsvBestand(datei, b.geladen.addDays(7).addSecs(-1)) && QFile::exists(datei));
        QVERIFY(loescheAbgelaufenenEsvBestand(datei, b.geladen.addDays(7)) && !QFile::exists(datei));
        QVERIFY(speichereEsvBestand(b, schluessel, datei));
        QVERIFY(!ladeEsvBestand(zurueck, schluessel, datei, b.geladen.addDays(8)) && !QFile::exists(datei));
    }

    // DTV 5.1: Nachmelder per Nummer aus der Starterliste der Wettbewerbsart ergänzen
    void nachmelderAbgleichen()
    {
        EsvStarter es;
        es.id = 70099;
        es.personen = {EsvPerson{QStringLiteral("DE200000091"), {}, QStringLiteral("Nora"), QStringLiteral("Neu"), QStringLiteral("w"), {}, {}, false},
                       EsvPerson{QStringLiteral("DE200000092"), {}, QStringLiteral("Nils"), QStringLiteral("Neu"), QStringLiteral("m"), {}, {}, false}};
        es.club.name = QStringLiteral("TSC Erfunden");
        EsvStartbuch sb;
        sb.turnierart = QStringLiteral("Std");
        sb.startgruppe = QStringLiteral("Hgr");
        sb.startklasse = QStringLiteral("C");
        sb.punkteIst = 42;
        sb.verwarnungSchrittbegrenzung = true;
        es.startbuch = {sb};
        QTemporaryDir ordner;
        const QString datei = ordner.filePath(QStringLiteral("bestand.tze")), einzel = QStringLiteral("Einzel");
        EsvBestand b, z;
        b.geladen = QDateTime::currentDateTimeUtc();
        b.setzeNachmelder(einzel, {es});
        QVERIFY(speichereEsvBestand(b, QByteArray(32, 'k'), datei) && ladeEsvBestand(z, QByteArray(32, 'k'), datei));
        QVERIFY(z.hatNachmelder(einzel) && !z.hatNachmelder(QStringLiteral("Solo")));
        QVERIFY(z.nachmelder(einzel, QStringLiteral("Neu")).isEmpty() && z.nachmelder(einzel, QStringLiteral("DE20000009")).isEmpty()
                && z.nachmelder(einzel, QString()).isEmpty());
        QCOMPARE(z.nachmelder(einzel, QStringLiteral("70099")).size(), 1);
        const EsvStarter fund = z.nachmelder(einzel, QStringLiteral("de200000091")).value(0);
        const Turnier t;
        Starter s;
        s.id = 5;
        QVERIFY(uebernimmNachmelder(s, fund, t));
        QCOMPARE(s.id, 5);
        QCOMPARE(s.partner.vorname, std::string("Nils")); // der Herr zuerst
        QCOMPARE(s.partnerin.dtvId, std::string("DE200000091"));
        QCOMPARE(s.startbuch.size(), std::size_t(1));
        QCOMPARE(s.startbuch[0].startklasse, std::string("C"));
        QCOMPARE(s.startbuch[0].punkte, 42);
        QVERIFY(s.startbuch[0].verwarnungSchritt && s.ausEsv);
        // Nennt die ESV keine Namen: die getippten bleiben, nicht gesperrt
        for (EsvPerson &p : es.personen)
            p.vorname = p.nachname = QString();
        Starter getippt;
        getippt.partner = {"Nils", "Neu"};
        getippt.partnerin = {"Nora", "Neu"};
        QVERIFY(uebernimmNachmelder(getippt, es, t));
        QVERIFY(getippt.partner.vorname == "Nils" && getippt.partner.dtvId == "DE200000092" && !getippt.ausEsv && getippt.startbuch.size() == 1);
        // Derselbe Starter: gleiche ID oder genau dieselben Personen
        QVERIFY(istDerselbeStarter(s, es));
        s.paarId.clear();
        QVERIFY(istDerselbeStarter(s, es));
        s.partner.dtvId = "DE200000093";
        QVERIFY(!istDerselbeStarter(s, es));
    }

    // Welche Rangliste zum Turnier gehört und wann es keine Sterne gibt (TSO 2027 F I 4.2.4, 4.4.4)
    void ranglisteZumTurnier()
    {
        const Regelwerk regeln = sternregeln();
        Turnier t;
        t.turnierform = "RLT";
        t.startgruppe = "Hauptgruppe";
        t.startklasse = "S";
        t.turnierart = "Standard";
        QString grund;
        QCOMPARE(esvRanglisteZumTurnier(t, regeln), QStringLiteral("Hgr-Std"));
        for (const auto &[name, liste] : {std::pair("Hgr. II", "HgrII-Std"), std::pair("Senioren III", "SenIII-Std"), std::pair("Jugend", "Jug-Std"), std::pair("Masterclass I", "MCI-Std")}) {
            t.startgruppe = name;
            QCOMPARE(esvRanglisteZumTurnier(t, regeln), QLatin1String(liste));
        }
        t.startgruppe = "Hauptgruppe";
        t.esvRanglistenId = "Hgr-RS-Std"; // was die ESV nennt, geht vor
        QCOMPARE(esvRanglisteZumTurnier(t, regeln), QStringLiteral("Hgr-RS-Std"));
        t.wdsfNummer = "4711"; // zugleich WDSF: beim RLT keine Sterne
        QVERIFY(esvRanglisteZumTurnier(t, regeln, &grund).isEmpty() && grund.contains(QStringLiteral("4.4.4.1")));
        t.wdsfNummer.clear();
        t.turnierform = "OT";
        QVERIFY(esvRanglisteZumTurnier(t, regeln, &grund).isEmpty() && !grund.isEmpty());
    }

    void sterneNachRangliste()
    {
        const Regelwerk regeln = sternregeln();
        const auto baue = [](int paare, Veranstaltung &v, Turnier &t, EsvRangliste &l) {
            v = {};
            t = {};
            l = {};
            l.id = QStringLiteral("Hgr-Std");
            for (int i = 1; i <= paare; ++i) {
                Starter s;
                s.id = i;
                s.paarId = std::to_string(70000 + i);
                v.starter.push_back(s);
                Meldung m;
                m.starterId = i;
                m.startnummer = 100 + i;
                t.meldungen.push_back(m);
                EsvRanglistenplatz p;
                p.starter = 70000 + i;
                p.rang = i;
                l.starter.prepend(p); // die Reihenfolge der Liste zählt nicht, der Rang schon
            }
        };
        const auto zahl = [](const EsvSternvorschlag &e, int sterne) {
            return std::count_if(e.zeilen.begin(), e.zeilen.end(), [sterne](const EsvSternzeile &z) { return z.vorschlag == sterne; });
        };
        Veranstaltung v;
        Turnier t;
        EsvRangliste l;
        baue(17, v, t, l);
        QCOMPARE(zahl(esvSternvorschlag(v, t, l, regeln), 1), 0);
        baue(18, v, t, l);
        EsvSternvorschlag e = esvSternvorschlag(v, t, l, regeln);
        QVERIFY(zahl(e, 1) == 4 && zahl(e, 2) == 0 && e.zeilen[3].vorschlag == 1 && e.zeilen[4].vorschlag == 0);
        // Der Führende startet nicht: Der nächste rückt nach (4.2.4.4). 19 gemeldet, 18 starten.
        baue(19, v, t, l);
        t.meldungen[0].status = Meldestatus::Abgemeldet;
        e = esvSternvorschlag(v, t, l, regeln);
        QVERIFY(e.paare == 18 && e.zeilen[0].vorschlag == 0 && e.zeilen[4].vorschlag == 1 && zahl(e, 1) == 4);
        // Zwei Sterne ab 80; geteilter Rang an der Grenze gibt einen Stern (4.2.4.3)
        baue(80, v, t, l);
        e = esvSternvorschlag(v, t, l, regeln);
        QVERIFY(zahl(e, 2) == 8 && zahl(e, 1) == 8 && e.zeilen[7].vorschlag == 2 && e.zeilen[8].vorschlag == 1 && !e.geteilt);
        for (EsvRanglistenplatz &p : l.starter) {
            if (p.rang == 9)
                p.rang = 8;
            if (p.rang == 17)
                p.rang = 16;
        }
        e = esvSternvorschlag(v, t, l, regeln);
        QVERIFY(e.geteilt && zahl(e, 2) == 7 && zahl(e, 1) == 10);
        // Eintragen, nicht mehr nach der ersten Runde
        QHash<int, int> sterne;
        for (const EsvSternzeile &z : std::as_const(e.zeilen))
            if (z.vorschlag)
                sterne.insert(z.starterId, z.vorschlag);
        QCOMPARE(uebernimmEsvSterne(t, sterne, l, "2027-03-13T09:00:00"), 17);
        QVERIFY(t.meldungen[0].gesetztFuerRunde == 3 && t.meldungen[16].gesetztFuerRunde == 2 && t.meldungen[17].gesetztFuerRunde == 0);
        QCOMPARE(t.ablauf.vermerke.size(), std::size_t(1));
        t.runden.push_back({});
        QCOMPARE(uebernimmEsvSterne(t, {}, l, "2027-03-13T09:00:00"), 0);
        QCOMPARE(t.meldungen[0].gesetztFuerRunde, 3);
    }

    // Digitale Startaufstellung: Parameter, Antwort, Fehler
    void startaufstellung()
    {
        Aufbau a;
        const auto ruf = [&](int team, int karte, const QString &gelesen = {}, const QDateTime &zeitpunkt = {}) {
            return hole<EsvStartaufstellung>([&](auto r) {
                a.client.startaufstellung(EsvAttrappe::kTurnierFormation, team, karte, gelesen, zeitpunkt, r);
            });
        };
        // Vorschau: kein Vermerk bei der ESV
        auto e = ruf(EsvAttrappe::kTeamFormation, 3);
        QVERIFY2(e.ok(), qPrintable(e.fehler.text));
        QCOMPARE(e.wert.version, 2);
        QCOMPARE(e.wert.einsatz.size(), 2);
        QCOMPARE(e.wert.einsatz.at(1).id, QStringLiteral("DE300000001"));
        QCOMPARE(e.wert.ersatz.size(), 1);
        QVERIFY(e.wert.erstelltAm.isValid() && !e.wert.gelesenAm.isValid());
        QCOMPARE(a.api.abfragen.last(), QStringLiteral("startkarte=3"));
        QVERIFY(a.api.gelesen.isEmpty());
        QCOMPARE(a.api.xToken, kToken);
        // Zeitpunkt: das „+“ kommt als Plus an, nicht als Leerzeichen
        QVERIFY(ruf(EsvAttrappe::kTeamFormation, 3, {}, QDateTime::fromString(QStringLiteral("2027-03-13T14:00:00+01:00"), Qt::ISODate)).ok());
        QCOMPARE(a.api.abfragen.last(), QStringLiteral("startkarte=3&zeitpunkt=2027-03-13T14:00:00+01:00"));
        QVERIFY(a.api.gelesen.isEmpty());
        // Verbindlich; eine ältere Startkarte genügt, wenn alle darauf stehen
        e = ruf(EsvAttrappe::kTeamFormation, 2, QStringLiteral("VR"));
        QVERIFY(e.ok() && e.wert.startkarte == 3);
        QCOMPARE(a.api.gelesen, QStringList{QStringLiteral("VR")});
        // 409 und 404 mit dem Wortlaut der ESV, ohne Wiederholung
        const qsizetype vorher = a.api.anfragen.size();
        e = ruf(EsvAttrappe::kTeamFormation, 1, QStringLiteral("ER"));
        QCOMPARE(e.fehler.art, EsvFehler::Art::Konflikt);
        QCOMPARE(e.fehler.text, QStringLiteral("Startkartenversion 1 ist veraltet, aktuell ist Version 3"));
        QCOMPARE(a.api.anfragen.size(), vorher + 1);
        e = ruf(1, 3);
        QVERIFY(e.fehler.art == EsvFehler::Art::NichtGefunden && e.fehler.text == QStringLiteral("Mannschaft nicht gefunden"));
        QCOMPARE(a.api.gelesen.size(), 1);
        // Unvollständige oder fremde Antwort zählt nicht als leere Aufstellung
        bool ok = true;
        liesEsvStartaufstellung(R"({"turnier":1,"mannschaft":2,"version":1})", &ok);
        QVERIFY(!ok);
    }

    // R4-ESV-1: Ein erneuter Abruf setzte die hier gewählte Aufstellung eines Teams ohne Hinweis zurück, auch für eine getanzte Runde.
    void gewaehlteAufstellungBleibtBeimAbruf()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        const auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        const auto team = [](auto &d) -> auto & {
            return *std::find_if(d.startliste.starter.begin(), d.startliste.starter.end(), [](const EsvStarter &s) { return s.id == EsvAttrappe::kTeamFormation; });
        };
        const auto nennt = [](const EsvAbgleichbericht &b) { return b.hinweise.join(u'\n').contains(QStringLiteral("hier gewählte Aufstellung")); };
        for (const bool begonnen : {false, true}) {
            Veranstaltung v = veranstaltungAusEsv(daten);
            const int id = v.starter[2].id;
            const std::vector<std::string> vorgabe = aufgestellte(v.starter[2]);
            QCOMPARE(vorgabe.size(), std::size_t(3));
            QVERIFY(!nennt(aktualisiereAusEsv(v, daten))); // nichts geändert: kein Hinweis
            // Von Hand: der vierte statt des ersten
            std::vector<std::string> gewaehlt(vorgabe.begin() + 1, vorgabe.end());
            gewaehlt.push_back(aktivenschluessel(v.starter[2].aufstellung[3]));
            setzeStartende(v, v.turniere[2], 0, id, gewaehlt);
            if (begonnen) {
                Runde r;
                r.startnummern = {12};
                v.turniere[2].runden = {r};
                beginneTurnier(v.turniere[2], "2027-03-13T10:00:00");
            }
            QVERIFY(nennt(aktualisiereAusEsv(v, daten)));
            QCOMPARE(startende(v.turniere[2], 0, v.starter[2]), gewaehlt);
            // Die ESV tauscht eine Person aus, die hier aufgestellt ist.
            auto anders = daten;
            EsvPerson &p = team(anders).personen[1];
            p.id = QStringLiteral("DE300000099");
            p.nachname = QStringLiteral("Neuling");
            QVERIFY(nennt(aktualisiereAusEsv(v, anders)));
            auto danach = startende(v.turniere[2], 0, v.starter[2]);
            std::ranges::sort(danach); // wer bei der ESV fehlt, steht hinten in der Liste
            QVERIFY(std::find(danach.begin(), danach.end(), "DE300000099") == danach.end()); // rückt nicht von selbst ein
            if (begonnen) // wer getanzt hat, bleibt
                QCOMPARE(danach, (std::ranges::sort(gewaehlt), gewaehlt));
            else
                QCOMPARE(danach.size(), std::size_t(2));
        }
        // Ohne eigene Auswahl gilt ein Tausch der ESV vor Beginn wie bisher.
        Veranstaltung v = veranstaltungAusEsv(daten);
        auto anders = daten;
        team(anders).personen[1].id = QStringLiteral("DE300000099");
        QVERIFY(!nennt(aktualisiereAusEsv(v, anders)));
        QCOMPARE(aufgestellte(v.starter[2]).size(), std::size_t(3));
    }

    // Kennzeichen und Startkarte aus der Startliste; die geprüfte Version ändert ein erneuter Abruf nicht
    void digitaleAufstellungAusStartliste()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        QCOMPARE(daten.startliste.digitaleStartaufstellung, QList<int>{EsvAttrappe::kTurnierFormation});
        Veranstaltung v = veranstaltungAusEsv(daten);
        const Turnier &f = v.turniere[2];
        Starter &team = v.starter[2];
        QVERIFY(f.digitaleAufstellung && !v.turniere[0].digitaleAufstellung && !v.turniere[3].digitaleAufstellung);
        QCOMPARE(team.startkarte, 3);
        QCOMPARE(v.starter[3].startkarte, -1); // nicht geliefert
        const Aufstellungsanfrage q = aufstellungsanfrage(v, f, team.id);
        QVERIFY(q.turnier == EsvAttrappe::kTurnierFormation && q.mannschaft == EsvAttrappe::kTeamFormation && q.startkarte == 3);
        for (EsvStarter &s : daten.startliste.starter)
            if (s.id == EsvAttrappe::kTeamFormation)
                s.aufstellungVersion = 5;
        const EsvAbgleichbericht b = aktualisiereAusEsv(v, daten);
        QVERIFY(v.starter[2].startkarte == 3 && v.starter[2].startkarteEsv == 5);
        QVERIFY(b.hinweise.join(QLatin1Char('\n')).contains(QStringLiteral("Startkarte Version 5, geprüft ist Version 3")));
        bestaetigeStartkarte(v.turniere[2], v.starter[2]);
        QCOMPARE(aufstellungsanfrage(v, v.turniere[2], v.starter[2].id).startkarte, 5);
        QVERIFY(!aktualisiereAusEsv(v, daten).hinweise.join(QLatin1Char('\n')).contains(QStringLiteral("Startkarte")));
        // Der eigene Kurzname bleibt, bis die ESV den Namen ändert
        v.starter[2].kurzname = "Erfunden A";
        aktualisiereAusEsv(v, daten);
        QCOMPARE(v.starter[2].kurzname, std::string("Erfunden A"));
        for (EsvStarter &s : daten.startliste.starter)
            if (s.id == EsvAttrappe::kTeamFormation)
                s.teamName = QStringLiteral("TSC Erfunden B");
        aktualisiereAusEsv(v, daten);
        QCOMPARE(v.starter[2].teamname, std::string("TSC Erfunden B"));
        QVERIFY(v.starter[2].kurzname.empty());
        // Das Kennzeichen kann wegfallen; dann wird nicht mehr abgefragt
        daten.startliste.digitaleStartaufstellung.clear();
        aktualisiereAusEsv(v, daten);
        QVERIFY(!v.turniere[2].digitaleAufstellung && aufstellungsanfrage(v, v.turniere[2], v.starter[2].id).turnier == 0);
        // In alten Antworten fehlen beide Felder; null heißt 0
        bool ok = false;
        const EsvStartliste l = liesEsvStartliste(R"({"starter":[{"id":1,"team":{"name":"A","aufstellungVersion":null}},{"id":2,"team":{"name":"B"}}]})", &ok);
        QVERIFY(ok && l.digitaleStartaufstellung.isEmpty() && l.starter.at(0).aufstellungVersion == 0 && l.starter.at(1).aufstellungVersion == -1);
    }

    // ESV-1: Eine in der ESV zurückgenommene Abmeldung kommt an; eine im Programm eingetragene bleibt.
    void abmeldungDerEsvZurueckgenommen()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        const auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        EsvVeranstaltungsdaten ab = daten;
        for (EsvMeldung &x : ab.startliste.starter[0].meldungen)
            x.meldung = false;
        for (const bool ersterAbruf : {true, false}) { // schon so geladen, oder erst beim erneuten Laden abgemeldet
            Veranstaltung v = veranstaltungAusEsv(ersterAbruf ? ab : daten);
            const int muster = v.starter[0].id;
            if (!ersterAbruf)
                QVERIFY(aktualisiereAusEsv(v, ab).fehler.isEmpty());
            QCOMPARE(meldungVon(v.turniere[0], muster)->status, Meldestatus::Abgemeldet);
            const EsvAbgleichbericht b = aktualisiereAusEsv(v, daten);
            QCOMPARE(meldungVon(v.turniere[0], muster)->status, Meldestatus::Regulaer);
            QVERIFY(b.neu >= 1);
            meldungVon(v.turniere[0], muster)->status = Meldestatus::Abgemeldet; // jetzt im Programm
            aktualisiereAusEsv(v, daten);
            QCOMPARE(meldungVon(v.turniere[0], muster)->status, Meldestatus::Abgemeldet);
        }
    }

    // R2-ESV-8: Eine nur gespeicherte ESV-Datei steht in der Abschlussliste anders da als ein angenommenes Ergebnis.
    void angenommenStehtInDerAbschlussliste()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        t.ablauf.esvErstellt = true;
        v.turniere.push_back(t);
        Abschlusslage l = abschlusslageImTurnier(v, v.turniere[0], {});
        l.esvNoetig = true;
        const auto hat = [](const Abschlusslage &x, const char *wort) {
            return std::ranges::any_of(erledigteAbschlusspunkte(x), [&](const std::string &p) { return p.find(wort) != std::string::npos; });
        };
        QVERIFY(hat(l, "ESV-Ergebnisdatei erstellt") && !hat(l, "angenommen"));
        v.turniere[0].ablauf.esvAngenommen = true;
        l = abschlusslageImTurnier(v, v.turniere[0], {});
        l.esvNoetig = true;
        QVERIFY(hat(l, "angenommen"));
    }

    // R2-ESV-9: Erneutes Laden nennt geänderte Startzeit, Klasse, Wertungsrichter und Turnierleitung.
    void geaenderteTurnierangabenGenannt()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        const auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        Veranstaltung v = veranstaltungAusEsv(daten);
        const auto abgleich = [&](const EsvVeranstaltungsdaten &d) { return aktualisiereAusEsv(v, d).hinweise.join(u'\n'); };
        const QStringList worte{QStringLiteral("Startzeit"), QStringLiteral("Startklasse"), QStringLiteral("Wertungsrichter"), QStringLiteral("Turnierleiter")};
        const QString ohne = abgleich(daten);
        QVERIFY2(!ohne.contains(QStringLiteral("laut ESV jetzt")), qPrintable(ohne));
        for (const QString &w : worte)
            QVERIFY2(!ohne.contains(w), qPrintable(ohne));
        EsvVeranstaltungsdaten neu = daten;
        EsvTurnier &t = neu.veranstaltung.turniere[0];
        QVERIFY(!t.wertungsrichter.isEmpty());
        t.startzeit = t.startzeitKorrigiert = QStringLiteral("23:45");
        t.startklasseLiga = QStringLiteral("S");
        t.wertungsrichter.removeLast();
        t.turnierleiter = QStringLiteral("DE999999999");
        const QString text = abgleich(neu);
        for (const QString &w : worte)
            QVERIFY2(text.contains(w), qPrintable(w + QStringLiteral(": ") + text));
        QVERIFY(text.contains(QStringLiteral("23:45")));
    }

    // Die ESV vergibt Startnummern je Turnier: Nr. 1 gibt es in jedem, innerhalb eines Turniers nur einmal
    void startnummernJeTurnier()
    {
        EsvVeranstaltungsdaten daten;
        daten.veranstaltung.von = daten.veranstaltung.bis = QDate(2027, 1, 16);
        for (int id : {1, 2}) {
            EsvTurnier t;
            t.id = id;
            t.wettbewerbsart = QStringLiteral("FormationStdLat");
            t.turnierart = QStringLiteral("Lat");
            t.startgruppe = QStringLiteral("Hgr");
            t.startklasseLiga = id == 1 ? QStringLiteral("OL") : QStringLiteral("LL");
            t.turnierform = QStringLiteral("LT");
            daten.veranstaltung.turniere << t;
        }
        const auto team = [&](int id, const QList<std::pair<int, int>> &meldungen) {
            EsvStarter s;
            s.id = id;
            s.teamName = QStringLiteral("Team %1").arg(id);
            for (const auto &[turnier, nummer] : meldungen) {
                EsvMeldung m;
                m.turnierId = turnier;
                m.meldung = true;
                m.startNr = nummer;
                s.meldungen << m;
            }
            daten.startliste.starter << s;
        };
        const auto nummern = [](const Turnier &t) {
            QList<int> l;
            for (const Meldung &m : t.meldungen)
                l << m.startnummer;
            return l;
        };
        const QString vergeben = QStringLiteral("schon vergeben"), jeTurnier = QStringLiteral("jedes Turnier für sich");

        // Ohne Überschneidung bleibt es bei einheitlichen Nummern. Das erste Team hat keine Nummer der ESV
        // und nimmt dem zweiten die 1 nicht weg.
        team(11, {{1, 0}});
        team(12, {{1, 1}});
        team(13, {{1, 2}});
        EsvImportbericht b;
        Veranstaltung v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.startnummernModus, StartnummernModus::Einheitlich);
        QCOMPARE(nummern(v.turniere[0]), (QList<int>{3, 1, 2}));
        QVERIFY(!b.hinweise.join(QLatin1Char('\n')).contains(vergeben));

        // Dieselben Nummern im zweiten Turnier
        team(21, {{2, 2}});
        team(22, {{2, 1}});
        v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.startnummernModus, StartnummernModus::JeTurnier);
        QCOMPARE(nummern(v.turniere[0]), (QList<int>{3, 1, 2}));
        QCOMPARE(nummern(v.turniere[1]), (QList<int>{2, 1}));
        QCOMPARE(b.meldungen, 5);
        QVERIFY(!b.hinweise.join(QLatin1Char('\n')).contains(vergeben));
        QCOMPARE(b.hinweise.filter(jeTurnier).size(), 1);
        // Nur ein Turnier gewählt: keine Überschneidung
        QCOMPARE(veranstaltungAusEsv(daten, {1}).startnummernModus, StartnummernModus::Einheitlich);
        // Erneut laden lässt alles, wie es ist
        QVERIFY(!aktualisiereAusEsv(v, daten).hinweise.join(QLatin1Char('\n')).contains(vergeben));
        QCOMPARE(nummern(v.turniere[1]), (QList<int>{2, 1}));

        // Ein Starter mit zwei Nummern
        daten.startliste.starter.clear();
        team(31, {{1, 4}, {2, 5}});
        v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.startnummernModus, StartnummernModus::JeTurnier);
        QCOMPARE(nummern(v.turniere[0]), QList<int>{4});
        QCOMPARE(nummern(v.turniere[1]), QList<int>{5});

        // Doppelt in demselben Turnier: ein Fehler der ESV, der gemeldet wird
        daten.startliste.starter.clear();
        team(41, {{1, 1}});
        team(42, {{1, 1}});
        v = veranstaltungAusEsv(daten, {}, &b);
        QCOMPARE(v.startnummernModus, StartnummernModus::Einheitlich);
        QCOMPARE(nummern(v.turniere[0]), (QList<int>{1, 2}));
        QCOMPARE(b.hinweise.filter(vergeben).size(), 1);
    }

    // Startliste noch einmal in dieselbe Veranstaltung (Zertifizierungsanforderungen 1.2 bis 1.2.4, 1.2.10)
    void startlisteErneut()
    {
        Aufbau a;
        EsvVeranstaltungslader lader(a.client);
        QSignalSpy geladen(&lader, &EsvVeranstaltungslader::datenGeladen);
        lader.ladeDaten(EsvAttrappe::kVeranstaltung);
        QTRY_COMPARE(geladen.size(), 1);
        const auto daten = geladen.at(0).at(0).value<EsvVeranstaltungsdaten>();
        Veranstaltung v = veranstaltungAusEsv(daten);
        const int muster = v.starter[0].id, probe = v.starter[1].id;
        const int nummer = meldungVon(v.turniere[0], muster)->startnummer;

        // Hinweis am Vortag und an den Tagen selbst, solange der Stand nicht final ist
        QVERIFY(!esvMeldestandFehlt(v, QDate(2027, 3, 11)));
        QVERIFY(esvMeldestandFehlt(v, QDate(2027, 3, 12)));
        QVERIFY(esvMeldestandFehlt(v, QDate(2027, 3, 13)));
        QVERIFY(!esvMeldestandFehlt(v, QDate(2027, 3, 14)));

        // Unverändert: nichts kommt dazu, nichts geht weg
        EsvAbgleichbericht b = aktualisiereAusEsv(v, daten);
        QVERIFY2(b.fehler.isEmpty(), qPrintable(b.fehler));
        QCOMPARE(b.neu + b.abgemeldet + b.entfernt + b.gesperrt, 0);
        QCOMPARE(b.aktualisiert, 6);
        QCOMPARE(v.starter.size(), std::size_t(6));

        // Im Programm entschuldigt, dazu ein von Hand gemeldetes Paar und ein geänderter Name
        meldungVon(v.turniere[0], muster)->status = Meldestatus::Abgemeldet;
        Starter hand;
        hand.id = 500;
        hand.partner = {"Hanno", "Hand", "", ""};
        v.starter.push_back(hand);
        melde(v, v.turniere[0], 500);
        findeStarter(v, muster)->partner.nachname = "Falsch";
        findeStarter(v, muster)->partner.wdsfId = "10090099"; // nennt die ESV nicht: bleibt

        EsvVeranstaltungsdaten neu = daten;
        neu.startliste.status = 2;
        EsvStarter &m = neu.startliste.starter[0], &p = neu.startliste.starter[1], &n = neu.startliste.starter[2];
        m.startbuch[0].punkteIst = 97;
        for (EsvMeldung &x : m.meldungen)
            if (x.turnierId == EsvAttrappe::kTurnierLatein)
                x.startsperre = true; // früher gemeldet, jetzt gesperrt
        p.meldungen.removeIf([](const EsvMeldung &x) { return x.turnierId == EsvAttrappe::kTurnierStandard; });
        for (EsvMeldung &x : n.meldungen)
            x.startsperre = false; // Sperre abgelaufen
        b = aktualisiereAusEsv(v, neu);
        QCOMPARE(b.neu, 1);
        QCOMPARE(b.gesperrt, 1);
        QCOMPARE(b.entfernt, 1);
        QCOMPARE(v.esv.status, 2);
        QVERIFY(!esvMeldestandFehlt(v, QDate(2027, 3, 13)));
        QCOMPARE(findeStarter(v, muster)->partner.nachname, std::string("Muster"));
        QCOMPARE(findeStarter(v, muster)->startbuch[0].punkte, 97);
        QCOMPARE(findeStarter(v, muster)->partner.wdsfId, std::string("10090099"));
        QCOMPARE(meldungVon(v.turniere[0], muster)->status, Meldestatus::Abgemeldet); // Abmeldung hier geht vor
        QCOMPARE(meldungVon(v.turniere[0], muster)->startnummer, nummer);
        QVERIFY(!meldungVon(v.turniere[1], muster));
        QVERIFY(!meldungVon(v.turniere[0], probe));
        QVERIFY(meldungVon(v.turniere[0], 500));

        // Leere Liste: nichts wird gelöscht
        EsvVeranstaltungsdaten leer = neu;
        leer.startliste.starter.clear();
        QVERIFY(!aktualisiereAusEsv(v, leer).fehler.isEmpty());
        QVERIFY(meldungVon(v.turniere[0], muster));

        // Nach dem finalen Stand nur bis zum ersten begonnenen Turnier
        QVERIFY(esvAbgleichGrund(v).isEmpty());
        v.turniere[0].ablauf.zustand = Ablaufzustand::Laeuft;
        QVERIFY(!esvAbgleichGrund(v).isEmpty());
        v.esv.status = 1; // vorher noch erlaubt; das laufende Turnier bleibt, wie es ist
        const std::size_t feld = v.turniere[0].meldungen.size();
        EsvVeranstaltungsdaten ohne = neu;
        ohne.startliste.starter.removeFirst();
        QVERIFY(aktualisiereAusEsv(v, ohne).fehler.isEmpty());
        QCOMPARE(v.turniere[0].meldungen.size(), feld);

        // Nicht aus der ESV: keine Startliste (1.1)
        QVERIFY(!esvAbgleichGrund(Veranstaltung()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstEsvClient)
#include "tst_esvclient.moc"
