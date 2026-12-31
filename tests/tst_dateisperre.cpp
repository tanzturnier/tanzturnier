// Zwei Programme an derselben Veranstaltungsdatei (daten/dateisperre.h). Das zweite
// Programm ist ein echter Prozess: dieses Testprogramm, mit „halte <Datei>“ gestartet.
#include "daten/dateisperre.h"
#include "daten/speicher.h"

#include <QDir>
#include <QLockFile>
#include <QProcess>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdio>

using namespace tz;
using E = Dateisperre::Ergebnis;

namespace {

void schreibe(const QString &pfad, const QByteArray &inhalt)
{
    QFile f(pfad);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(inhalt);
}

// Sperrdatei im Format von QLockFile: Prozessnummer, Programm, Rechner.
void eintrag(const QString &pfad, qint64 prozess, const QString &programm, const QString &rechner)
{
    schreibe(Dateisperre::sperrdatei(pfad), (QString::number(prozess) + u'\n' + programm + u'\n' + rechner + u'\n').toUtf8());
}

} // namespace

class TstDateisperre : public QObject
{
    Q_OBJECT
    QTemporaryDir m_ordner;
    QString neueDatei()
    {
        static int n = 0;
        const QString p = m_ordner.filePath(QStringLiteral("Ball %1.json").arg(++n));
        schreibe(p, "{}");
        return p;
    }

private slots:
    void laufendesProgramm()
    {
        const QString pfad = neueDatei();
        QProcess anderes;
        anderes.start(QCoreApplication::applicationFilePath(), {QStringLiteral("halte"), pfad});
        QVERIFY(anderes.waitForReadyRead(20000));
        QCOMPARE(anderes.readLine().trimmed(), QByteArray("0"));

        Dateisperre hier;
        QCOMPARE(hier.nimm(pfad), E::HierOffen);
        QCOMPARE(hier.nimm(pfad, true), E::HierOffen); // ein laufendes Programm verdrängt auch „trotzdem öffnen“ nicht
        QVERIFY(!hier.haelt());
        QVERIFY(Dateisperre::belegt(pfad));

        // Absturz: Die Sperrdatei bleibt liegen, gilt aber nicht mehr.
        anderes.kill();
        QVERIFY(anderes.waitForFinished(20000));
        QVERIFY(QFile::exists(Dateisperre::sperrdatei(pfad)));
        QVERIFY(!Dateisperre::belegt(pfad));
        QCOMPARE(hier.nimm(pfad), E::Gesperrt);
        hier.gib();
        QVERIFY(!QFile::exists(Dateisperre::sperrdatei(pfad)));
    }

    void ueberbleibsel()
    {
        const QString pfad = neueDatei();
        Dateisperre s;
        schreibe(Dateisperre::sperrdatei(pfad), {}); // Stromausfall beim Anlegen
        QCOMPARE(s.nimm(pfad), E::Gesperrt);
        s.gib();
        // Das abgestürzte Programm hatte dieselbe Prozessnummer wie dieses.
        eintrag(pfad, QCoreApplication::applicationPid(), QFileInfo(QCoreApplication::applicationFilePath()).fileName(), QSysInfo::machineHostName());
        QCOMPARE(s.nimm(pfad), E::Gesperrt);
    }

    // Voller Datenträger nach einem Absturz: QLockFile kann „.rmlock“ nicht anlegen und räumt den Eintrag des beendeten
    // Programms nicht ab. Öffnen muss trotzdem gehen. Hier steht ein Ordner dieses Namens im Weg.
    void beendetesProgrammOhneHilfsdatei()
    {
        const QString pfad = neueDatei();
        QVERIFY(QDir().mkpath(Dateisperre::sperrdatei(pfad) + QStringLiteral(".rmlock/x")));
        QProcess anderes;
        anderes.start(QCoreApplication::applicationFilePath(), {QStringLiteral("halte"), pfad});
        QVERIFY(anderes.waitForReadyRead(20000));
        QCOMPARE(anderes.readLine().trimmed(), QByteArray("0"));
        Dateisperre s;
        QCOMPARE(s.nimm(pfad), E::HierOffen); // läuft noch
        anderes.kill();
        QVERIFY(anderes.waitForFinished(20000));
        QVERIFY(QFile::exists(Dateisperre::sperrdatei(pfad)));
        QCOMPARE(s.nimm(pfad), E::Gesperrt);
    }

