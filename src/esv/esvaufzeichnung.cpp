#include "esvaufzeichnung.h"

#include "abgleich/antwortaufzeichnung.h"

namespace tz {

QString esvAntwortOrdner()
{
    return antwortOrdner(QStringLiteral("esv"));
}

bool esvAntwortAufzeichenbar(const QString &pfad, int httpCode)
{
    if (httpCode <= 0) // keine Antwort
        return false;
    const bool gesamtliste = pfad == QLatin1String("/funktionaere") || pfad.startsWith(QLatin1String("/funktionaere/"))
                             || pfad.startsWith(QLatin1String("/startliste/wettbewerbsart/"));
    return !gesamtliste || httpCode >= 400;
}

} // namespace tz
