// Zeitplan für das Online-Tool (Phase 2, Beschreibung der Schnittstelle:
// docs/online-tool.md). Reine Funktion: der ganze öffentliche Zeitplan mit dem
// Stand jedes Blocks, dieselbe Rechnung wie die Displays (kern/programm.h).
//
// Ohne Prognose: Das Online-Tool rechnet selbst weiter. So ändert sich der
// Inhalt nur, wenn wirklich etwas passiert, nicht mit jeder Minute.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>
#include <QString>

namespace tz {

inline constexpr int kOnlinePlanVersion = 1;

// Leer, solange nichts veröffentlicht ist. `jetzt` ISO 8601, Ortszeit.
QJsonObject onlinePlan(const Veranstaltung &v, const QString &jetzt);

} // namespace tz
