// Flugschreiber, Berichte und Wächter; der Wächter mit echten Prozessen (absturzprobe).
#include "diagnose/absturz.h"
#include "diagnose/bericht.h"
#include "diagnose/berichtsender.h"
#include "diagnose/flugschreiber.h"
#include "diagnose/verbindungsbefund.h"
#include "diagnose/versiegelung.h"
#include "diagnose/waechter.h"
#include "diagnose/zip.h"

#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace tz;

namespace {
QByteArray lies(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QByteArray inhaltVon(const Dateiliste &l, const QString &ende)
{
    for (const auto &[n, i] : l)
        if (n.endsWith(ende))
            return i;
    return {};
}

// Antwortet auf jede Anfrage gleich und merkt sich den Rumpf.
class Empfaenger : public QTcpServer {
public:
    QByteArray antwort = "HTTP/1.1 200 OK\r\nContent-Length: 14\r\n\r\n{\"tzbericht\":1";
    QList<QByteArray> ruempfe;
    Empfaenger()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            auto *b = new QByteArray;
            connect(s, &QObject::destroyed, this, [b] { delete b; });
            connect(s, &QTcpSocket::readyRead, this, [this, s, b] {
                *b += s->readAll();
                const qsizetype k = b->indexOf("\r\n\r\n");
                static const QRegularExpression laenge(QStringLiteral("content-length: (\\d+)"), QRegularExpression::CaseInsensitiveOption);
                const int n = laenge.match(QString::fromLatin1(b->left(k))).captured(1).toInt();
                if (k < 0 || b->size() < k + 4 + n)
                    return;
                ruempfe << b->mid(k + 4, n);
                b->clear();
                s->write(antwort);
            });
        });
    }
    QByteArray url() const { return "http://127.0.0.1:" + QByteArray::number(serverPort()) + "/"; }
};
} // namespace

