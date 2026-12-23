// Eingebetteter Webserver: liefert die Veranstaltung an Tablets und Monitore
// im lokalen Netz (HTTP) und meldet Änderungen per WebSocket (Port + 1).
#pragma once

#include "kern/modell.h"
#include "server/digidienst.h"
#include "server/leitungszugang.h"

#include <QHttpServer>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QTcpServer>
#include <QWebSocketServer>

class QWebSocket;

namespace tz {

// Öffentliches Ergebnis eines Turniers für /api/turnier/<id>/ergebnis: leer
// (vollstaendig = false), bis das Turnier abgeschlossen und die Endrunde
// vollständig gewertet ist.
QJsonObject oeffentlichesErgebnis(const Veranstaltung &v, const Turnier &t);

class Webserver : public QObject {
    Q_OBJECT
public:
    explicit Webserver(QObject *eltern = nullptr);
    ~Webserver() override;

    // Öffnet HTTP auf `port` und WebSocket auf `port + 1`. Scheitert eines
    // von beidem, bleibt nichts offen.
    bool starte(quint16 port);
    void stoppe();
    quint16 port() const { return m_port; }
    quint16 websocketPort() const { return m_port ? static_cast<quint16>(m_port + 1) : 0; }

    // Hält eine Kopie und benachrichtigt alle verbundenen WebSocket-Clients.
    void setzeVeranstaltung(const Veranstaltung &v);

    // Digitale Wertung (Geräte der Wertungsrichter, /digi und /api/digi/v1/…).
    DigiDienst &digi() { return m_digi; }
    const DigiDienst &digi() const { return m_digi; }

    // Zugang der Turnierleitung zur Tablet-Seite (Kopplungscode, Sitzungen).
    Leitungszugang &leitung() { return m_leitung; }

private:
    void neueVerbindung();
    void routenDigi();
    void routenLeitung();
    void sendeAnAlle(const QString &nachricht);

    Veranstaltung m_veranstaltung;
    DigiDienst m_digi;
    Leitungszugang m_leitung;
    QHttpServer m_http;
    QTcpServer *m_tcp = nullptr;
    QWebSocketServer m_ws;
    QList<QWebSocket *> m_clients;
    quint16 m_port = 0;
};

} // namespace tz
