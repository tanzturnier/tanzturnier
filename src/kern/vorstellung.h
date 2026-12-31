// Vorstellung der Paare für die Moderation: welche Paare in welcher
// Reihenfolge vorgestellt werden. Eine Herleitung für die Tablet-Seite der
// Turnierleitung (Reiter „Vorstellung“, server/leitungsdaten.cpp) und die
// gedruckte Vorstellungsliste (druck).
#pragma once

#include "kern/modell.h"

#include <vector>

namespace tz {

struct Vorstellung {
    int rundenIndex = -1;           // Runde, deren Paare vorgestellt werden; -1 = keine (alle Startenden)
    bool endrunde = false;          // Grundlage ist eine Endrunde
    bool aufrufreihenfolge = false; // Reihenfolge aus der ausgelosten Startreihenfolge, sonst nach Startnummer
    std::vector<int> startnummern;
};

// `rundenIndex` >= 0: die antretenden Paare dieser angelegten Runde (ohne vorher Ausgefallene und
// Disqualifizierte; ungültig: leer).
// `rundenIndex` < 0: die Paare der Endrunde, wenn eine mit Paaren angelegt ist, sonst
// alle startenden Meldungen (nicht abgemeldet, nicht als fehlend vermerkt).
// Reihenfolge: nach Startnummer; ist für die Runde eine passende
// Startreihenfolge gespeichert (Einzelauftritte: je Position eine
// Startnummer), deren Reihenfolge im ersten Tanz. Gruppen ändern die
// Reihenfolge nicht.
Vorstellung vorstellung(const Turnier &t, int rundenIndex = -1);

} // namespace tz
