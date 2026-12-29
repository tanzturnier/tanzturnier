// Absolute Wertung mit Auswertung nach dem Skatingsystem („AJS 24“, bei der
// WDSF-Schnittstelle `onScaleSkating`). Reine Funktionen auf einfachen Typen.
//
// Anders als bei AJS 3.0 (kern/ajs.h) gibt es weder Toleranz noch Mittelwerte.
// Jeder Wertungsrichter gibt je Tanz ein bis vier Werte. Jeder Wert ist eine
// eigene Wertung:
//  - Auswahlrunde: je Wertungsrichter, Tanz und Wert so viele Kreuze, wie
//    verlangt sind, für die höchsten Werte. Gewertet wird die Kreuzsumme.
//  - Endrunde: je Wertungsrichter, Tanz und Wert Plätze 1..n. Alle Plätze eines
//    Tanzes zusammen ergeben nach den Regeln 5 bis 8 den Tanzplatz, danach
//    Regeln 9 bis 11.
//  - Alle Tänze zählen gleich viel. In Regel 11 zählen deshalb die Wertungen
//    eines Gruppentanzes (zwei Werte) doppelt, wenn es Solotänze (vier) gibt.
//
// Herleitung und Nachrechnung: docs/wdsf-ajs24.md.
//
// Werte in Hundertsteln wie überall bei AJS (9,1 = 910), -1 = offen. Starter
// werden über ihren Index angesprochen; ausgefallene Paare gibt der Aufrufer
// nicht mit herein.
#pragma once

#include "kern/skating.h"

#include <vector>

namespace tz {

// Gleiche Werte eines Wertungsrichters in einem Tanz und einer Komponente, je
// Gruppe die Starter (aufsteigend), höchster Wert zuerst. Im Finale nicht
// erlaubt, in der Auswahlrunde schon. Offene Werte zählen nicht.
std::vector<std::vector<int>> ajsGleicheWerte(const std::vector<int> &werte);

// Endrunde: Platz 1..n je Starter, höchster Wert = 1. Leer, solange ein Wert
// offen oder doppelt vergeben ist: es wird nie ein Platz geraten.
std::vector<int> ajsPlaetzeAusWerten(const std::vector<int> &werte);

// Auswahlrunde: die Kreuze eines Wertungsrichters in einem Tanz und einer Komponente.
struct AjsKreuze {
    std::vector<int> kreuze;     // je Starter 1 oder 0; leer, solange nicht `fertig`
    std::vector<int> sicher;     // über der Grenze
    std::vector<int> grenzgleich; // gleicher Wert an der Grenze, der Wertungsrichter muss wählen
    int zuWaehlen = 0;           // so viele der `grenzgleich` bekommen ein Kreuz
    bool fertig = false;         // alle Werte da und an der Grenze entschieden
};
// `verlangt`: Zahl der Kreuze. `gewaehlt`: Wahl des Wertungsrichters unter den
// Grenzgleichen. Sie gilt nur, wenn sie genau `zuWaehlen` davon nennt; eine Wahl
// aus einem früheren Stand der Werte zählt also nicht weiter.
AjsKreuze ajsKreuzeAusWerten(const std::vector<int> &werte, int verlangt, const std::vector<int> &gewaehlt = {});

// Wertungen [tanz][starter][wertung] so vervielfacht, dass jeder Tanz gleich
// viele hat. Ändert keinen Tanzplatz, nur das Gewicht der Tänze in Regel 11.
std::vector<TanzWertungen> ajsGleichesGewicht(const std::vector<TanzWertungen> &plaetze);

// Endrunde aus den Plätzen [tanz][starter][wertung], Regeln 5 bis 11.
Endergebnis werteAjsSkating(const std::vector<TanzWertungen> &plaetze);

} // namespace tz