    void andererRechner()
    {
        const QString pfad = neueDatei();
        eintrag(pfad, 4711, QStringLiteral("tanzturnier"), QStringLiteral("turnierbuero-2"));
        Dateisperre s;
        QCOMPARE(s.nimm(pfad), E::AndererRechner);
        QCOMPARE(s.rechner(), QStringLiteral("turnierbuero-2"));
        QVERIFY(QFile::exists(Dateisperre::sperrdatei(pfad)));
        QCOMPARE(s.nimm(pfad, true), E::Gesperrt); // nach der Rückfrage
    }

    void zweiFensterEinesProgramms()
    {
        const QString pfad = neueDatei();
        Dateisperre a, b;
        QCOMPARE(a.nimm(pfad), E::Gesperrt);
        QCOMPARE(a.nimm(pfad), E::Gesperrt);
        QVERIFY(a.gehoertZu(pfad) && !a.gehoertZu(neueDatei()));
        QCOMPARE(b.nimm(pfad), E::HierOffen);
#ifndef Q_OS_WIN
        const QString verweis = m_ordner.filePath(QStringLiteral("verweis.json"));
        QVERIFY(QFile::link(pfad, verweis));
        QCOMPARE(b.nimm(verweis), E::HierOffen);
#endif
        QCOMPARE(a.nimm(neueDatei()), E::Gesperrt); // Wechsel gibt die alte frei
        QCOMPARE(b.nimm(pfad), E::Gesperrt);
    }

    void ohneSperrdateiBleibtOffen()
    {
        Dateisperre s;
        QCOMPARE(s.nimm(m_ordner.filePath(QStringLiteral("fehlt/Ball.json"))), E::OhneSperre);
        QVERIFY(!s.haelt());
#ifdef Q_OS_UNIX
        const QString pfad = neueDatei();
        const auto rechte = QFile::permissions(m_ordner.path());
        QFile::setPermissions(m_ordner.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        QFile probe(m_ordner.filePath(QStringLiteral("probe")));
        const bool geschuetzt = !probe.open(QIODevice::WriteOnly); // root darf trotzdem schreiben
        const E e = s.nimm(pfad);
        s.gib();
        QFile::setPermissions(m_ordner.path(), rechte);
        QCOMPARE(e, geschuetzt ? E::OhneSperre : E::Gesperrt);
#endif
    }

    void fremdeAenderung()
    {
        const QString pfad = neueDatei();
        Veranstaltung v;
        v.titel = "Ball";
        QByteArray geschrieben;
        QVERIFY(speichere(v, pfad, nullptr, &geschrieben));
        Dateistand stand = dateistandNach(pfad, geschrieben);
        QCOMPARE(stand.pruefsumme, dateistand(pfad).pruefsumme);
        QCOMPARE(vergleicheDatei(stand, pfad), Dateivergleich::Unveraendert);

        // Netzlaufwerk oder Abgleichdienst setzt nur die Zeit neu: keine Rückfrage.
        QFile f(pfad);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(90), QFileDevice::FileModificationTime));
        f.close();
        QCOMPARE(vergleicheDatei(stand, pfad), Dateivergleich::Unveraendert);

        // Gleich langer, aber anderer Inhalt.
        v.titel = "Pall";
        QVERIFY(speichere(v, pfad));
        QCOMPARE(vergleicheDatei(stand, pfad), Dateivergleich::Fremd);
        QCOMPARE(vergleicheDatei(stand, pfad), Dateivergleich::Fremd); // bleibt dabei

        QVERIFY(QFile::remove(pfad)); // nichts zu verlieren
        QCOMPARE(vergleicheDatei(stand, pfad), Dateivergleich::Unveraendert);
        Dateistand unbekannt;
        QCOMPARE(vergleicheDatei(unbekannt, pfad), Dateivergleich::Unveraendert);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (argc == 3 && QByteArray(argv[1]) == "halte") {
        Dateisperre s;
        std::printf("%d\n", static_cast<int>(s.nimm(QString::fromLocal8Bit(argv[2]))));
        std::fflush(stdout);
        return QCoreApplication::exec();
    }
    TstDateisperre t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_dateisperre.moc"
