// Nachbau der Empfangsseite des Online-Tools für Tests und zum Ausprobieren:
// prüft Schlüssel und Inhalt, wie docs/online-tool.md es verlangt, und merkt
// sich den letzten Stand.
#pragma once

#include "http/httpserver.h"

#include <QJsonObject>

#include <functional>

namespace tz {

class OnlineEmpfaenger {
public:
    explicit OnlineEmpfaenger(const QByteArray &schluessel, const QString &veranstaltung);
    bool starte(quint16 port); // nur dieser Rechner; 0 = freier Port
    quint16 port() const { return m_http.port(); }

    QJsonObject stand;             // zuletzt angenommen
    int angenommen = 0, anfragen = 0;
    int antworteMit = 0;           // > 0: diesen Status liefern (Störung nachstellen)
    std::function<void()> neuerStand;

private:
    HttpServer m_http;
    QByteArray m_schluessel;
};

// Erster Verstoß gegen die Beschreibung, leer = in Ordnung.
QString pruefeOnlinePlan(const QJsonObject &o);

} // namespace tz
