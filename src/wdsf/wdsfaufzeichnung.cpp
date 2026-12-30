#include "wdsfaufzeichnung.h"

#include "abgleich/antwortaufzeichnung.h"

#include <algorithm>

namespace tz {

QString wdsfAntwortOrdner()
{
    return antwortOrdner(QStringLiteral("wdsf"));
}

bool wdsfAntwortAufzeichenbar(const QString &pfad, const QUrlQuery &filter, int httpCode)
{
    if (httpCode <= 0) // keine Antwort
        return false;
    if (httpCode >= 400)
        return true;
    if (pfad == QLatin1String("/person/export") || pfad == QLatin1String("/couple/export"))
        return false;
    if (pfad != QLatin1String("/person") && pfad != QLatin1String("/couple"))
        return true;
    // Land, Altersgruppe oder Lizenzart grenzen kaum ein, über alle Seiten bleibt es eine Gesamtliste.
    const auto eng = {"name", "min", "nameOrMin"};
    return std::any_of(eng.begin(), eng.end(), [&](const char *f) { return !filter.queryItemValue(QLatin1String(f)).isEmpty(); });
}

QString wdsfAntwortBezeichnung(const QString &pfad, const QUrlQuery &filter)
{
    QString name = pfad;
    for (const char *f : {"competitionId", "GroupId", "ageGroup", "discipline", "division", "form", "gender", "Page", "page"})
        if (const QString w = filter.queryItemValue(QLatin1String(f), QUrl::FullyDecoded); !w.isEmpty())
            name += QLatin1Char('-') + QLatin1String(f) + QLatin1Char('-') + w;
    return name;
}

} // namespace tz
