// Nachbau der lesenden WDSF-API v2 für Tests und zum Ausprobieren ohne Token
// der WDSF (wdsf_testserver). Alle Namen, Nummern und Ergebnisse sind erfunden.
#pragma once

#include "http/httpserver.h"

#include <QStringList>

namespace tz {

class WdsfAttrappe {
public:
    // Wie die Attrappe Seiten zählt; die Doku der WDSF lässt das offen.
    enum class Seiten { AbNull, AbEinsNullWieEins, AbEinsNullAbgelehnt };

    explicit WdsfAttrappe(const QByteArray &token);
    bool starte(quint16 port = 0);
    quint16 port() const { return m_http.port(); }
    QString basis() const { return QStringLiteral("http://localhost:%1/api/2").arg(port()); }

    // Stellschrauben
    Seiten seiten = Seiten::AbNull;
    int wettbewerbe = 250;    // so viele liefert /competition ohne Filter
    int groessteSeite = 100;  // mehr gibt es je Seite nie
    int antworte429 = 0;      // so viele Anfragen lang 429 mit Retry-After
    int retryAfter = 0;       // Sekunden
    int antworteMit = 0;      // > 0: jede Anfrage mit diesem Status
    bool leiteWeiter = false; // 307 auf /api/2/fremd

    // Beobachtet
    QStringList anfragen; // Pfad mit Parametern, in der Reihenfolge des Eingangs
    int fremd = 0;        // Aufrufe des Weiterleitungsziels
    int ohneAccept = 0;   // Anfragen ohne „Accept: application/json“

private:
    HttpAntwort antwort(const QByteArray &typ, const QByteArray &json) const;
    std::optional<HttpAntwort> vorab(const QString &pfad, const HttpAnfrage &a);

    HttpServer m_http;
    QByteArray m_token;
};

} // namespace tz
