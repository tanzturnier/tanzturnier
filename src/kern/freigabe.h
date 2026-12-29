// Was von einem Turnier nach außen darf (HTML-Export, TV-/Grafik-Export).
// Die Regeln stehen nur hier: Der Saal erfährt es zuerst.
//
// - Kreuze einer Runde erst, wenn die Folgerunde angelegt ist.
// - Das Endergebnis erst mit „Turnier abschließen“ (nach der Siegerehrung).
//   Vorher sieht eine fertig gewertete Endrunde aus wie eine laufende.
// - Kleines und Großes Finale gelten zusammen als eine offene Runde.
//
// Saalmonitor und Videoausgabe haben eigene Regeln (docs/saalmonitor.md,
// docs/videoausgabe.md): dort wird einzeln von Hand oder nach Ablaufschritt gezeigt.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"
#include "kern/regelwerk.h"
#include "kern/stammdaten.h"

#include <vector>

namespace tz {

struct Freigabestand {
    Turnierzustand zustand = Turnierzustand::NichtBegonnen;
    bool ergebnisFertig = false;     // Endrunde auswertbar und das Ergebnis freigegeben
    bool wartetAufAbschluss = false; // das Ergebnis erscheint erst mit dem Abschluss
    int laufend = -1;                // Index der noch nicht entschiedenen letzten Runde; bei Kleinem und Großem Finale das erste
};

// `erstNachAbschluss` false: Endergebnis schon mit der ausgewerteten Endrunde.
Freigabestand freigabestand(const Turnier &t, bool erstNachAbschluss = true);

// Ist die Runde `ri` entschieden, dürfen ihre Kreuze also hinaus?
bool rundeEntschieden(const Turnier &t, const Freigabestand &s, int ri);

// Startnummern der offenen Runden ab `laufend`, jede einmal; leer bei -1.
std::vector<int> nochImTurnier(const Turnier &t, int laufend);

// Zwischenstand bei offener Runde `laufend`: wie gesamtergebnisImTurnier, aber
// die offene Runde zählt nur als Teilnehmerliste (alle gleichauf), damit die
// Ausgeschiedenen früherer Runden die richtigen Plätze bekommen
// (gesamtergebnisImTurnier lässt eine nicht auswertbare Endrunde weg und
// würde ihre Paare nach den Kreuzen der Vorrunde platzieren). Die Plätze von
// nochImTurnier() sind Platzhalter und dürfen nicht gezeigt werden.
Gesamtergebnis zwischenergebnis(const Turnier &t, int laufend, const Regelwerk &regeln);

} // namespace tz
