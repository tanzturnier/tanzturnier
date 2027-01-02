// Vorläufige Sperre eines Starters (kern/paarsperre.h): Rückfrage in Worten und Abgleich eines Turniers, ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QString>
#include <QStringList>

#include <string>

namespace tz {

// Text der Rückfrage vor dem Sperren bzw. vor dem Aufheben der Sperre.
QString sperrRueckfrage(const Veranstaltung &v, int starterId, bool sperren);

// Trägt die geänderte Sperre im Turnier `index` nach, in dem der Starter gemeldet ist, und liefert, was der Nutzer
// dazu wissen muss. `bearbeitetVon`: Rechner, an dem das Turnier gerade offen ist; dann bleibt es hier unverändert.
QStringList sperreImTurnier(Veranstaltung &v, int index, int starterId, bool sperren, const std::string &zeit,
                            const QString &bearbeitetVon);

} // namespace tz
