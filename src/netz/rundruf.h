// Kurze UDP-Meldungen an alle Rechner im lokalen Netz: an eine Multicast-Gruppe
// und an die Broadcast-Adressen aller Netzschnittstellen (plus 255.255.255.255).
// Der Inhalt ist undurchsichtig. Doppelte Zustellung ist normal.
#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QObject>

class QUdpSocket;

namespace tz::netz {

class Rundruf final : public QObject {
    Q_OBJECT
public:
    // Größere Pakete werden beim Empfang abgeschnitten (und sind damit unlesbar).
    explicit Rundruf(int maxBytes, QObject *eltern = nullptr) : QObject(eltern), m_max(maxBytes) {}
    ~Rundruf() override { stoppe(); }
    // false, wenn der Port nicht gebunden werden kann. Scheitert nur der
    // Multicast-Beitritt, läuft Broadcast weiter (multicastAktiv() == false).
    bool starte(quint16 port, const QHostAddress &gruppe);
    void stoppe();
    bool multicastAktiv() const { return m_multicast; }
    void senden(const QByteArray &daten);

signals:
    void empfangen(const QByteArray &daten, const QString &adresse);

private:
    void lesen();

    int m_max;
    QUdpSocket *m_socket = nullptr;
    QHostAddress m_gruppe;
    quint16 m_port = 0;
    bool m_multicast = false;
};

} // namespace tz::netz
