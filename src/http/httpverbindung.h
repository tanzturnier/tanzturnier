// Eine Verbindung des eingebauten HTTP-Servers (intern, httpserver.h).
#pragma once

#include "http/httpserver.h"

#include <QTimer>

class QTcpSocket;

namespace tz {

class HttpVerbindung : public QObject {
    Q_OBJECT
public:
    HttpVerbindung(QTcpSocket *socket, HttpServer *server);
    ~HttpVerbindung() override;
    QHostAddress gegenstelle() const { return m_gegenstelle; }
    void beende();                       // nach der laufenden Antwort trennen
    void weiseAb(HttpStatus status);     // Fehler melden und trennen

private:
    enum class Stand { Leerlauf, Empfang, Arbeit, Senden, Schluss };
    enum class Gelesen { Unvollstaendig, Fertig, Fehler };

    void plane();
    void verarbeite();
    bool empfange();
    Gelesen liesKopf();
    void beantworte();
    void sende(const HttpAntwort &a, bool offenHalten);
    void setzeFrist(int ms) { m_frist.start(ms); }
    void abgelaufen();
    void schluss();

    HttpServer *m_server;
    QTcpSocket *m_socket;
    QHostAddress m_gegenstelle;
    QTimer m_frist;
    QByteArray m_puffer;
    HttpAnfrage m_anfrage;
    HttpStatus m_fehler = HttpStatus::BadRequest;
    qsizetype m_rumpfLaenge = -1; // -1: Kopf noch nicht gelesen
    qsizetype m_gesucht = 0;      // bis hierher steht kein Kopfende
    Stand m_stand = Stand::Leerlauf;
    bool m_offenHalten = true;
    bool m_beenden = false;
    bool m_geplant = false;
};

} // namespace tz
