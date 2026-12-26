#include "netz/rundruf.h"

#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QSet>
#include <QUdpSocket>

namespace tz::netz {

bool Rundruf::starte(quint16 port, const QHostAddress &gruppe)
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
    connect(m_socket, &QUdpSocket::readyRead, this, &Rundruf::lesen);
    return true;
}

void Rundruf::stoppe()
{
    if (m_socket) {
        m_socket->close();
        delete m_socket;
        m_socket = nullptr;
    }
    m_multicast = false;
}

void Rundruf::senden(const QByteArray &daten)
{
    if (!m_socket)
        return;
    if (m_multicast)
        m_socket->writeDatagram(daten, m_gruppe, m_port);
    QSet<QString> ziele{QHostAddress(QHostAddress::Broadcast).toString()};
    for (const QNetworkInterface &n : QNetworkInterface::allInterfaces()) {
        if (!n.flags().testFlag(QNetworkInterface::IsUp))
            continue;
        for (const QNetworkAddressEntry &e : n.addressEntries())
            if (!e.broadcast().isNull())
                ziele.insert(e.broadcast().toString());
    }
    for (const QString &z : std::as_const(ziele))
        m_socket->writeDatagram(daten, QHostAddress(z), m_port);
}

void Rundruf::lesen()
{
    while (m_socket && m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_socket->receiveDatagram(m_max + 1);
        QHostAddress absender = dg.senderAddress();
        bool ok = false;
        const QHostAddress v4(absender.toIPv4Address(&ok));
        emit empfangen(dg.data(), ok ? v4.toString() : absender.toString());
    }
}

} // namespace tz::netz
