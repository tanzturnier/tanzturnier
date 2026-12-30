// Öffnen abgegebener Wertungen durch die Chairperson (WDSF-Zertifizierung 1.1 bis 1.3).
#pragma once

#include "kern/modell.h"

#include <QString>

#include <functional>

class QWidget;

namespace tz {

// Darf die Wertung geändert werden? Gesperrte (kern/ablauf.h, wertungGesperrt) erst nach dem
// Kennwort der Chairperson. Es gilt für dieses Turnier zehn Minuten; das Öffnen steht im
// Turnierbericht. Bei DTV-Turnieren gibt es kein Kennwort: Ein am Gerät abgegebener Bogen öffnet sich
// nur für einen neu unterschriebenen Papierzettel, mit Begründung und Vermerk; sonst über „Korrektur …“ am Gerät.
bool chairFreigabe(QWidget *eltern, const Veranstaltung &v, Turnier &t, const Runde &r, int wertungsrichterId);
// Dasselbe ohne Blick auf die Runde: digital abgegebenen Bogen wieder öffnen.
bool chairFreigabe(QWidget *eltern, const Veranstaltung &v, Turnier &t);
void sperreChairFreigaben(); // z. B. andere Veranstaltung, neues Kennwort
// Setzen oder ändern (Ändern verlangt das bisherige). true: `v` geändert.
bool frageNeuesChairKennwort(QWidget *eltern, Veranstaltung &v);
// Für Prüfungen: ersetzt die Eingabe des Kennworts bzw. der Begründung (leerer Text = abgebrochen).
std::function<QString(const QString &frage)> &chairKennwortErsatz();

} // namespace tz
