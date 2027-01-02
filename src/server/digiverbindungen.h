// Ständige verschlüsselte Verbindungen zu allen Digis im Netz (WebSocket über
// TLS). Der Rechner sieht so jedes Digi, das sich gemeldet hat, und schickt von
// sich aus, was es auf der Startseite zeigen soll. Nachrichten und Regeln:
// docs/digitale-wertung.md, „Digi-App: Suche und Verbindung“.
//
// Hier liegt nur, was mit der Verbindung vergeht. PINs, Scheine, Bindungen und
// Zuordnungen führt der DigiDienst.
#pragma once

#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QWebSocketServer>

#include <functional>

class QSslConfiguration;
class QTimer;
class QWebSocket;

namespace tz {

class DigiDienst;

constexpr int kDigiPulsMs = 1000;
constexpr int kDigiGetrenntMs = 5000;

// Kennung eines Digis am Rechner: Kurzform und ein Hash seines Geheimnisses.
QString digiKennung(const QString &digi, const QString &geheimnis);

// Rechner mit IPv6 melden IPv4-Gegenstellen als ::ffff:192.168.1.5; im Protokoll steht nur der hintere Teil.
QString lesbareAdresse(const QHostAddress &a);
// Protokoll, das ein Digi selbst geführt hat (docs/diagnose.md), in den Kanal
// „digi-geraete“ des Flugschreibers. Was von einem Gerät kommt, wird gekürzt.
void vermerkeGeraeteprotokoll(const QString &wer, const QJsonArray &zeilen);

// Ein Digi in der Übersicht.
struct DigiGeraet {
    QString geraet; // digiKennung
    QString digi;   // „K7M4“
    QString name;   // „Tablet 3“
    QString system, app, ip, wlan;
    int signal = -1; // Prozent
    int akku = -1;   // Prozent
    bool laedt = false;
    bool wertet = false;       // Wertungsseite dieses Rechners offen
    QString wertetBei;         // gerade bei diesem anderen Rechner
    QString gehoert;           // fest gebunden an diesen anderen Rechner
    bool fest = false;         // fest an uns gebunden
    int wertungsrichterId = 0; // fest zugeordnet
    bool verbunden = false;
    qint64 sekunden = -1; // seit dem letzten Lebenszeichen, -1 = in diesem Lauf nie gesehen
};

class DigiVerbindungen : public QObject {
    Q_OBJECT
public:
    explicit DigiVerbindungen(DigiDienst &dienst, QObject *eltern = nullptr);
    ~DigiVerbindungen() override;

    // `kennung`: Fingerabdruck des eigenen Zertifikats, `rechner`: Anzeigename.
    bool starte(quint16 port, const QSslConfiguration &tls, const QString &kennung, const QString &rechner);
    void stoppe();
    quint16 port() const { return m_server.serverPort(); }

    // Verbundene, früher gemeldete und hier gebundene Digis, nach Name und Kurzform.
    QList<DigiGeraet> digis() const;

    // Leer = erledigt, sonst der Grund („fest zugeordnet bei …“).
    QString binde(const QString &geraet, const QString &wer);
    QString ordneZu(const QString &geraet, int wertungsrichterId, const QString &wer);
    void loese(const QString &geraet, const QString &wer);
    void benenne(const QString &geraet, const QString &name, const QString &wer);

    void setzeUhr(std::function<qint64()> uhr) { m_uhr = std::move(uhr); } // Tests, ms
    void takt(); // sonst sekündlich

signals:
    void geaendert();

private:
    struct Stand {
        QWebSocket *socket = nullptr;
        QJsonObject daten; // letztes hallo/stand
        QString wertetBei;
        qint64 kontakt = 0;
        QString gesendet; // letzter Stand an das Digi
        qint64 protokollBis = 0; // letzte übernommene Zeile seines Protokolls
        qint64 protokollMinute = -1; // Bremse
        int protokollZeilen = 0;
    };

    qint64 m_protokollMinute = -1;
    int m_protokollZeilen = 0;

    void neueVerbindung();
    void empfange(QWebSocket *s, const QString &text);
    void meldeAn(QWebSocket *s, const QJsonObject &o);
    void uebernimm(const QString &geraet, const QJsonObject &o, bool hallo);
    void trenne(QWebSocket *s);
    void sendeStand(Stand &st, const QString &geraet);
    void sendePuls(const Stand &st, const QString &geraet);
    void sendeStaende();
    QString digiVon(const QString &geraet) const;
    QString anzeige(const QString &geraet) const; // „Tablet 3 (K7M4)“ für das Protokoll
    QString fremderBesitzer(const QString &geraet) const;

    DigiDienst &m_dienst;
    QWebSocketServer m_server;
    QTimer *m_takt;
    std::function<qint64()> m_uhr;
    QHash<QWebSocket *, QString> m_sockets; // → geraet, leer vor dem hallo
    QHash<QWebSocket *, qint64> m_seit;     // Annahme oder letztes Lebenszeichen
    QHash<QString, Stand> m_digis;
    QString m_kennung, m_rechner;
};

} // namespace tz
