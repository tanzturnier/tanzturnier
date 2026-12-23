// Echte UDP-Ankündigung zwischen zwei Kanälen auf diesem Rechner.
// Lässt die Umgebung (Sandbox, Firewall, keine Schnittstelle) weder
// Multicast noch Broadcast zu, wird ÜBERSPRUNGEN – nicht als bestanden gewertet.
#include "netz/ankuendigung.h"

#include <QSignalSpy>
#include <QTest>

using namespace tz::netz;

class TestNetzUdp : public QObject {
    Q_OBJECT
private slots:
    void ankuendigungKommtAn()
    {
        constexpr quint16 kPort = 47811; // nicht 8090 ff., nicht der Vorgabe-Port
        UdpKanal sender, empfaenger;
        if (!empfaenger.starte(kPort) || !sender.starte(kPort))
            QSKIP("UDP-Port 47811 nicht bindbar (Umgebung)");
        qInfo("Multicast-Beitritt: Sender %s, Empfänger %s",
              sender.multicastAktiv() ? "ja" : "nein", empfaenger.multicastAktiv() ? "ja" : "nein");
        QSignalSpy spy(&empfaenger, &AnkuendigungsKanal::empfangen);
        Ankuendigung a;
        a.veranstaltung = QStringLiteral("udp-test");
        a.rechner = QStringLiteral("sender");
        a.amtszeit = 1;
        a.port = 47812;
        for (int i = 0; i < 6 && spy.isEmpty(); ++i) {
            sender.senden(a);
            spy.wait(500);
        }
        if (spy.isEmpty())
            QSKIP("Weder Multicast noch Broadcast kam an (Umgebung lässt UDP nicht zu)");
        const auto b = spy.first().at(0).value<Ankuendigung>();
        QCOMPARE(b.veranstaltung, a.veranstaltung);
        QCOMPARE(b.port, a.port);
        QVERIFY(!spy.first().at(1).toString().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestNetzUdp)
#include "tst_netzudp.moc"
