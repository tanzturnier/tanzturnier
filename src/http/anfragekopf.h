// Zerlegt den Kopf einer HTTP-Anfrage (intern, httpserver.h). Ohne Socket, damit
// auch kaputte Anfragen einzeln prüfbar sind.
#pragma once

#include "http/httpserver.h"

#include <QByteArrayView>

#include <optional>

namespace tz {

bool istKopfname(QByteArrayView s);
bool istKopfwert(QByteArrayView s); // Tabulator ist erlaubt, andere Steuerzeichen nicht
bool gleicherKopfname(QByteArrayView a, QByteArrayView b);

struct Anfragekopf {
    HttpMethode methode = HttpMethode::Get;
    QStringList pfad; // Abschnitte, einzeln entschlüsselt
    QUrlQuery query;
    HttpKoepfe koepfe;
    qsizetype rumpfLaenge = 0;
    bool verlaengert = false; // „Expect: 100-continue“
    bool offenHalten = true;
};

// `kopf`: von der Anfragezeile bis vor die Leerzeile. Liefert den Fehlerstatus; dann gilt `aus` nicht.
std::optional<HttpStatus> zerlegeAnfragekopf(const QByteArray &kopf, qsizetype rumpfGrenze, Anfragekopf &aus);

} // namespace tz
