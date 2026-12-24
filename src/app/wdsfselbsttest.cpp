// Selbsttest-Schritt WDSF-Zugang: Token eintragen, prüfen (gegen einen
// Nachbau auf diesem Rechner), speichern, entfernen. Das Token steht nie in
// den Einstellungen.
#include "wdsfdialog.h"

#include "http/httpserver.h"
#include "upload/zugangsdaten.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QSettings>

#include <functional>

namespace tz {

void wdsfTest(const std::function<void(bool, const QString &)> &pruefe)
{
    setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    HttpServer http;
    int anfragen = 0;
    http.route(QStringLiteral("/api/2/country"), HttpMethode::Get, [&](const HttpAnfrage &a) {
        ++anfragen;
        if (a.value("X-WDSF-API-Key") != "nur-im-speicher")
            return HttpAntwort(HttpStatus::Unauthorized);
        return HttpAntwort("application/vnd.worlddancesport.countries+json", "[{\"name\":\"GER\",\"iso2Code\":\"DE\",\"isActiveNMB\":true}]");
    });
    http.oeffne(QHostAddress::LocalHost, 0);
    const QUrl basis(QStringLiteral("http://localhost:%1/api/2").arg(http.port()));
    const auto pruefeToken = [&](WdsfDialog &d) {
        d.meldung()->clear();
        d.pruefKnopf()->click();
        QElapsedTimer uhr;
        uhr.start();
        while (!d.pruefKnopf()->isEnabled() && uhr.elapsed() < 5000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        return d.meldung()->text();
    };
    {
        WdsfDialog d;
        d.setzeBasis(basis);
        const bool ohne = pruefeToken(d).contains(QStringLiteral("eintragen")) && anfragen == 0;
        d.setzeEingabe(QStringLiteral("falsch"));
        const bool falsch = pruefeToken(d).contains(QStringLiteral("nimmt das Token nicht an"));
        d.setzeEingabe(QStringLiteral("nur-im-speicher"));
        const bool richtig = pruefeToken(d).startsWith(QStringLiteral("Verbunden"));
        pruefe(ohne && falsch && richtig && !d.entfernKnopf()->isEnabled(),
               QStringLiteral("WDSF-Zugang: ohne Token keine Anfrage, falsches abgelehnt, richtiges angenommen"));
        d.accept();
    }
    QSettings einst;
    einst.sync();
    bool imKlartext = false;
    for (const QString &k : einst.allKeys())
        imKlartext |= einst.value(k).toString().contains(QStringLiteral("nur-im-speicher"));
    pruefe(ladeWdsfToken(false) == QStringLiteral("nur-im-speicher") && !imKlartext,
           QStringLiteral("WDSF-Zugang: Token gespeichert, nicht in den Einstellungen"));
    {
        WdsfDialog d;
        d.setzeBasis(basis);
        const bool gespeichertes = pruefeToken(d).startsWith(QStringLiteral("Verbunden")); // leeres Feld = das gespeicherte
        d.entfernKnopf()->click();
        const bool nochDa = ladeWdsfToken(false) == QStringLiteral("nur-im-speicher"); // erst mit OK
        d.accept();
        pruefe(gespeichertes && nochDa && ladeWdsfToken(false).isEmpty(), QStringLiteral("WDSF-Zugang: gespeichertes Token geprüft und entfernt"));
    }
    setzeGeheimspeicher(nullptr);
}

} // namespace tz
