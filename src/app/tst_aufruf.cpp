// Auskunft auf der Befehlszeile mit dem echten Programm.
#include <QDir>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

class TestAufruf : public QObject {
    Q_OBJECT

private slots:
    void auskunftOhneBildschirm_data()
    {
        QTest::addColumn<QStringList>("schalter");
        QTest::addColumn<QByteArray>("erwartet");
        QTest::newRow("--help") << QStringList{QStringLiteral("--help")} << QByteArray("--selbsttest");
        QTest::newRow("-h") << QStringList{QStringLiteral("-h")} << QByteArray("--selbsttest");
        QTest::newRow("hinter anderem Schalter") << QStringList{QStringLiteral("--demo"), QStringLiteral("--help")} << QByteArray("--selbsttest");
        QTest::newRow("--version") << QStringList{QStringLiteral("--version")} << QByteArray("Tanzturnier " TZ_VERSION);
    }
    // Anlass: Absturzberichte EXX-696 und FZS-749. „--help“ startete die Oberfläche; auf einem
    // Rechner ohne Bildschirm brach Qt ab, und jeder Aufruf schickte einen Absturzbericht.
    void auskunftOhneBildschirm()
    {
        QFETCH(QStringList, schalter);
        QFETCH(QByteArray, erwartet);
        QTemporaryDir diagnose;
        QVERIFY(diagnose.isValid());
        QProcessEnvironment u = QProcessEnvironment::systemEnvironment();
        // Ein Plugin, das es nicht gibt: Der Qt-Start scheitert so auf jedem System.
        u.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("gibtesnicht"));
        u.insert(QStringLiteral("TANZTURNIER_DIAGNOSE"), diagnose.path());
        u.insert(QStringLiteral("TANZTURNIER_KEIN_NETZ"), QStringLiteral("1"));
        QProcess p;
        p.setProcessEnvironment(u);
        p.start(QStringLiteral(TZ_PROGRAMM), schalter);
        QVERIFY2(p.waitForFinished(20000), qPrintable(p.errorString()));
        QCOMPARE(p.exitStatus(), QProcess::NormalExit);
        QCOMPARE(p.exitCode(), 0);
        const QByteArray aus = p.readAllStandardOutput();
        QVERIFY2(aus.contains(erwartet), aus);
        QVERIFY(QDir(diagnose.path()).isEmpty()); // kein Lauf, kein Bericht
    }
};

QTEST_GUILESS_MAIN(TestAufruf)
#include "tst_aufruf.moc"
