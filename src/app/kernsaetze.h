// Meldungen des Kerns auf Englisch (docs/mehrsprachigkeit.md, Schritt 4).
#pragma once

#include <QString>

namespace tz {

// Erkennt einen fertigen deutschen Satz an seiner Vorlage (kern/satz.h) und
// setzt ihn mit der übersetzten Vorlage neu zusammen; die Werte darin (Runden,
// Tänze, Teilsätze) werden ebenso übersetzt. Unbekanntes bleibt, wie es ist.
// Nur auf englischer Oberfläche aufrufen; sonst kernText (anzeigenamen.h).
QString uebersetzeKernsatz(const QString &deutsch);

// Alle Vorlagen, für den Test auf Vollständigkeit.
QStringList kernvorlagen();

} // namespace tz
