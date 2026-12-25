// Updates: Unterschrift, Versionsvergleich, Herunterladen gegen einen kleinen
// Server auf diesem Rechner, unter macOS auch der Tausch des Programms.
#include "update/update.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <openssl/evp.h>

using namespace tz;
using Art = Updateauskunft::Art;

class TstUpdate : public QObject {
    Q_OBJECT

    const QByteArray m_privat = QByteArray(32, 'k');
    QByteArray m_offen;
    const QUrl m_quelle{QStringLiteral("https://beispiel.test/mac/aktuell.json")};

    QByteArray huelle(const QByteArray &daten) const { return unterschreibeVerzeichnis(daten, m_privat); }
    static QByteArray verzeichnis(const QJsonObject &abweichend = {})
    {
        QJsonObject e{{"programm", "tanzturnier"}, {"system", "mac"}, {"version", "26.1226.900"}, {"datei", "a.dmg"}, {"groesse", 5},
                      {"sha256", QString(64, 'a')}, {"hinweise", "Neu: Ä"}};
        for (auto i = abweichend.begin(); i != abweichend.end(); ++i)
            e.insert(i.key(), i.value());
        return QJsonDocument(e).toJson();
    }
    Updateauskunft lies(const QByteArray &h, const QString &installiert = "26.1225.1827", const QString &system = "mac") const
    {
        return Updatedienst::lies(h, m_quelle, system, installiert, m_offen);
    }

private slots:
    void initTestCase()
    {
        EVP_PKEY *pk = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr,
                                                    reinterpret_cast<const unsigned char *>(m_privat.constData()), 32);
        m_offen.resize(32);
        size_t n = 32;
        QVERIFY(EVP_PKEY_get_raw_public_key(pk, reinterpret_cast<unsigned char *>(m_offen.data()), &n) == 1);
        EVP_PKEY_free(pk);
        QVERIFY(unterschreibeVerzeichnis("x", "zu kurz").isEmpty());
        qRegisterMetaType<Updateauskunft>();
    }

    void versionen()
    {
        QVERIFY(neuereVersion("26.1225.1827", "26.105.930"));
        QVERIFY(neuereVersion("27.0101.0005", "26.1231.2359"));
        QVERIFY(!neuereVersion("26.1225.0402", "26.1225.402"));
        QVERIFY(!neuereVersion("26.1225.1826", "26.1225.1827"));
        QVERIFY(!neuereVersion("26.1225.1828x", "26.1225.1827"));
        QVERIFY(!neuereVersion("", "26.1225.1827"));
        QVERIFY(!neuereVersion("26.1", ""));
    }

    void angebot()
    {
        const Updateauskunft r = lies(huelle(verzeichnis()));
        QCOMPARE(r.art, Art::Neu);
        QCOMPARE(r.angebot.url, QUrl("https://beispiel.test/mac/a.dmg"));
        QCOMPARE(r.angebot.groesse, 5);
        QCOMPARE(r.angebot.hinweise, QString("Neu: Ä"));
        QCOMPARE(lies(huelle(verzeichnis()), "26.1226.0900").art, Art::Aktuell);
        QCOMPARE(lies(huelle(verzeichnis()), "26.1226.900", "windows-x64").art, Art::Fehler); // Verzeichnis eines anderen Systems
    }

    void faelschungen()
    {
        const QByteArray echt = huelle(verzeichnis());
        QJsonObject o = QJsonDocument::fromJson(echt).object();
        o["daten"] = QString::fromLatin1(verzeichnis({{"version", "99.1.1"}}).toBase64());
        QCOMPARE(lies(QJsonDocument(o).toJson()).art, Art::Fehler); // Unterschrift passt nicht
        o.remove("signatur");
        QCOMPARE(lies(QJsonDocument(o).toJson()).art, Art::Fehler);
        QCOMPARE(lies("<html>404</html>").art, Art::Fehler);
        // Fremder Schlüssel: gegen den eingebauten geprüft.
        QCOMPARE(Updatedienst::lies(echt, m_quelle, "mac", "26.1.1").art, Art::Fehler);
        // Gültig unterschrieben, aber mit unzulässigen Angaben.
        for (const char *datei : {"https://boese.test/a.dmg", "//boese.test/a.dmg", "../a.dmg", "/a.dmg", "x/a.dmg", ".a", ""})
            QCOMPARE(lies(huelle(verzeichnis({{"datei", datei}}))).art, Art::Fehler);
        QCOMPARE(lies(huelle(verzeichnis({{"sha256", "abc"}}))).art, Art::Fehler);
        QCOMPARE(lies(huelle(verzeichnis({{"groesse", 0}}))).art, Art::Fehler);
        QCOMPARE(lies(huelle(verzeichnis({{"groesse", 9e15}}))).art, Art::Fehler);
    }

    void tempo()
    {
        Ladetempo t;
        QCOMPARE(t.bytesJeSekunde(), -1);
        QCOMPARE(t.restSekunden(100), -1);
        t.melde(0, 0);
        t.melde(500, 1000);
        QCOMPARE(t.bytesJeSekunde(), -1); // zu kurz für eine Aussage
        t.melde(1000, 2000);
        QCOMPARE(t.bytesJeSekunde(), 2000);
        QCOMPARE(t.restSekunden(2000), 0);
        QCOMPARE(t.restSekunden(5000), 2); // 1,5 s aufgerundet
        for (int ms = 1500; ms <= 12000; ms += 500)
            t.melde(ms, 2000 + (ms - 1000) * 10); // schneller: Der Anfang zählt nicht mehr
        QCOMPARE(t.bytesJeSekunde(), 10000);
        for (int ms = 12500; ms <= 14500; ms += 500)
            t.melde(ms, 112000);
        QCOMPARE(t.bytesJeSekunde(), 5000); // stockt
        for (int ms = 15000; ms <= 17000; ms += 500)
            t.melde(ms, 112000);
        QCOMPARE(t.bytesJeSekunde(), 0);
        QCOMPARE(t.restSekunden(200000), -1);
    }

    void herunterladen_data()
    {
        QTest::addColumn<QByteArray>("kopf");
        QTest::addColumn<QByteArray>("rumpf");
        QTest::addColumn<bool>("gut");
        const QByteArray ok = "HTTP/1.1 200 OK\r\nConnection: close\r\n";
        QTest::newRow("gut") << ok + "Content-Length: 5\r\n\r\n" << QByteArray("hallo") << true;
        QTest::newRow("andere Bytes") << ok + "Content-Length: 5\r\n\r\n" << QByteArray("hallO") << false;
        QTest::newRow("zu lang") << ok + "Content-Length: 9\r\n\r\n" << QByteArray("hallohall") << false;
        QTest::newRow("abgebrochen") << ok + "Content-Length: 5\r\n\r\n" << QByteArray("hal") << false;
        QTest::newRow("404") << QByteArray("HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 5\r\n\r\n") << QByteArray("hallo") << false;
    }
    void herunterladen()
    {
        QFETCH(QByteArray, kopf);
        QFETCH(QByteArray, rumpf);
        QFETCH(bool, gut);
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [=] {
                s->readAll();
                s->write(kopf + rumpf);
                s->disconnectFromHost();
            });
        });
        Updatedienst d;
        QSignalSpy geladen(&d, &Updatedienst::geladen), fehler(&d, &Updatedienst::fehlgeschlagen);
        d.lade({"1.2", QUrl(QStringLiteral("http://127.0.0.1:%1/x/a.dmg").arg(server.serverPort())), 5,
                QCryptographicHash::hash("hallo", QCryptographicHash::Sha256), {}});
        QTRY_VERIFY(geladen.count() + fehler.count() > 0);
        QCOMPARE(geladen.count(), gut ? 1 : 0);
        QCOMPARE(fehler.count(), gut ? 0 : 1);
        if (gut) {
            const QString pfad = geladen[0][0].toString();
            QFile f(pfad);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), QByteArray("hallo"));
            f.close();
            d.brichAb(); // nicht installiert: aufgeräumt
            QVERIFY(!QFile::exists(pfad));
        }
    }

    void nichtErreichbar()
    {
        QCOMPARE(Updatedienst::verzeichnisUrl("windows-x64"), QUrl("https://download.tanzturnier.app/windows-x64/aktuell.json"));
        qputenv("TANZTURNIER_UPDATE_URL", "http://127.0.0.1:1");
        Updatedienst d;
        QSignalSpy s(&d, &Updatedienst::geprueft);
        d.pruefe();
        QTRY_COMPARE(s.count(), 1);
        QCOMPARE(s[0][0].value<Updateauskunft>().art, Art::Fehler);
        qputenv("TANZTURNIER_UPDATE_URL", "http://beispiel.test/x/"); // unverschlüsselt, fremder Rechner
        d.pruefe();
        QCOMPARE(s.count(), 2);
        QCOMPARE(s[1][0].value<Updateauskunft>().art, Art::Fehler);
        qunsetenv("TANZTURNIER_UPDATE_URL");
    }

