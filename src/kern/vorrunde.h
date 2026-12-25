// Auswertung von Vor- und Zwischenrunden: Kreuze zählen, Schnitt bestimmen.
#pragma once

#include <vector>

namespace tz {

struct Vorrundenergebnis {
    std::vector<int> kreuze;       // Summe je Starter
    std::vector<int> reihenfolge;  // Starter-Indizes, meiste Kreuze zuerst
    // Anzahlen, bei denen der Schnitt keine Kreuzgleichheit trennt (aufsteigend).
    std::vector<int> moeglicheSchnitte;
    int abwesend = 0; // so viele am Ende der Reihenfolge traten gar nicht an: platziert, aber nie über den Schnitt
    // Disqualifizierte (C 19.1): nicht in `reihenfolge`, nur für die Anzeige.
    std::vector<int> ausgeschlossen;
    // Kein „Vorschlag“ hier: wer weiterkommt, bestimmt bestimmeNaechsteRunde
    // (6.5.4.3: bei Gleichstand am Teiler alle Gleichplatzierten) bzw. die
    // Schnittanalyse (kern/qualifikation.h).
};

// kreuze[tanz][starter][wertungsrichter], 1 = Kreuz. `gewuenscht` wird nicht
// mehr ausgewertet (nur für bestehende Aufrufe beibehalten).
Vorrundenergebnis werteVorrunde(const std::vector<std::vector<std::vector<int>>> &kreuze,
                                int gewuenscht);

} // namespace tz
