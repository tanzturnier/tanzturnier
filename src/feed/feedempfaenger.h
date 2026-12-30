// Nachbau eines Empfängers der Ergebnisdaten für Tests und zum Ausprobieren:
// prüft Schlüssel und Köpfe, wie docs/live-ergebnisdaten.md („Versand“) sie beschreibt.
#pragma once

#include "http/httpserver.h"

#include <functional>
#include <vector>

namespace tz {

class FeedEmpfaenger {
public:
    struct Eingang {
        bool xml = false;
        QString art;       // "round", "alive", "DT_RESULT", "DT_KA" …
        QString kennung;   // "t7.r1", bei XML der DocumentCode
        int version = 0;
        QString status;
        QByteArray inhalt; // ausgepackt
    };

    explicit FeedEmpfaenger(const QByteArray &schluessel); // Pfad „/ergebnisse“
    bool starte(quint16 port) { return m_http.oeffne(QHostAddress::LocalHost, port); } // nur dieser Rechner; 0 = freier Port
    quint16 port() const { return m_http.port(); }
    QString adresse() const { return QStringLiteral("http://localhost:%1/ergebnisse").arg(port()); }

    std::vector<Eingang> eingaenge;                      // angenommen, der Reihe nach
    int anfragen = 0;
    std::function<int(const Eingang &)> antworte;        // Status statt 200 (Störung nachstellen), 0 = annehmen
    std::function<void(const Eingang &)> neuerEingang;

private:
    HttpServer m_http;
};

} // namespace tz
