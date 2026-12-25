// Macht den Turnierrechner für die Digi-App im Hallennetz auffindbar, ohne
// QR-Code und ohne Adresse: Bonjour-Dienst `_tanzdigi._tcp`. Der Rechner
// beantwortet die Suche selbst (mDNS, RFC 6762, 224.0.0.251:5353), ohne
// Systemdienst und ohne Zusatzpaket. Kein eigener Broadcast: iOS erlaubt den
// nur mit einer Sondergenehmigung (TN3179), Bonjour können beide Systeme.
//
// Übertragen wird nur, wo der Rechner zu finden ist und mit welchem Zertifikat
// er sich ausweist (Format: docs/digitale-wertung.md). Alles Weitere läuft über
// die verschlüsselte Verbindung (digiverbindungen.h).
#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QString>

class QTimer;
class QUdpSocket;

namespace tz {

constexpr quint16 kMdnsPort = 5353;

class DigiSuche : public QObject {
    Q_OBJECT
public:
    explicit DigiSuche(QObject *eltern = nullptr);
    ~DigiSuche() override;

    // `port`: HTTPS-Port, `kennung`: Fingerabdruck des Zertifikats (Hex).
    // false, wenn der mDNS-Port nicht zu öffnen ist.
    bool starte(quint16 port, const QString &kennung, quint16 mdnsPort = kMdnsPort);
    void stoppe();

    // Formate, einzeln prüfbar.
    // Fragt das mDNS-Paket nach unserem Dienst (oder nach `rechner`, dem Namen aus mdnsAntwort)?
    static bool mdnsFragtNachUns(const QByteArray &paket, const QString &rechner);
    static QString mdnsName(quint16 port, const QString &kennung, const QHostAddress &adresse);
    // Vollständige Antwort (PTR, SRV, TXT, A); `ttl` 0 meldet den Dienst ab.
    static QByteArray mdnsAntwort(quint16 port, const QString &kennung, const QHostAddress &adresse, quint32 ttl);

private:
    void liesMdns();
    void treteBei();
    void kuendigeAn(quint32 ttl);

    QUdpSocket *m_mdns = nullptr;
    QTimer *m_takt = nullptr;
    QTimer *m_sperre = nullptr; // höchstens eine Antwort je Sekunde (RFC 6762, 6)
    bool m_nochmal = false;
    QSet<int> m_beigetreten; // Schnittstellen
    QString m_kennung;
    quint16 m_port = 0;
    quint16 m_mdnsPort = 0;
};

} // namespace tz
