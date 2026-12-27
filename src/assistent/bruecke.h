// Brückenprozess `tanzturnier --assistent`: Das KI-Programm startet ihn und spricht MCP über
// Standardein- und -ausgabe; er reicht die Aufrufe an das laufende Programm weiter. Er liest
// keine Veranstaltung und kein Fenster geht auf. Ohne Verbindung bleibt genau ein Werkzeug,
// das sagt, was am Rechner zu tun ist.
#pragma once

#include "assistent/mcpserver.h"
#include "assistent/zugang.h"

#include <QElapsedTimer>
#include <QHash>
#include <QTimer>

class QLocalSocket;

namespace tz::assistent {

inline constexpr char kSchalter[] = "--assistent";

class Bruecke final : public QObject {
    Q_OBJECT
public:
    explicit Bruecke(const QString &version, QObject *eltern = nullptr);

    McpServer &mcp() { return m_mcp; }
    int aufrufFristMs = 60'000; // Tests

signals:
    void ende(); // Update steht an

private:
    void takt();
    void verbinde();
    void getrennt();
    void setzeZustand(const QString &z);
    void nimm(const QByteArray &zeile);
    void liste(std::function<void(const QJsonArray &)> fertig);
    void aufruf(const QString &name, const QJsonObject &eingabe, std::function<void(const McpServer::Antwort &)> fertig);
    void beantworteListen();
    QJsonArray werkzeuge() const;
    QString statustext() const;

    McpServer m_mcp;
    QLocalSocket *m_sockel = nullptr;
    Zeilensammler m_sammler;
    QTimer m_takt;
    QString m_zustand = QStringLiteral("aus"); // aus, verbinde, wartet, verbunden, abgelehnt, veraltet
    QString m_marke;
    QJsonArray m_werkzeuge;
    QList<std::function<void(const QJsonArray &)>> m_listen; // warten auf den ersten Stand
    QHash<QString, std::function<void(const McpServer::Antwort &)>> m_offen;
    int m_id = 0;
};

// Eigener Prozess, vor QApplication aufzurufen; kehrt zurück, wenn das KI-Programm endet.
int assistentProzess(int argc, char *argv[], const QString &version);

} // namespace tz::assistent
