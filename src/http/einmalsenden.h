// Schreibende Aufrufe (POST, PUT, PATCH, DELETE) genau einmal senden. Reißt die Verbindung nach dem Senden ab,
// schickt Qt den Aufruf sonst selbst noch einmal, bis zu dreimal (Qt 6.8, qhttpnetworkconnectionchannel.cpp:
// handleUnexpectedEOF und _q_error → closeAndResendCurrentRequest/resendCurrentRequest): Eine Meldung käme doppelt
// an. Vor jedem neuen Senden spult Qt den Rumpf zurück (resetUploadData); gelingt das nicht, bricht Qt mit
// ContentReSendError ab. Deshalb geht der Rumpf als Gerät hinaus, das sich nicht zurückspulen lässt. Nur Qt Network.
#pragma once

#include <QIODevice>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <algorithm>
#include <cstring>

namespace tz {

class EinmalRumpf : public QIODevice {
public:
    explicit EinmalRumpf(QByteArray daten) : m_daten(std::move(daten)) { open(QIODevice::ReadOnly | QIODevice::Unbuffered); }
    bool isSequential() const override { return true; }
    bool reset() override { return false; }
    qint64 bytesAvailable() const override { return m_daten.size() - m_gelesen + QIODevice::bytesAvailable(); }

protected:
    qint64 readData(char *ziel, qint64 hoechstens) override
    {
        const qint64 n = std::min<qint64>(hoechstens, m_daten.size() - m_gelesen);
        if (n <= 0)
            return m_gelesen == m_daten.size() ? -1 : 0;
        std::memcpy(ziel, m_daten.constData() + m_gelesen, static_cast<size_t>(n));
        m_gelesen += n;
        return n;
    }
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    const QByteArray m_daten;
    qint64 m_gelesen = 0;
};

// Auch ohne Rumpf mit Gerät: Ohne eines gibt es nichts zurückzuspulen, und Qt sendet erneut.
inline QNetworkReply *sendeEinmal(QNetworkAccessManager &netz, QNetworkRequest r, const QByteArray &methode, const QByteArray &rumpf)
{
    r.setAttribute(QNetworkRequest::DoNotBufferUploadDataAttribute, true); // sonst puffert Qt und spult den Puffer zurück
    r.setHeader(QNetworkRequest::ContentLengthHeader, rumpf.size());
    auto *geraet = new EinmalRumpf(rumpf);
    QNetworkReply *a = netz.sendCustomRequest(r, methode, geraet);
    geraet->setParent(a);
    return a;
}

} // namespace tz
