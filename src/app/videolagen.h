// Turnierlagen für die Prüfung der Videoausgabe, ohne Fenster: Ausgang ist
// druckDemo() (demodaten.h), jede Lage ändert sie, wie es im Betrieb durch
// Eingaben geschieht. Manche Lagen bauen auf einer vorherigen auf.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QString>

namespace tz {

// false mit Grund, wenn es die Lage nicht gibt oder sie sich nicht herstellen ließ.
bool stelleVideolage(Veranstaltung &v, const QString &name, const QDateTime &jetzt, QString *grund);

} // namespace tz
