// Testmodus: Beginnt der Name der Veranstaltung mit „Test:“, bietet der
// das Programm Hilfen zum schnellen Durchspielen an: Testpaare anlegen (Startliste)
// und offene Wertungen einer Runde zufällig ausfüllen (geführter Ablauf).
#pragma once

#include "kern/modell.h"

namespace tz {

// Titel beginnt mit „Test:“ (Groß-/Kleinschreibung und Leerzeichen davor egal).
bool istTestveranstaltung(const Veranstaltung &v);

// Füllt die offenen Wertungen der Runde `ri` regelkonform aus und vermerkt die
// Zettel als vollständig. Vorhandene Eingaben, Lifts und als vollständig
// vermerkte Kreuzzettel bleiben; ausgefallene Paare bekommen ab ihrem Ausfall nichts.
//  - Kreuzrunde: je Wertungsrichter und Tanz genau die Kreuzvorgabe
//    (bei Eingabeart::Kreuzsumme die Summen daraus)
//  - Endrunde: je Wertungsrichter und Tanz jeder Platz einmal
//  - AJS: Werte im zulässigen Raster, nur für zugeteilte Wertungsrichter
// Jedes Paar bekommt eine zufällige Stärke, um die die Wertungsrichter streuen:
// so ähneln die Ergebnisse echten Runden, statt sich fast überall zu gleichen.
// Rückgabe: Zahl der ergänzten Wertungen und neu vermerkten Zettel (0 = nichts war offen).
int fuelleRundeZufaellig(Turnier &t, int ri, unsigned startwert);

// Legt `anzahl` erfundene Paare in der zentralen Starterliste an und meldet sie
// im Turnier `turnierIndex` (Startnummern wie bei jeder Meldung, Anwesenheit
// offen). Nachname „Test-<ID>“, dadurch eindeutig und erkennbar.
// Rückgabe: Zahl der angelegten Paare.
int legeTestpaareAn(Veranstaltung &v, int turnierIndex, int anzahl);

} // namespace tz