class TstDiagnose : public QObject {
    Q_OBJECT
private:
    Schluesselpaar m_paar = neuesSchluesselpaar();
    std::unique_ptr<QTemporaryDir> m_ordner;
    QString basis() const { return m_ordner->path(); }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("TanzturnierTest"));
        QSettings().clear();
    }
    void init()
    {
        m_ordner = std::make_unique<QTemporaryDir>();
        setzeBerichtSchluessel(m_paar.oeffentlich);
        qunsetenv("TANZTURNIER_KEIN_NETZ");
        Flugschreiber::setzeKanalgrenze(3 * 1024 * 1024);
    }
    void cleanup() { Flugschreiber::beende(); }

    void geheimesKommtNichtInsProtokoll()
    {
        QCOMPARE(ohneGeheimes(QStringLiteral("Anmeldung PIN 4711 falsch")), QStringLiteral("Anmeldung PIN *** falsch"));
        QCOMPARE(ohneGeheimes(QStringLiteral("Kopplungscode: ABCD-12, weiter")), QStringLiteral("Kopplungscode: ***, weiter"));
        QCOMPARE(ohneGeheimes(QStringLiteral("{\"pin\":\"1234\",\"nr\":7}")), QStringLiteral("{\"pin\":\"1234\",\"nr\":7}").replace(QStringLiteral("\"1234\""), QStringLiteral("***")));
        QCOMPARE(ohneGeheimes(QStringLiteral("Authorization: Bearer abc123def")), QStringLiteral("Authorization: Bearer ***"));
        QCOMPARE(ohneGeheimes(QStringLiteral("sftp://ich:geheim@host/pfad")), QStringLiteral("sftp://***@host/pfad"));
        QCOMPARE(ohneGeheimes(QStringLiteral("http://10.0.0.2/digi#t=AbC123")), QStringLiteral("http://10.0.0.2/digi#t=***"));
        QCOMPARE(ohneGeheimes(QStringLiteral("PINs freigegeben für Turnier 3")), QStringLiteral("PINs freigegeben für Turnier 3"));
        QCOMPARE(ohneGeheimes(QStringLiteral("Port 8090 belegt")), QStringLiteral("Port 8090 belegt"));
        QCOMPARE(ohneGeheimes(QDir::homePath() + QStringLiteral("/Turnier")), QStringLiteral("~/Turnier"));
    }

    void flugschreiberSchreibtUndZaehlt()
    {
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        QTest::ignoreMessage(QtWarningMsg, "Drucker weg");
        qWarning("Drucker weg");
        for (int i = 0; i < 5; ++i)
            Flugschreiber::vermerke(QStringLiteral("gleich"));
        Flugschreiber::vermerke(QStringLiteral("anders\nzweite Zeile"));
        Flugschreiber::vermerke(QStringLiteral("netz"), QStringLiteral("verbunden"));
        const QString lauf = Flugschreiber::lauf();
        Flugschreiber::beende();
        const QByteArray p = lies(lauf + QStringLiteral("/programm.log"));
        QVERIFY(p.contains("WARNUNG: Drucker weg"));
        QCOMPARE(p.count("  gleich\n"), 1);
        QVERIFY(p.contains("noch 4-mal"));
        QVERIFY(p.contains("anders ⏎ zweite Zeile\n"));
        QVERIFY(lies(lauf + QStringLiteral("/netz.log")).contains("verbunden"));
        Flugschreiber::vermerke(QStringLiteral("zu spät"));
        QCOMPARE(lies(lauf + QStringLiteral("/programm.log")), p);
        // Geordnet beendet: nichts zu melden.
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        QVERIFY(Flugschreiber::abbrueche().isEmpty());
    }

    void flugschreiberBleibtKlein()
    {
        Flugschreiber::setzeKanalgrenze(2000);
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        for (int i = 0; i < 500; ++i)
            Flugschreiber::vermerke(QStringLiteral("Zeile %1").arg(i));
        const QDir d(Flugschreiber::lauf());
        qint64 summe = 0;
        const auto logs = d.entryInfoList({QStringLiteral("programm*.log")});
        for (const QFileInfo &i : logs)
            summe += i.size();
        QCOMPARE(logs.size(), 3);
        QVERIFY2(summe < 7000, qPrintable(QString::number(summe)));
        QVERIFY(lies(d.filePath(QStringLiteral("programm.log"))).contains("Zeile 499"));
    }

    void abbruchWirdEinmalGemeldet()
    {
        QDir().mkpath(basis() + QStringLiteral("/laeufe/20260101-100000-000-1"));
        QFile f(basis() + QStringLiteral("/laeufe/20260101-100000-000-1/gemeldet.txt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("KMT-427");
        f.close();
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        const auto a = Flugschreiber::abbrueche();
        QCOMPARE(a.size(), 1);
        QCOMPARE(a.constFirst().nummer, QStringLiteral("KMT-427"));
        Flugschreiber::beende();
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        QVERIFY(Flugschreiber::abbrueche().isEmpty());
    }

    void alteLaeufeVerschwinden()
    {
        for (int i = 10; i < 40; ++i)
            QDir().mkpath(basis() + QStringLiteral("/laeufe/202601%1-100000-000-1").arg(i));
        QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1.2")));
        QCOMPARE(Flugschreiber::laeufe(basis()).size(), 15);
        QCOMPARE(Flugschreiber::laeufe(basis()).constFirst(), Flugschreiber::lauf());
    }

    void zip()
    {
        const Dateiliste l{{QStringLiteral("a/Übersicht.txt"), QByteArray(100000, 'x')}, {QStringLiteral("leer"), {}}, {QStringLiteral("b"), "kurz"}};
        QCOMPARE(entpackeZip(packeZip(l)), l);
        QByteArray kaputt = packeZip(l);
        kaputt[60] = char(kaputt[60] ^ 1);
        QVERIFY(entpackeZip(kaputt).isEmpty());
        QVERIFY(entpackeZip(packeZip(l), 1000).isEmpty());
        // Auch andere Programme müssen es öffnen können.
        if (const QString unzip = QStandardPaths::findExecutable(QStringLiteral("unzip")); !unzip.isEmpty()) {
            QFile f(basis() + QStringLiteral("/a.zip"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(packeZip(l));
            f.close();
            QProcess p;
            p.start(unzip, {QStringLiteral("-t"), f.fileName()});
            QVERIFY(p.waitForFinished());
            QVERIFY2(p.exitCode() == 0, p.readAll());
        }
    }

    void siegel()
    {
        const QJsonObject kopf{{QStringLiteral("nummer"), QStringLiteral("KMT-427")}};
        const QByteArray d = versiegele(kopf, "Paar Muster", m_paar.oeffentlich);
        QVERIFY(!d.isEmpty());
        QVERIFY(!d.contains("Muster"));
        QCOMPARE(siegelkopf(d), kopf);
        QCOMPARE(oeffentlicherSchluessel(m_paar.privat), m_paar.oeffentlich);
        const auto g = entsiegele(d, m_paar.privat);
        QVERIFY(g);
        QCOMPARE(g->inhalt, QByteArray("Paar Muster"));
        QVERIFY(!entsiegele(d, neuesSchluesselpaar().privat));
        for (const qsizetype i : {qsizetype(15), d.indexOf('\n', 12) + 5, d.size() - 20, d.size() - 1}) {
            QByteArray k = d;
            k[i] = char(k[i] ^ 1);
            QVERIFY2(!entsiegele(k, m_paar.privat), qPrintable(QString::number(i)));
        }
        QVERIFY(!entsiegele("TZBERICHT1\n{}\nkurz", m_paar.privat));
        QVERIFY(versiegele(kopf, "x", "falsch").isEmpty());
    }

    void nummern()
    {
        static const QRegularExpression form(QStringLiteral("^[A-HK-NPR-UW-Z]{3}-\\d{3}$"));
        for (int i = 0; i < 200; ++i)
            QVERIFY(form.match(neueBerichtsnummer()).hasMatch());
        QCOMPARE(berichtsnummerAus(QStringLiteral(" kmt 427 ")), QStringLiteral("KMT-427"));
        QCOMPARE(berichtsnummerAus(QStringLiteral("KMT427")), QStringLiteral("KMT-427"));
        QVERIFY(berichtsnummerAus(QStringLiteral("KM-42")).isEmpty());
    }

    void ohneSchluesselGehtNichtsHinaus()
    {
        setzeBerichtSchluessel({});
        Bericht b;
        b.art = QStringLiteral("absturz");
        QVERIFY(verschlossen(b).isEmpty());
        QVERIFY(!legeInAusgang(b, basis()));
        QVERIFY(!automatischErlaubt(basis()));
        QVERIFY(ausgang(basis()).isEmpty());
    }

    void hoechstensZehnAmTagUndAbschaltbar()
    {
        const QString lauf = basis() + QStringLiteral("/laeufe/20260101-000000-000-1");
        QVERIFY(QDir().mkpath(lauf));
        QVERIFY(automatischErlaubt(basis()));
        for (int i = 0; i < 10; ++i) {
            QFile f(lauf + QStringLiteral("/automatisch-KMT-%1.txt").arg(i));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QVERIFY(!automatischErlaubt(basis()));
        for (const char *art : {"haenger", "problem"}) {
            Bericht b;
            b.art = QString::fromLatin1(art);
            QVERIFY(legeInAusgang(b, basis()));
        }
        verwirfAutomatische(basis());
        QCOMPARE(ausgang(basis()).size(), 1);
        QVERIFY(ausgang(basis()).constFirst().contains(QStringLiteral("problem")));
    }

    void sendenUndWiederholen()
    {
        Empfaenger e;
        qputenv("TANZTURNIER_BERICHT_URL", e.url());
        Bericht b;
        b.art = QStringLiteral("problem");
        b.nimm(QStringLiteral("text.txt"), "Hallo");
        QVERIFY(legeInAusgang(b, basis()));
        QCOMPARE(ausgang(basis()).size(), 1);
        Berichtsender s(basis());
        s.setzeAbstaende({50});
        QSignalSpy weg(&s, &Berichtsender::gesendet), spaeter(&s, &Berichtsender::verschoben);
        // Anmeldeseite eines Hotel-WLANs: 200, aber nicht unser Server.
        const QByteArray gut = std::exchange(e.antwort, "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nLogin");
        s.sende();
        QVERIFY(spaeter.wait());
        QCOMPARE(ausgang(basis()).size(), 1);
        e.antwort = gut;
        QVERIFY(weg.count() || weg.wait());
        QCOMPARE(weg.constFirst().constFirst().toString(), b.nummer);
        QVERIFY(ausgang(basis()).isEmpty());
        const auto g = entsiegele(e.ruempfe.constLast(), m_paar.privat);
        QVERIFY(g);
        QCOMPARE(inhaltVon(entpackeZip(g->inhalt), QStringLiteral("text.txt")), QByteArray("Hallo"));
    }

    void keinNetzHeisstKeinNetz()
    {
        Empfaenger e;
        qputenv("TANZTURNIER_BERICHT_URL", e.url());
        qputenv("TANZTURNIER_KEIN_NETZ", "1");
        QVERIFY(legeInAusgang(Bericht(), basis()));
        Berichtsender s(basis());
        s.sende();
        QTest::qWait(200);
        QVERIFY(e.ruempfe.isEmpty());
        qunsetenv("TANZTURNIER_KEIN_NETZ");
        qputenv("TANZTURNIER_BERICHT_URL", "http://example.org/");
        QVERIFY(!Berichtsender::adresse().isValid());
    }

    // Anlass WZA-570: In einer überlasteten virtuellen Maschine blieb das Lebenszeichen 20 Takte
    // aus, und der Wächter brauchte 15,6 s für ein kleines Abbild. Das ist kein Programmfehler.
    void ueberlastung_data()
    {
        QTest::addColumn<int>("takte");
        QTest::addColumn<qint64>("ms");
        QTest::addColumn<bool>("ueberlastet");
        QTest::newRow("WZA-570") << 20 << qint64(35'641) << true;
        QTest::newRow("echter Hänger") << 20 << qint64(20'400) << false;
        QTest::newRow("echter Hänger, Abbild braucht 3 s") << 20 << qint64(23'400) << false;
        QTest::newRow("langer Hänger") << 120 << qint64(124'000) << false;
        QTest::newRow("knapp darunter") << 20 << qint64(29'999) << false;
        QTest::newRow("Schwelle") << 20 << qint64(30'000) << true;
        QTest::newRow("Takte vor der Uhr") << 20 << qint64(19'500) << false;
    }
    void ueberlastung()
    {
        QFETCH(int, takte);
        QFETCH(qint64, ms);
        QTEST(rechnerUeberlastet(takte, ms), "ueberlastet");
    }

    void waechter_data()
    {
        QTest::addColumn<QString>("bericht"); // leer: es darf keiner entstehen
        QTest::addColumn<QByteArray>("stapel");
        QTest::newRow("geordnet") << QString() << QByteArray();
        QTest::newRow("absturz") << QStringLiteral("absturz") << QByteArray(kAbsturzText);
        QTest::newRow("abort") << QStringLiteral("absturz") << QByteArray(kAbsturzText);
        QTest::newRow("startabbruch") << QStringLiteral("absturz") << QByteArray(kAbsturzText);
        QTest::newRow("weg") << QStringLiteral("beendet") << QByteArray();
#ifdef Q_OS_WIN
        QTest::newRow("sofort") << QStringLiteral("beendet") << QByteArray();
        QTest::newRow("haenger") << QStringLiteral("haenger") << QByteArray(kHaengerDump);
#else
        QTest::newRow("speicher") << QStringLiteral("absturz") << QByteArray(kAbsturzText);
        QTest::newRow("term") << QString() << QByteArray();
        QTest::newRow("angehalten") << QString() << QByteArray();
        QTest::newRow("ueberlast") << QString() << QByteArray();
        QTest::newRow("haenger") << QStringLiteral("haenger") << QByteArray(kHaengerText);
#endif
    }
    void waechter()
    {
        QFETCH(QString, bericht);
        QFETCH(QByteArray, stapel);
        Empfaenger e;
        QProcess p;
        QProcessEnvironment u = QProcessEnvironment::systemEnvironment();
        u.insert(QStringLiteral("TANZTURNIER_DIAGNOSE"), basis());
        u.insert(QStringLiteral("TANZTURNIER_BERICHT_URL"), QString::fromLatin1(e.url()));
        u.insert(QStringLiteral("TANZTURNIER_HAENGER_S"), QStringLiteral("3"));
        // Sonst fest abgeschaltet: Laufen viele Tests zugleich, ist der Rechner wirklich überlastet.
        const bool ueberlast = qstrcmp(QTest::currentDataTag(), "ueberlast") == 0;
        u.insert(QStringLiteral("TANZTURNIER_UEBERLAST_S"), ueberlast ? QStringLiteral("3") : QStringLiteral("1000"));
        u.insert(QStringLiteral("TZ_PROBE_SCHLUESSEL"), QString::fromLatin1(m_paar.oeffentlich.toHex()));
        p.setProcessEnvironment(u);
        p.start(QStringLiteral(TZ_ABSTURZPROBE), {QString::fromLatin1(QTest::currentDataTag())});
        QVERIFY(p.waitForStarted());
        if (bericht.isEmpty()) {
            QTRY_COMPARE_WITH_TIMEOUT(p.state(), QProcess::NotRunning, ueberlast ? 40000 : 15000);
            QTest::qWait(1500);
            QVERIFY(e.ruempfe.isEmpty());
            QVERIFY(ausgang(basis()).isEmpty());
            const QString lauf = Flugschreiber::laeufe(basis()).constFirst();
            if (qstrcmp(QTest::currentDataTag(), "angehalten") == 0) {
                const QByteArray w = lies(lauf + QStringLiteral("/waechter.log"));
                QVERIFY2(w.contains("ganz still") && !w.contains("kein Lebenszeichen"), w);
            }
            if (ueberlast) {
                const QByteArray w = lies(lauf + QStringLiteral("/waechter.log"));
                QVERIFY2(w.contains("kein Lebenszeichen") && w.contains("Rechner überlastet"), w);
            }
            if (qstrcmp(QTest::currentDataTag(), "term") != 0)
                QVERIFY(!QFile::exists(lauf + QStringLiteral("/puls.dat")));
            QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1")));
            QVERIFY(Flugschreiber::abbrueche().isEmpty());
            return;
        }
        QTRY_VERIFY_WITH_TIMEOUT(!e.ruempfe.isEmpty(), 40000);
        QTRY_COMPARE_WITH_TIMEOUT(p.state(), QProcess::NotRunning, 15000);
        const auto g = entsiegele(e.ruempfe.constFirst(), m_paar.privat);
        QVERIFY(g);
        QCOMPARE(g->kopf[QStringLiteral("art")].toString(), bericht);
        const Dateiliste l = entpackeZip(g->inhalt);
        QVERIFY(inhaltVon(l, QStringLiteral("programm.log")).contains("Probe: " + QByteArray(QTest::currentDataTag())));
        if (!stapel.isEmpty())
            QVERIFY2(inhaltVon(l, QString::fromLatin1(stapel)).size() > 100, inhaltVon(l, QStringLiteral("waechter.log")));
#ifdef Q_OS_WIN
        if (bericht == QLatin1String("absturz"))
            QVERIFY2(inhaltVon(l, QString::fromLatin1(kAbsturzDump)).startsWith("MDMP"), inhaltVon(l, QStringLiteral("waechter.log")));
        const QByteArray text = inhaltVon(l, QStringLiteral("beschreibung.txt"));
        if (bericht == QLatin1String("beendet"))
            QVERIFY2(text.contains(qstrcmp(QTest::currentDataTag(), "weg") == 0 ? "Endcode 0x00000001" : "Endcode 0xC0000409"), text);
#endif
        QTRY_VERIFY(ausgang(basis()).isEmpty());
        if (bericht != QLatin1String("haenger")) {
            const QString gemeldet = Flugschreiber::laeufe(basis()).constFirst() + QStringLiteral("/gemeldet.txt");
            QTRY_VERIFY(!lies(gemeldet).isEmpty());
            QVERIFY(Flugschreiber::starte(basis(), QStringLiteral("1")));
            const auto a = Flugschreiber::abbrueche();
            QCOMPARE(a.size(), 1);
            QCOMPARE(a.constFirst().nummer, g->kopf[QStringLiteral("nummer")].toString());
        }
    }

    void windowsEintragOhnePfade()
    {
        const auto xml = [](const QString &pid, bool benannt) {
            const QStringList w{QStringLiteral("tanzturnier.exe"), QStringLiteral("26.1229.1430"), QStringLiteral("6952a1b2"),
                                QStringLiteral("CoreMessagingXP.dll"), QStringLiteral("10.0.27108.1025"), QStringLiteral("5e3f7c11"),
                                QStringLiteral("c000027b"), QStringLiteral("0000000000093b1c"), pid, QStringLiteral("0x1dc78cc1a2b3c4d"),
                                QStringLiteral("C:\\Users\\Erika Muster\\tanzturnier.exe")};
            QString x = QStringLiteral("<Event xmlns='http://schemas.microsoft.com/win/2004/08/events/event'><System><EventID>1000</EventID></System><EventData>");
            for (const QString &t : w)
                x += (benannt ? QStringLiteral("<Data Name='x'>%1</Data>") : QStringLiteral("<Data>%1</Data>")).arg(t);
            return x + QStringLiteral("</EventData></Event>");
        };
        const QString programm = QStringLiteral("Tanzturnier.exe");
        for (const QString &x : {xml(QStringLiteral("0x138e4"), true), xml(QStringLiteral("138e4"), false)}) {
            const QString t = windowsEintrag(x, programm, 80100);
            QVERIFY2(t.contains(QStringLiteral("ModuleName: CoreMessagingXP.dll\n")), qPrintable(t));
            QVERIFY(t.contains(QStringLiteral("ExceptionCode: c000027b\n")) && t.contains(QStringLiteral("FaultingOffset: 0000000000093b1c\n")));
            QVERIFY(!t.contains(QStringLiteral("Erika")));
            QVERIFY(windowsEintrag(x, programm, 80101).isEmpty());
            QVERIFY(windowsEintrag(x, QStringLiteral("anderes.exe"), 80100).isEmpty());
        }
        QVERIFY(windowsEintrag(QStringLiteral("<Event><EventData><Data>tanzturnier.exe"), programm, 80100).isEmpty());
    }

    void befunde()
    {
        const auto arten = [](const QList<Befund> &b, Befund::Art a) {
            QStringList t;
            for (const Befund &x : b)
                if (x.art == a)
                    t << x.text;
            return t.join(QLatin1Char('|'));
        };
        using A = Befund::Art;
        Verbindungslage l;
        QCOMPARE(Verbindungsbefund::werteAus(l).size(), 1);
        l.adressen = {QStringLiteral("192.168.1.10")};
        l.port = 8090;
        l.selbstErreichbar = l.appZugang = true;
        l.digis = {{QStringLiteral("Tablet 1"), true, 0, 80, 90}, {QStringLiteral("Tablet 2"), true, 0, 20, 90}, {QStringLiteral("Tablet 3"), false, 240, 80, 5}};
        QList<Befund> b = Verbindungsbefund::werteAus(l);
        QCOMPARE(arten(b, A::Fehler), QStringLiteral("Nicht erreichbar: Tablet 3 (seit 4 Minuten). Die anderen sind verbunden."));
        QVERIFY(arten(b, A::Hinweis).contains(QStringLiteral("Tablet 2 (20 %)")));
        QVERIFY(arten(b, A::Hinweis).contains(QStringLiteral("Akku fast leer: Tablet 3 (5 %)")));
        for (Digilage &d : l.digis)
            d.verbunden = false;
        b = Verbindungsbefund::werteAus(l);
        QVERIFY(arten(b, A::Fehler).startsWith(QStringLiteral("Kein Digi ist erreichbar")));
        l.digis.clear();
        b = Verbindungsbefund::werteAus(l);
        QCOMPARE(arten(b, A::Fehler), QString());
        QCOMPARE(arten(b, A::Hinweis), QStringLiteral("Bisher hat sich kein Digi gemeldet."));
        // VA-3: Bei beschädigter Netzkennung half der Rat „neu starten“ nie.
        l.appZugang = false;
        QVERIFY(Verbindungsbefund::alsText(Verbindungsbefund::werteAus(l)).contains(QStringLiteral("    → Das Programm neu starten.")));
        l.kennungBeschaedigt = true;
        l.kennungOrdner = QStringLiteral("/daten/tz");
        b = Verbindungsbefund::werteAus(l);
        QVERIFY(arten(b, A::Fehler).contains(QStringLiteral("Netzkennung dieses Rechners ist beschädigt")));
        const QString rat = Verbindungsbefund::alsText(b);
        QVERIFY(rat.contains(QStringLiteral("/daten/tz")) && rat.contains(QStringLiteral("netz-schluessel.pem")) && rat.contains(QStringLiteral("netz-zertifikat.pem")));
        QVERIFY(!rat.contains(QStringLiteral("Das Programm neu starten")));
        const QString ohne = Verbindungsbefund::alsText(Verbindungsbefund::werteAus(Verbindungsbefund::ohneNamen(l)));
        QVERIFY(ohne.contains(QStringLiteral("netz-schluessel.pem")) && !ohne.contains(QStringLiteral("/daten/tz")));
        l.appZugang = true;
        l.kennungBeschaedigt = false;
        l.selbstErreichbar = false;
        QVERIFY(arten(Verbindungsbefund::werteAus(l), A::Fehler).contains(QStringLiteral("nicht erreichbar")));
        l.arbeitsplatz = true;
        l.hauptrechner = QStringLiteral("Büro");
        QVERIFY(arten(Verbindungsbefund::werteAus(l), A::Fehler).contains(QStringLiteral("Keine Verbindung zu Büro.")));
    }
};

QTEST_GUILESS_MAIN(TstDiagnose)
#include "tst_diagnose.moc"
