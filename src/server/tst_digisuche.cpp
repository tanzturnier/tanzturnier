// Suche der Digi-App: Formate und Start auf einem freien Port (nie 5353).
#include "server/digisuche.h"

#include <QTest>
#include <QUdpSocket>

using namespace tz;

namespace {

QByteArray mdnsFrage(const QByteArray &name, bool antwort = false)
{
    QByteArray b("\0\0\0\0\0\1\0\0\0\0\0\0", 12);
    if (antwort)
        b[2] = char(0x84);
    for (const QByteArray &teil : name.split('.'))
        b.append(char(teil.size())).append(teil);
    return b.append('\0').append("\0\x0c\0\1", 4);
}

quint16 freierPort()
{
    QUdpSocket s;
    s.bind(QHostAddress::LocalHost, 0);
    return s.localPort();
}

} // namespace

class TstDigiSuche : public QObject {
    Q_OBJECT
private slots:
    void mdnsFragen()
    {
        const QString ich = DigiSuche::mdnsName(8190, "ABC123", QHostAddress("192.168.1.20"));
        QCOMPARE(ich, QString("abc123-192-168-1-20-8190"));
        QVERIFY(DigiSuche::mdnsFragtNachUns(mdnsFrage("_tanzdigi._tcp.local"), ich));
        QVERIFY(DigiSuche::mdnsFragtNachUns(mdnsFrage("_TanzDigi._tcp.local"), ich));
        QVERIFY(DigiSuche::mdnsFragtNachUns(mdnsFrage(ich.toLatin1() + ".local"), ich));
        QVERIFY(!DigiSuche::mdnsFragtNachUns(mdnsFrage("_airplay._tcp.local"), ich));
        QVERIFY(!DigiSuche::mdnsFragtNachUns(mdnsFrage("_tanzdigi._tcp.local", true), ich));
        // Zweite Frage mit Verweis auf „_tcp.local“ der ersten.
        QByteArray zwei = mdnsFrage("_airplay._tcp.local");
        zwei[5] = 2;
        zwei += QByteArray("\x09_tanzdigi\xc0\x15\0\x0c\0\1", 16);
        QVERIFY(DigiSuche::mdnsFragtNachUns(zwei, ich));
        // Kaputte Pakete: abgeschnitten, Verweis auf sich selbst.
        const QByteArray ganz = mdnsFrage("_tanzdigi._tcp.local");
        for (int n = 0; n < ganz.size(); ++n)
            QVERIFY(!DigiSuche::mdnsFragtNachUns(ganz.left(n), ich));
        QVERIFY(!DigiSuche::mdnsFragtNachUns(QByteArray("\0\0\0\0\0\1\0\0\0\0\0\0\xc0\x0c\0\x0c\0\1", 18), ich));
    }

    void mdnsAntwortInhalt()
    {
        const QByteArray b = DigiSuche::mdnsAntwort(8190, "ABC123", QHostAddress("192.168.1.20"), 120);
        QCOMPARE(b.mid(0, 12), QByteArray("\0\0\x84\0\0\0\0\4\0\0\0\0", 12));
        QVERIFY(b.contains("\x0e""a=192.168.1.20\x06""p=8190\x08k=ABC123"));
        QVERIFY(b.endsWith(QByteArray("\xc0\xa8\x01\x14", 4)));
        // Langer Fingerabdruck: ganz im TXT, gekürzt im Namen (höchstens 63 Zeichen).
        const QString k(64, 'f');
        QVERIFY(DigiSuche::mdnsAntwort(8190, k, QHostAddress("192.168.100.200"), 120).contains("k=" + k.toLatin1()));
        QVERIFY(DigiSuche::mdnsName(8190, k, QHostAddress("192.168.100.200")).size() < 64);
        // Zwei Programme auf einem Rechner stehen nebeneinander.
        QVERIFY(DigiSuche::mdnsName(8190, k, QHostAddress("192.168.1.2")) != DigiSuche::mdnsName(8192, k, QHostAddress("192.168.1.2")));
    }

    void startStopp()
    {
        const quint16 port = freierPort();
        DigiSuche s;
        QVERIFY(s.starte(8190, "ABC123", port));
        s.stoppe();
        QVERIFY(s.starte(8190, "ABC123", port));
    }
};

QTEST_GUILESS_MAIN(TstDigiSuche)
#include "tst_digisuche.moc"
