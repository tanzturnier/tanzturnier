// Balken beim Warten auf die ESV: füllt sich bis zum Abbruch, läuft bei ankommenden Daten.
// Gegenstelle ist ein Server auf diesem Rechner, der schweigt oder stückweise antwortet.
#include "esvwartebalken.h"

#include "esv/esvclient.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QProgressBar>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using namespace tz;

class TstEsvWartebalken : public QObject {
    Q_OBJECT
private:
    QTcpServer m_server;
    QTcpSocket *m_gegenstelle = nullptr;

    void richteEin(EsvClient &c, int frist)
    {
        QVERIFY(c.setzeBasis(QUrl(QStringLiteral("http://localhost:%1").arg(m_server.serverPort()))));
        c.setzeZugang({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
        c.setzeFrist(frist);
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_server.listen(QHostAddress::Any));
        connect(&m_server, &QTcpServer::newConnection, this, [this] { m_gegenstelle = m_server.nextPendingConnection(); });
    }

    // Schweigt die ESV, ist der Balken beim Abbruch voll und nicht vorher.
    void fuelltSichBisZumAbbruch()
    {
        EsvClient c;
        richteEin(c, 3000);
        EsvWartebalken w(c);
        QVERIFY(w.isHidden());
        EsvFehler fehler;
        QElapsedTimer uhr;
        uhr.start();
        qint64 dauer = 0;
        c.veranstaltungen([&](const auto &e) {
            fehler = e.fehler;
            dauer = uhr.elapsed();
        });
        QVERIFY(!w.isHidden());
        QCOMPARE(w.balken()->maximum(), 3000);
        QVERIFY(w.balken()->value() < 500);
        QTest::qWait(1500);
        QVERIFY(w.balken()->value() >= 1000 && w.balken()->value() < 2500);
        QCOMPARE(w.text()->text(), QStringLiteral("Warte auf Antwort seit 1 s, Abbruch nach 3 s"));
        QTRY_COMPARE_WITH_TIMEOUT(fehler.art, EsvFehler::Art::Netz, 5000);
        // Qt misst die Frist mit einem groben Zeitgeber: 5 % früher ist erlaubt.
        QVERIFY2(dauer >= 2800 && dauer < 4500, qPrintable(QString::number(dauer)));
        QVERIFY(w.balken()->value() >= 2500); // letzter Stand vor dem Abbruch
        QVERIFY(w.isHidden());
    }

    // Jedes Stück der Antwort stellt die Frist zurück: Die Anfrage überlebt mehr als eine Frist.
    void datenStellenDieFristZurueck()
    {
        m_gegenstelle = nullptr;
        EsvClient c;
        richteEin(c, 1500);
        EsvWartebalken w(c);
        bool fertig = false, ok = false;
        c.veranstaltungen([&](const auto &e) {
            fertig = true;
            ok = e.ok();
        });
        QTRY_VERIFY(m_gegenstelle && m_gegenstelle->bytesAvailable() > 0);
        m_gegenstelle->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 6\r\n\r\n[");
        for (int i = 0; i < 4; ++i) {
            QTRY_COMPARE(c.empfangen(), i + 1);
            QTRY_COMPARE(w.balken()->maximum(), 0); // ohne Füllstand
            QVERIFY(w.text()->text().startsWith(QStringLiteral("Daten kommen an")));
            QTest::qWait(700);
            QVERIFY(c.stille() >= 600 && !fertig);
            m_gegenstelle->write(" ");
        }
        m_gegenstelle->write("]");
        QTRY_VERIFY(fertig);
        QVERIFY(ok);
        QVERIFY(w.isHidden());
    }

    void abbruchBlendetAus()
    {
        EsvClient c;
        richteEin(c, 60000);
        EsvWartebalken w(c);
        c.veranstaltungen([](const auto &) {});
        QVERIFY(!w.isHidden());
        c.abbrechen();
        QVERIFY(w.isHidden());
        QCOMPARE(c.stille(), 0);
    }
};

QTEST_MAIN(TstEsvWartebalken)
#include "tst_esvwartebalken.moc"
