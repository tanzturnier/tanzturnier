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

    // Wohin auf dem Mac installiert wird; geprüft auf jedem System, die CI testet nur unter Linux.
    void macZiel()
    {
#ifdef Q_OS_WIN
        QSKIP("nur Pfade von macOS");
#endif
        QTemporaryDir t;
        const QString programme = t.filePath("Programme"), ziel = programme + "/Tanzturnier.app";
        QVERIFY(QDir().mkpath(programme));
        const auto z = [&](const QString &ort, QString *g = nullptr) { return Updateinstallation::macZiel(ort, programme, g); };
        QString grund = "alt";
        QCOMPARE(z(programme + "/Mein Tanz.app", &grund), programme + "/Mein Tanz.app");
        QVERIFY(grund.isEmpty());
        QCOMPARE(z("/Volumes/Tanzturnier 26/Tanzturnier.app", &grund), ziel);
        QVERIFY(grund.isEmpty());
        QCOMPARE(z("/private/var/folders/ab/T/AppTranslocation/0-1/d/Tanzturnier.app"), ziel);
        QVERIFY(z("/usr/bin", &grund).isEmpty() && !grund.isEmpty());
        // „Programme“ gesperrt: Der Grund nennt Ordner und Ausweg.
        QVERIFY(Updateinstallation::macZiel("/Volumes/X/Tanzturnier.app", "/gibt/es/nicht", &grund).isEmpty());
        QVERIFY(grund.contains("Administrator"));
        QVERIFY(z("/gibt/es/nicht/Tanzturnier.app", &grund).isEmpty());
        QVERIFY(grund.contains("/gibt/es/nicht") && grund.contains("Administrator"));
    }

    // R2-VA-2: Ein abgelehntes oder gescheitertes Update startete unter Windows wortlos die alte Version.
    void windowsMeldetAbgelehntesUpdate()
    {
        const QByteArray s = Updateinstallation::windowsSkript();
        QVERIFY(s.contains("ExitCode -eq 0"));
        QVERIFY(s.contains("Popup($Text"));
        QVERIFY(!s.contains("-Wait } catch { }\n}"));
    }

    // R2-VA-1: Unter Windows fehlte der Eintrag unter „Apps“.
    void installerTraegtSichEin()
    {
        QFile f(QStringLiteral(TZ_QUELLE "/paket/windows/tanzturnier.nsi"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray s = f.readAll();
        QVERIFY(s.contains("CurrentVersion\\Uninstall\\Tanzturnier"));
        QVERIFY(s.contains("\"UninstallString\""));
        QVERIFY(s.contains("\"DisplayName\""));
        QVERIFY(s.contains("DeleteRegKey HKLM \"${APPS_SCHLUESSEL}\""));
    }

    // Ablauf des Tauschskripts mit nachgestellten Mac-Befehlen: Erfolg, Ziel fehlt noch, Tausch verweigert.
    void tauschskript_data()
    {
        QTest::addColumn<bool>("vorhanden");
        QTest::addColumn<bool>("verweigert");
        QTest::newRow("ersetzen") << true << false;
        QTest::newRow("erstmals nach Programme") << false << false;
        QTest::newRow("verweigert") << true << true;
    }
    void tauschskript()
    {
#ifdef Q_OS_WIN
        QSKIP("Shellskript für macOS");
#endif
        QFETCH(bool, vorhanden);
        QFETCH(bool, verweigert);
        QTemporaryDir t;
        const auto schreibe = [](const QString &pfad, const QByteArray &inhalt) {
            QDir().mkpath(QFileInfo(pfad).absolutePath());
            QFile f(pfad);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(inhalt) == inhalt.size());
            f.setPermissions(QFile::Permissions(0x7755));
        };
        const auto lies = [](const QString &pfad) {
            QFile f(pfad);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const QString ordner = t.filePath("Prog ramme ä'$x"), ziel = ordner + "/Tanzturnier.app", neu = ordner + "/.Tanzturnier-neu.app",
                      laden = t.filePath("tanzturnier-update-x"), protokoll = t.filePath("protokoll"), skript = t.filePath("s.sh");
        if (vorhanden)
            schreibe(ziel + "/inhalt", "alt");
        schreibe(neu + "/inhalt", "neu");
        schreibe(laden + "/a.dmg", "paket");
        schreibe(skript, Updateinstallation::skript());
        for (const char *b : {"open", "osascript"})
            schreibe(t.filePath("bin/") + b, QByteArray("#!/bin/sh\necho \"") + b + " $*\" >> \"$PROTOKOLL\"\n");
        if (verweigert) // wie macOS, wenn das Programm nicht geändert werden darf
            schreibe(t.filePath("bin/mv"), "#!/bin/sh\ncase \"$1\" in *.app) exit 1 ;; esac\nexec /bin/mv \"$@\"\n");

        QProcess p;
        QProcessEnvironment u = QProcessEnvironment::systemEnvironment();
        u.insert("PATH", t.filePath("bin") + ":" + u.value("PATH"));
        u.insert("HOME", t.filePath("heim"));
        u.insert("PROTOKOLL", protokoll);
        u.remove("TANZTURNIER_UPDATE_OHNE_START");
        p.setProcessEnvironment(u);
        p.start("/bin/sh", {skript, "tauschen", "999999999", ziel, neu, laden + "/a.dmg", "Titel", "Was zu tun ist"});
        QVERIFY(p.waitForFinished(20000));

        QCOMPARE(lies(ziel + "/inhalt"), verweigert ? QByteArray("alt") : QByteArray("neu"));
        QCOMPARE(QDir(ordner).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList{"Tanzturnier.app"});
        QVERIFY(!QFileInfo::exists(laden) && !QFileInfo::exists(skript));
        QCOMPARE(lies(t.filePath("heim/Downloads/a.dmg")), verweigert ? QByteArray("paket") : QByteArray());
        const QByteArray gerufen = lies(protokoll);
        QVERIFY(gerufen.startsWith("open " + QFile::encodeName(ziel) + '\n')); // zuerst das Programm, auch nach einem Fehler
        QCOMPARE(gerufen.contains("Titel Was zu tun ist"), verweigert);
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

    // Das fertige Paket über ein ad hoc signiertes Programm, wie beim ersten Update auf „Developer ID“ (paket.yml).
    void echtesPaket()
    {
        const QString dmg = qEnvironmentVariable("TZ_UPDATE_DMG");
        if (dmg.isEmpty())
            QSKIP("TZ_UPDATE_DMG nicht gesetzt");
        QTemporaryDir t;
        const QString ziel = t.filePath("Programme/Tanzturnier.app"), programm = ziel + "/Contents/MacOS/tanzturnier";
        QVERIFY(QDir().mkpath(QFileInfo(programm).absolutePath()));
        QVERIFY(QFile::copy("/usr/bin/true", programm));
        QCOMPARE(QProcess::execute("codesign", {"--force", "--sign", "-", programm}), 0);
        const qint64 vorher = QFileInfo(programm).size();
        qputenv("TANZTURNIER_UPDATE_OHNE_START", "1");
        Updateinstallation i;
        QSignalSpy b(&i, &Updateinstallation::bereit);
        i.bereiteVor(dmg, ziel);
        QTRY_COMPARE_WITH_TIMEOUT(b.count(), 1, 60000);
        QString fehler;
        QVERIFY2(i.starteTausch(&fehler, 999999999), qPrintable(fehler));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(programm).size() > vorher && !QFileInfo::exists(t.filePath("Programme/.Tanzturnier-neu.app")), 20000);
        qunsetenv("TANZTURNIER_UPDATE_OHNE_START");
        QCOMPARE(QProcess::execute("codesign", {"--verify", "--deep", "--strict", ziel}), 0);
    }
#endif
};

QTEST_GUILESS_MAIN(TstUpdate)
#include "tst_update.moc"
