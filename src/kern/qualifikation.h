// Qualifikation für die nächste Runde bei Gleichstand an der Grenze nach
// DTV-TSO F Teil I 6.5.1, 6.5.4.1 bis 6.5.4.5, 6.7.3 und Teil D 4.5.
//
// Ergänzt rundenablauf.* (dort: Rundenfolge, Regelfall nach 6.5.4.3/6.5.4.4)
// um eine Bewertung ALLER möglichen Schnitte: welche Paarzahl ist nach TSO
// Pflicht, zulässig, nur als Entscheidung der Turnierleitung (mit Begründung im
// Turnierbericht, Teil C 16.3.2) oder unzulässig. Die Auswahl trifft der
// Turnierleiter (Teil D 4.5.1/4.5.2); `pruefeSchnittwahl` prüft sie.
#pragma once

#include "kern/regelwerk.h"

#include "kern/rundenablauf.h"
#include "kern/vorrunde.h"

#include <string>
#include <vector>

namespace tz {

// Vorrundenergebnis aus fertigen Kreuzsummen (je Starter, Reihenfolge = Index).
Vorrundenergebnis ergebnisAusKreuzsummen(const std::vector<int> &kreuzsummen, int gewuenscht);

// Lage der ausgewerteten Runde für die Bewertung der Schnitte.
struct Schnittrahmen {
    int paareDerVorrunde = 0;        // Paare der ersten Runde des Turniers
    int getanzteZwischenrunden = 0;  // inklusive der gerade ausgewerteten, falls Zwischenrunde
    // 6.5.4.3: In der vorigen Runde gab es Platzgleichheit am Teiler; dann ist
    // die Hälfte-Regel 6.5.4.1 für diese Runde ausgesetzt.
    bool gleichstandAmTeilerVorher = false;
    // 6.5.4.5: Internationale Turniere, Einladungsturniere (auch mit
    // internationaler Beteiligung): der Turnierleiter wählt frei, Endrunde 3–7.
    bool auswahlDurchTurnierleiter = false;
    int meisterschaftsplaetze = 0;   // durchgereicht an bestimmeNaechsteRunde (6.5.6.1)
    // Sternchen (F I 4.2.4, 4.4.4): Paare im Turnier einschließlich der
    // gesetzten (für die Höchstzahl der Zwischenrunden, 6.5.1.1; 0 = wie
    // paareDerVorrunde) und Zahl der in die nächste Runde gesetzten Paare
    // (zählen bei der Hälfte-Regel 6.5.4.1 als Teilnehmer der nächsten Runde).
    int paareImTurnier = 0;
    int gesetzteFuerNaechsteRunde = 0;
    std::string turnierart; // Höchstzahl der Runden (6.5.1.2, Kombination)
    const Regelwerk *regeln = nullptr; // nur für Fundstellen in Begründungen
};

enum class Rundenziel { Zwischenrunde, Endrunde };

enum class Zulaessigkeit {
    Pflicht,          // TSO schreibt diesen Schnitt vor
    Zulaessig,        // TSO lässt ihn zu (z. B. „kann" in 6.5.4.4)
    Turnierleitung,   // TSO regelt den Fall nicht; Entscheidung des Turnierleiters mit Begründung
    Unzulaessig,
};

struct Schnittoption {
    int paare = 0;
    Rundenziel ziel = Rundenziel::Zwischenrunde;
    Zulaessigkeit zulaessigkeit = Zulaessigkeit::Unzulaessig;
    std::string begruendung; // mit TSO-Fundstelle
};

struct Schnittanalyse {
    std::vector<Schnittoption> optionen; // je möglichem Schnitt und Rundenziel
    int vorschlag = -1;                  // Index in `optionen`, -1 = keiner (Turnierleitung)
    NaechsteRunde basis;                 // Regelfall aus rundenablauf
    int maxZwischenrunden = 2;           // 6.5.1.1 für diese Paarzahl
};

// Höchstzahl der Zwischenrunden nach 6.5.1.1 aus runden.zwischenrundenHoechstens
// der Regeldatei (DTV: 2; ab 49 Paaren 3, ab 80 Paaren 4, ab 144 Paaren 5; bis 2026 ab 97 vier).
// `turnierart`: begrenzt zusätzlich nach runden.rundenHoechstens (6.5.1.2, Kombination zwei).
int hoechstzahlZwischenrunden(int paareDerVorrunde, const Regelwerk &regeln, const std::string &turnierart = {});

// Bewertet alle möglichen Schnitte (Vorrundenergebnis::moeglicheSchnitte).
// `teiler` = geplante Zielgröße der nächsten Runde (Runde::zuQualifizieren).
// Endrundengröße und Gleichstandsregeln aus `regeln.regeln.runden`.
Schnittanalyse analysiereSchnitte(const Vorrundenergebnis &ergebnis, int teiler,
                                  const Schnittrahmen &rahmen, const Regelwerk &regeln);

// Prüft die Wahl des Turnierleiters. Leer = in Ordnung. Sonst lesbare Gründe;
// `nurHinweis` sagt, dass sie die Wahl nicht verbieten (die Turnierleitung
// entscheidet mit Begründung im Turnierbericht).
std::vector<std::string> pruefeSchnittwahl(const Schnittanalyse &analyse, int paare,
                                           Rundenziel ziel, bool *nurHinweis = nullptr);

} // namespace tz