#ifdef Q_OS_MACOS
    // Der echte Weg: DMG entpacken, warten bis der alte Prozess endet, tauschen. Pfade mit Leer- und Sonderzeichen.
    void tausch()
    {
        QTemporaryDir t;
        const QString quelle = t.filePath("quelle/Tanzturnier.app"), ziel = t.filePath("Prog ramme ä'$x/Mein Tanz.app");
        const auto baueApp = [](const QString &app, const QByteArray &inhalt) {
            QDir().mkpath(app + "/Contents/MacOS");
            QFile f(app + "/Contents/MacOS/tanzturnier");
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("#!/bin/sh\n# " + inhalt + "\n");
            f.setPermissions(QFile::Permissions(0x7755));
            QFile p(app + "/Contents/Info.plist");
            QVERIFY(p.open(QIODevice::WriteOnly));
            p.write("<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>CFBundleExecutable</key><string>tanzturnier</string>"
                    "<key>CFBundleIdentifier</key><string>test.tanzturnier</string></dict></plist>");
        };
        baueApp(quelle, "neu");
        baueApp(ziel, "alt");
        QCOMPARE(QProcess::execute("codesign", {"--force", "--sign", "-", quelle}), 0);
        const QString ordner = t.filePath("tanzturnier-update-test");
        QVERIFY(QDir().mkpath(ordner));
        const QString dmg = ordner + "/a.dmg";
        QCOMPARE(QProcess::execute("hdiutil", {"create", "-quiet", "-volname", "tst", "-srcfolder", quelle, "-format", "UDZO", dmg}), 0);
        const auto inhalt = [&] {
            QFile f(ziel + "/Contents/MacOS/tanzturnier");
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };

        QString grund;
        QVERIFY2(Updateinstallation::moeglich(ziel, &grund), qPrintable(grund));
        QVERIFY(!Updateinstallation::moeglich("/Volumes/Tanzturnier/Tanzturnier.app", &grund) && !grund.isEmpty());
        QVERIFY(!Updateinstallation::moeglich("/usr/bin", nullptr));

        { // kaputtes Paket: alles bleibt, keine Reste
            QFile k(t.filePath("kaputt.dmg"));
            QVERIFY(k.open(QIODevice::WriteOnly) && k.write("kein Abbild") > 0);
            k.close();
            Updateinstallation i;
            QSignalSpy f(&i, &Updateinstallation::fehlgeschlagen);
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Update vorbereiten"));
            i.bereiteVor(k.fileName(), ziel);
            QTRY_COMPARE_WITH_TIMEOUT(f.count(), 1, 20000);
            QVERIFY(inhalt().contains("alt"));
        }

        QProcess altesProgramm;
        altesProgramm.start("/bin/sleep", {"100"});
        QVERIFY(altesProgramm.waitForStarted());
        qputenv("TANZTURNIER_UPDATE_OHNE_START", "1");
        {
            Updateinstallation i;
            QSignalSpy b(&i, &Updateinstallation::bereit);
            i.bereiteVor(dmg, ziel);
            QTRY_COMPARE_WITH_TIMEOUT(b.count(), 1, 20000);
            QVERIFY(inhalt().contains("alt"));
            QString fehler;
            QVERIFY2(i.starteTausch(&fehler, altesProgramm.processId()), qPrintable(fehler));
        }
        QTest::qWait(600);
        QVERIFY2(inhalt().contains("alt"), "getauscht, obwohl das Programm noch läuft");
        altesProgramm.kill();
        altesProgramm.waitForFinished();
        QTRY_VERIFY_WITH_TIMEOUT(inhalt().contains("neu"), 10000);
        QTRY_VERIFY(!QDir(ordner).exists());
        QCOMPARE(QDir(QFileInfo(ziel).absolutePath()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
                 QStringList{"Mein Tanz.app"});
        qunsetenv("TANZTURNIER_UPDATE_OHNE_START");
    }
#endif
};

QTEST_GUILESS_MAIN(TstUpdate)
#include "tst_update.moc"
