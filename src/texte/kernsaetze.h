// Meldungen des Kerns auf Englisch (docs/mehrsprachigkeit.md, Schritt 4), für
// Oberfläche, Server und Druck. Hängt nicht an der Sprache der Oberfläche: wer
// aufruft, will Englisch. Die Übersetzung (":/i18n/tanzturnier_en.qm") steckt in
// dieser Bibliothek; fehlt sie, bleiben die Sätze deutsch.
#pragma once

#include <QString>

namespace tz {

// Erkennt einen fertigen deutschen Satz an seiner Vorlage (kern/satz.h) und
// setzt ihn mit der übersetzten Vorlage neu zusammen; die Werte darin (Runden,
// Tänze, Teilsätze) werden ebenso übersetzt. Unbekanntes bleibt, wie es ist.
// In der Oberfläche kernText aufrufen (app/anzeigenamen.h).
QString uebersetzeKernsatz(const QString &deutsch);

// Alle Vorlagen, für den Test auf Vollständigkeit.
QStringList kernvorlagen();

} // namespace tz
