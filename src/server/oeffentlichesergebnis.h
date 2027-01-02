// Öffentliches Ergebnis eines Turniers für /api/turnier/<id>/ergebnis. Reine
// Funktion ohne HTTP; der Webserver liefert sie aus.
#pragma once

#include "kern/modell.h"

#include <QJsonObject>

namespace tz {

// Leer (vollstaendig = false), bis das Turnier abgeschlossen und die Endrunde
// vollständig gewertet ist.
// `englisch`: nur die Kurzzeichen der Tänze, den Rest übersetzt antwortsprache.h.
QJsonObject oeffentlichesErgebnis(const Veranstaltung &v, const Turnier &gefragt, bool englisch = false);

} // namespace tz
