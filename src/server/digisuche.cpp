#include "server/digisuche.h"

#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QTimer>
#include <QUdpSocket>
#include <QtEndian>

#include <algorithm>
#include <utility>

namespace tz {

namespace {

const QHostAddress kMdnsGruppe(QStringLiteral("224.0.0.251"));
const QByteArray kDienst = QByteArrayLiteral("_tanzdigi._tcp.local");
constexpr quint32 kTtl = 120;
constexpr int kTaktMs = 10000;
constexpr int kAntwortpauseMs = 1000;

enum Typ : quint16 { A = 1, Ptr = 12, Txt = 16, Srv = 33, Alle = 255 };

void schreib16(QByteArray &b, quint16 w)
{
    b.append(char(w >> 8)).append(char(w & 0xff));
}

void schreib32(QByteArray &b, quint32 w)
{
    schreib16(b, quint16(w >> 16));
    schreib16(b, quint16(w & 0xffff));
}

QByteArray name(const QByteArray &punkte)
{
    QByteArray b;
    for (const QByteArray &teil : punkte.split('.'))
        b.append(char(teil.size())).append(teil);
    return b.append('\0');
}

void satz(QByteArray &b, const QByteArray &wer, Typ typ, bool eindeutig, quint32 ttl, const QByteArray &daten)
{
    b += name(wer);
    schreib16(b, typ);
    schreib16(b, eindeutig ? 0x8001 : 0x0001); // Klasse IN, höchstes Bit: ersetzt Älteres
    schreib32(b, ttl);
    schreib16(b, quint16(daten.size()));
    b += daten;
}

// Name ab `pos` lesen (mit Verweisen), `pos` steht danach hinter dem Namen. Leer bei Unsinn.
QByteArray liesName(const QByteArray &p, int &pos)
{
    QByteArray aus;
    int lese = pos, spruenge = 0;
    bool gesprungen = false;
    while (lese < p.size()) {
        const quint8 n = quint8(p[lese]);
        if (n == 0) {
            if (!gesprungen)
                pos = lese + 1;
            return aus.toLower();
        }
        if ((n & 0xc0) == 0xc0) {
            if (lese + 1 >= p.size() || ++spruenge > 10)
                return {};
            if (!gesprungen)
                pos = lese + 2;
            gesprungen = true;
            lese = ((n & 0x3f) << 8) | quint8(p[lese + 1]);
            continue;
        }
        if (n > 63 || lese + 1 + n > p.size() || aus.size() > 255)
            return {};
        if (!aus.isEmpty())
            aus += '.';
        aus += p.mid(lese + 1, n);
        lese += 1 + n;
    }
    return {};
}

template <typename F> void jeAdresse(F &&tu)
{
    for (const QNetworkInterface &n : QNetworkInterface::allInterfaces()) {
        const auto f = n.flags();
        if (!f.testFlag(QNetworkInterface::IsUp) || !f.testFlag(QNetworkInterface::IsRunning)
            || !f.testFlag(QNetworkInterface::CanMulticast) || f.testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : n.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol)
                tu(n, e.ip());
    }
}

QUdpSocket *oeffne(QObject *eltern, quint16 port)
{
    auto *s = new QUdpSocket(eltern);
    s->setProxy(QNetworkProxy::NoProxy); // vor bind: mit SOCKS-Proxy schlüge es fehl
    if (s->bind(QHostAddress::AnyIPv4, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        return s;
    delete s;
    return nullptr;
}

} // namespace

DigiSuche::DigiSuche(QObject *eltern) : QObject(eltern), m_takt(new QTimer(this)), m_sperre(new QTimer(this))
{
    // Von selbst wiederholen: Manche WLANs lassen die Fragen der Geräte nicht zu
    // uns durch, und ein später eingeschaltetes WLAN kommt so auch dazu.
    m_takt->setInterval(kTaktMs);
    connect(m_takt, &QTimer::timeout, this, [this] {
        treteBei();
        kuendigeAn(kTtl);
    });
    m_sperre->setSingleShot(true);
    m_sperre->setInterval(kAntwortpauseMs);
    connect(m_sperre, &QTimer::timeout, this, [this] {
        if (std::exchange(m_nochmal, false))
            kuendigeAn(kTtl);
    });
}

DigiSuche::~DigiSuche() { stoppe(); }

bool DigiSuche::starte(quint16 port, const QString &kennung, quint16 mdnsPort)
{
    stoppe();
    m_port = port;
    m_kennung = kennung;
    m_mdnsPort = mdnsPort;
    m_mdns = oeffne(this, mdnsPort);
    if (!m_mdns)
        return false;
    m_mdns->setSocketOption(QAbstractSocket::MulticastLoopbackOption, 1);
    m_mdns->setSocketOption(QAbstractSocket::MulticastTtlOption, 255); // Vorgabe von RFC 6762
    connect(m_mdns, &QUdpSocket::readyRead, this, &DigiSuche::liesMdns);
    treteBei();
    kuendigeAn(kTtl);
    m_takt->start();
    return true;
}

void DigiSuche::stoppe()
{
    m_takt->stop();
    m_sperre->stop();
    m_nochmal = false;
    if (m_mdns)
        kuendigeAn(0);
    delete m_mdns;
    m_mdns = nullptr;
    m_beigetreten.clear();
}

QString DigiSuche::mdnsName(quint16 port, const QString &kennung, const QHostAddress &adresse)
{
    // Je Adresse ein eigener Name: Hängt der Rechner mit Kabel und WLAN im selben
    // Netz, würden sich die Einträge sonst gegenseitig ersetzen.
    // Mit Port, damit zwei Programme auf einem Rechner nebeneinander stehen.
    return QStringLiteral("%1-%2-%3").arg(kennung.left(12), adresse.toString().replace(QLatin1Char('.'), QLatin1Char('-'))).arg(port).toLower();
}

QByteArray DigiSuche::mdnsAntwort(quint16 port, const QString &kennung, const QHostAddress &adresse, quint32 ttl)
{
    const QByteArray rechner = mdnsName(port, kennung, adresse).toLatin1();
    const QByteArray dienst = rechner + '.' + kDienst;
    QByteArray b;
    schreib16(b, 0);
    schreib16(b, 0x8400); // Antwort, maßgeblich
    schreib16(b, 0);
    schreib16(b, 4);
    schreib32(b, 0);
    satz(b, kDienst, Ptr, false, ttl, name(dienst));
    QByteArray srv;
    schreib32(srv, 0); // Rang und Gewicht
    schreib16(srv, port);
    satz(b, dienst, Srv, true, ttl, srv + name(rechner + ".local"));
    QByteArray txt;
    for (const QByteArray &t : {QByteArray("a=" + adresse.toString().toLatin1()), QByteArray("p=" + QByteArray::number(port)),
                                QByteArray("k=" + kennung.toLatin1())})
        txt.append(char(t.size())).append(t);
    satz(b, dienst, Txt, true, ttl, txt);
    QByteArray ip;
    schreib32(ip, adresse.toIPv4Address());
    satz(b, rechner + ".local", A, true, ttl, ip);
    return b;
}

bool DigiSuche::mdnsFragtNachUns(const QByteArray &p, const QString &rechner)
{
    if (p.size() < 12 || (quint8(p[2]) & 0x80)) // zu kurz oder selbst eine Antwort
        return false;
    const int fragen = qFromBigEndian<quint16>(p.constData() + 4);
    const QByteArray unser = rechner.toLatin1();
    int pos = 12;
    for (int i = 0; i < fragen; ++i) {
        const QByteArray n = liesName(p, pos);
        if (n.isEmpty() || pos + 4 > p.size())
            return false;
        pos += 4;
        if (n == kDienst || n == unser + ".local" || n == unser + '.' + kDienst)
            return true;
    }
    return false;
}

void DigiSuche::liesMdns()
{
    // Einmal je Aufruf: Die Schnittstellen abzufragen ist teuer, und nach dem Ruhezustand
    // oder in einem großen WLAN warten hier viele Pakete auf einmal.
    QStringList namen;
    jeAdresse([&](const QNetworkInterface &, const QHostAddress &a) { namen << mdnsName(m_port, m_kennung, a); });
    bool gefragt = false;
    while (m_mdns->hasPendingDatagrams()) {
        const QByteArray p = m_mdns->receiveDatagram().data();
        gefragt = gefragt || std::any_of(namen.cbegin(), namen.cend(), [&p](const QString &n) { return mdnsFragtNachUns(p, n); });
    }
    if (!gefragt)
        return;
    if (m_sperre->isActive()) {
        m_nochmal = true;
        return;
    }
    kuendigeAn(kTtl);
    m_sperre->start();
}

void DigiSuche::treteBei()
{
    QSet<int> da;
    jeAdresse([&](const QNetworkInterface &n, const QHostAddress &) {
        da.insert(n.index());
        if (!m_beigetreten.contains(n.index()) && m_mdns->joinMulticastGroup(kMdnsGruppe, n))
            m_beigetreten.insert(n.index());
    });
    m_beigetreten.intersect(da); // nach einem Netzwechsel neu beitreten
}

void DigiSuche::kuendigeAn(quint32 ttl)
{
    jeAdresse([&](const QNetworkInterface &n, const QHostAddress &a) {
        m_mdns->setMulticastInterface(n);
        m_mdns->writeDatagram(mdnsAntwort(m_port, m_kennung, a, ttl), kMdnsGruppe, m_mdnsPort);
    });
}

} // namespace tz
