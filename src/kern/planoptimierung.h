// Leerlauf im Zeitplan verringern (docs/zeitplan.md, „Regeln prüfen und
// optimieren“). Liefert einen Vorschlag für einen Tag, ändert selbst nichts.
//
// Umgeordnet werden die Blöcke innerhalb ihrer Fläche, sodass die Pause des
// einen Turniers mit Runden anderer gefüllt ist. Fläche, Tag, Beginn und Dauern
// bleiben. Blöcke „Pause“ und „Umziehpause“ ohne eigene Uhrzeit fallen weg und
// entstehen dort neu, wo sie noch nötig sind. Eine Siegerehrung direkt nach dem
// Finale bleibt dort.
//
// Eingehalten werden die Pausen zwischen den Runden, die Umziehpause (auch für
// Paare, die in Standard und Latein starten), Schutzzeiten und Ankündigungen.
// Formationsturniere JMC bleiben beieinander (TSO I 16.2), außer der heutige Plan schachtelt sie schon.
// Eine eingetragene Uhrzeit („nicht vor“) gilt in beide Richtungen: Der Block
// beginnt nie früher und möglichst auch nicht später.
#pragma once

#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

struct Flaechenvergleich {
    int flaecheId = 0;
    std::string endeVorher, endeNachher;      // ISO 8601
    int leerlaufVorher = 0, leerlaufNachher = 0; // Minuten ohne Programm zwischen Beginn und Ende
};
struct Zeitverschiebung {
    int positionId = 0;
    std::string soll;           // "HH:MM", eingetragene Uhrzeit
    int spaeterVorher = 0, spaeterNachher = 0; // Minuten; 0 = eingehalten
};
// Leerlauf direkt vor einer eingetragenen Uhrzeit: Mehr geht nur, wenn jemand
// diese Uhrzeit ändert.
struct Wartezeit {
    int positionId = 0;
    std::string uhrzeit; // "HH:MM"
    int minuten = 0;
};
struct Planoptimierung {
    bool besser = false;
    std::string grund;          // warum nicht (deutsch); leer, wenn besser
    Zeitplan plan;              // nur, wenn besser
    std::vector<Flaechenvergleich> flaechen;
    std::vector<Zeitverschiebung> feste; // eingetragene Uhrzeiten, die vorher oder nachher nicht stimmen
    std::vector<Wartezeit> warten;       // ab 5 Minuten; im Vorschlag, ohne Vorschlag im heutigen Plan
};
// Gleiche Eingabe, gleiches Ergebnis (fester Startwert der Suche).
Planoptimierung optimiereZeitplan(const Veranstaltung &v, const std::string &tag);

} // namespace tz
