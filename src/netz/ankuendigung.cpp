#include "netz/ankuendigung.h"

#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QSet>
#include <QUdpSocket>

namespace tz::netz {

UdpKanal::UdpKanal(QObject *eltern) : AnkuendigungsKanal(eltern) {}

UdpKanal::~UdpKanal() { stoppe(); }

bool UdpKanal::starte(quint16 port, const QHostAddress &gruppe)
{
    stoppe();
    m_socket = new QUdpSocket(this);
    m_socket->setProxy(QNetworkProxy::NoProxy); // vor bind: mit SOCKS-Proxy schlüge es fehl
    if (!m_socket->bind(QHostAddress::AnyIPv4, port,
                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        delete m_socket;
        m_socket = nullptr;
        return false;
    }
    m_port = port;
    m_gruppe = gruppe;
    m_socket->setSocketOption(QAbstractSocket::MulticastLoopbackOption, 1);
    m_socket->setSocketOption(QAbstractSocket::MulticastTtlOption, 1); // nur lokales Netz
    m_multicast = m_socket->joinMulticastGroup(gruppe);
    // Zusätzlich auf jeder Schnittstelle beitreten (mehrere Netzkarten,
    // Kabel und WLAN gleichzeitig).
    for (const QNetworkInterface &n : QNetworkInterface::allInterfaces()) {
        const auto f = n.flags();
        if (f.testFlag(QNetworkInterface::IsUp) && f.testFlag(QNetworkInterface::CanMulticast))
            m_multicast = m_socket->joinMulticastGroup(gruppe, n) || m_multicast;
    }
    connect(m_socket, &QUdpSocket::readyRead, this, &UdpKanal::lesen);
    return true;
}

void UdpKanal::stoppe()
{
    if (m_socket) {
        m_socket->close();
        delete m_socket;
        m_socket = nullptr;
    }
    m_multicast = false;
}

void UdpKanal::senden(const Ankuendigung &a)
{
    if (!m_socket)
        return;
    const QByteArray d = a.kodieren();
    if (m_multicast)
        m_socket->writeDatagram(d, m_gruppe, m_port);
    QSet<QString> ziele{QHostAddress(QHostAddress::Broadcast).toString()};
    for (const QNetworkInterface &n : QNetworkInterface::allInterfaces()) {
        if (!n.flags().testFlag(QNetworkInterface::IsUp))
            continue;
        for (const QNetworkAddressEntry &e : n.addressEntries())
            if (!e.broadcast().isNull())
                ziele.insert(e.broadcast().toString());
    }
    for (const QString &z : std::as_const(ziele))
        m_socket->writeDatagram(d, QHostAddress(z), m_port);
}

void UdpKanal::lesen()
{
    while (m_socket && m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket->receiveDatagram(kAnkuendigungMaxBytes + 1);
        if (auto a = Ankuendigung::dekodieren(dg.data())) {
            QHostAddress absender = dg.senderAddress();
            bool ok = false;
            const QHostAddress v4(absender.toIPv4Address(&ok));
            emit empfangen(*a, ok ? v4.toString() : absender.toString());
        }
    }
}

Speicherkanal *Speichernetz::neuerKanal(QObject *eltern)
{
    auto *k = new Speicherkanal(this, eltern);
    m_kanaele.append(k);
    return k;
}

void Speichernetz::verteilen(const Speicherkanal *von, const Ankuendigung &a)
{
    // Über die Kodierung, damit das Format mitgeprüft wird.
    const auto kopie = Ankuendigung::dekodieren(a.kodieren());
    if (!kopie)
        return;
    const auto kanaele = m_kanaele; // Kopie: Empfänger dürfen Kanäle anlegen
    for (const auto &k : kanaele)
        if (k && k != von && !k->abgeschnitten())
            emit k->empfangen(*kopie, QStringLiteral("127.0.0.1"));
}

void Speicherkanal::senden(const Ankuendigung &a)
{
    if (m_netz && !m_abgeschnitten)
        m_netz->verteilen(this, a);
}

} // namespace tz::netz
