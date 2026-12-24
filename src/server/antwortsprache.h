// Antworten an Monitor, Tablet und Digi-Verwaltung auf Englisch (docs/mehrsprachigkeit.md).
#pragma once

#include <QJsonObject>

namespace tz {

// Übersetzt eine fertige deutsche Antwort an festen Feldern: Runden, Tänze,
// Turniertitel, Zustände, Hinweise, Dezimalzeichen. Personen, Vereine und der
// Titel der Veranstaltung bleiben. Zustand und Anwesenheit kommen zusätzlich
// deutsch mit ("zustandDe", "anwesenheitDe"): die Seiten leiten daraus Farben ab.
QJsonObject englischeAntwort(const QJsonObject &deutsch);

} // namespace tz
