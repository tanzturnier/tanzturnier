// Eingetragene Lizenz dieses Rechners (QSettings, nicht in der Veranstaltungsdatei)
// und die beim Bau eingebauten Geheimnisse.
#pragma once

#include "lizenz/lizenz.h"

namespace tz {

const QList<QByteArray> &eingebauteLizenzgeheimnisse(); // leer: Bau ohne Geheimnis

struct GespeicherteLizenz {
    QString inhaber;
    QString schluessel;
};
GespeicherteLizenz gespeicherteLizenz();
void speichereLizenz(const QString &inhaber, const QString &schluessel); // Schlüssel leer = austragen

// Prüfstelle für alles, was eine Lizenz braucht:
//   if (!eingetrageneLizenz(turniertag).erlaubt(Lizenzmodul::Dtv)) …
// Maßgeblich ist der Tag des Turniers, nicht der des Versands: Ergebnisse eines
// Turniers aus der Laufzeit lassen sich auch nach dem Ablauf noch melden.
Lizenzpruefung eingetrageneLizenz(const QDate &tag = QDate::currentDate());

} // namespace tz
