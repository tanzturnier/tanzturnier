// Welche Videovorlage gilt und wie Änderungen aus dem Editor hineinkommen, ohne Oberfläche.
#pragma once

#include "videovorlage.h"

#include <functional>

namespace tz {

struct Turnier;

// Kennung der Vorlage für das Turnier (`t` darf fehlen), sonst `gewaehlt` der Veranstaltung; leer = Auslieferungszustand.
QString geltendeVideovorlage(const Turnier *t, const QString &gewaehlt, const std::function<bool(const QString &)> &kennt);

// Was im Editor von `anfang` zu `ergebnis` geändert, angelegt oder gelöscht wurde, auf `jetzt` angewandt:
// Was inzwischen von einem anderen Arbeitsplatz kam, bleibt.
QList<Videovorlage> mitAenderungen(QList<Videovorlage> jetzt, const QList<Videovorlage> &anfang, const QList<Videovorlage> &ergebnis);

} // namespace tz
