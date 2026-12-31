// Testmodus: Beginnt der Name der Veranstaltung mit „Test:“, bietet der
// das Programm Hilfen zum schnellen Durchspielen an: Teststarter anlegen (Startliste)
// und offene Wertungen einer Runde zufällig ausfüllen (geführter Ablauf).
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <string>
#include <string_view>

namespace tz {

// Titel beginnt mit „Test:“ (Groß-/Kleinschreibung und Leerzeichen davor egal).
bool istTestveranstaltung(const Veranstaltung &v);
bool istTesttitel(std::string_view titel);
// Titel mit bzw. ohne „Test:“ am Anfang, ohne Leerzeichen am Rand. Ein vorhandenes „Test:“ wird nicht verdoppelt.
std::string titelMitTest(std::string_view titel);
std::string titelOhneTest(std::string_view titel);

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

// Zahl der Weiterkommenden, die der Testmodus nach der AJS-Runde `ri` ansetzt:
// Vorschlag des Ablaufs, sonst die üblichen Feldgrößen (24, 12, Finale).
int ajsTestziel(const Turnier &t, int ri, const Regelwerk &regeln);
// Lassen die Wertungen der Runde `ri` eine zulässige Zahl von Weiterkommenden zu?
// Bei Gleichstand am Schnitt manchmal nicht; dann würfelt der Testmodus neu.
bool testrundeHatSchnitt(const Turnier &t, int ri, const Regelwerk &regeln);

// Welche Starter das Turnier braucht: aus `teilnehmer` der Wettbewerbsart in der
// Regeldatei (Schema 2). Kennt die Regeldatei die Art nicht (z. B. Import), nach
// dem Namen: Formation/Mannschaft/Team/Gruppe → Team, Solo → Einzel, sonst Paar.
// („Einzel“ heißt in der TSO der Wettbewerb einzelner Paare, also Paar.)
StarterArt starterartDesTurniers(const Turnier &t, const Regelwerk &regeln);

// Legt `anzahl` erfundene Starter der Art `art` in der zentralen Starterliste an und meldet sie
// im Turnier `turnierIndex` (Startnummern wie bei jeder Meldung, Anwesenheit
// offen). Nachname bzw. Teamname „Test-<ID>“, dadurch eindeutig und erkennbar.
// Rückgabe: Zahl der angelegten Starter.
int legeTeststarterAn(Veranstaltung &v, int turnierIndex, int anzahl, StarterArt art);

} // namespace tz
