// Digitale Wertung gegen das Modell des Turnierrechners halten, ohne Oberfläche: Welche Runde
// gerade gewertet wird, ob ein Bogen kommen darf und ob er zur Korrektur zurück darf.
#pragma once

#include "kern/modell.h"
#include "server/digidienst.h"

#include <QString>

namespace tz {

// Laufende Runde des Turniers, wenn sie gerade gewertet wird; sonst nullptr.
const Runde *gewerteteRunde(const Veranstaltung &v, int turnierId, int rundenIndex);
Runde *gewerteteRunde(Veranstaltung &v, int turnierId, int rundenIndex);

// Warum der Bogen des Wertungsrichters nicht angenommen wird; leer = er darf kommen.
QString digiAbgabeHindernis(const Veranstaltung &v, const DigiFreigabe &f, int wertungsrichterId);

// Steht der abgegebene Bogen unverändert im Modell? Nur dann geht er zur Korrektur ans Gerät zurück.
bool bogenUnveraendertImModell(const Veranstaltung &v, const DigiBogen &b);

} // namespace tz
