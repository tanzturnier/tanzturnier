#include "netzanzeige.h"

#include "netzbetrieb.h" // Netzziel

namespace tz {

Handadresse zerlegeAdresse(const QString &eingabe, quint16 standardport)
{
    if (const qsizetype d = eingabe.lastIndexOf(QLatin1Char(':')); d > 0)
        return {eingabe.left(d), static_cast<quint16>(eingabe.mid(d + 1).toUInt())};
    return {eingabe, standardport};
}

QString suchschluessel(const Netzziel &z)
{
    return QStringLiteral("%1|%2|%3:%4").arg(z.kennung, z.hauptrechner, z.adresse).arg(z.port);
}

int suchvorwahl(const QStringList &schluessel, const QString &vorher)
{
    if (vorher.isEmpty())
        return schluessel.size() == 1 ? 0 : -1; // nur eine Veranstaltung: Vorwahl ist eindeutig
    return static_cast<int>(schluessel.lastIndexOf(vorher));
}

} // namespace tz
