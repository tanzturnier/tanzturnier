// Eingabe von Hand nach jedem Tanz und Kreuzsummen je Wertungsrichter: was
// übernommen ist, was noch fehlt und die Zwischenrechnung für die Maske
// (docs/eingabemasken.md). Ohne Oberfläche.
#pragma once

#include "kern/auswertung.h"
#include "kern/modell.h"

#include <vector>

namespace tz {

// --- Eingabe nach jedem Tanz ---------------------------------------------------

// Zustand eines Zettels für einen Tanz; dieselben Maßstäbe wie zettelzustand für den ganzen Zettel.
// Kreuzrunde: übernommen (für diesen Tanz oder als ganzer Zettel). Platzierungsrunde: folgt aus den Plätzen.
Zettelzustand tanzzettelzustand(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz);
// Alle Wertungsrichter des Tanzes zusammen: Offen, solange einer fehlt; sonst der schlechteste.
Zettelzustand tanzzustand(const Turnier &t, const Runde &r, int tanz);
// Kreuzrunde: Tanzzettel übernehmen. Mit dem letzten Tanz gilt der ganze Zettel als erfasst.
void uebernehmeTanzzettel(const Turnier &t, Runde &r, int wertungsrichterId, int tanz);

// Kreuze eines Zettels bei Startern, die in dem Tanz nicht mehr tanzen; sie zählen im Ergebnis nicht. Ohne Disqualifizierte:
// Die haben getanzt. `ganzeRunde`: nur, wer gar nicht antritt. Fällt jemand erst später aus, war das Kreuz richtig.
struct Ausfallkreuz {
    int tanz = 0, starter = 0; // Index in startnummern
};
std::vector<Ausfallkreuz> ausfallkreuze(const Turnier &t, const Runde &r, int wertungsrichterId, bool ganzeRunde = false);

// WDSF: Ein Wertungsrichter hat ein Paar angekreuzt, das dort nicht getanzt hat, und der Zettel ist schon abgegeben. Die
// Chairperson lässt ihn ein anderes Paar nennen, das Kreuz wandert dorthin (Rückmeldung aus der Praxis, annahmen.h WDSF-K1).
// Beim DTV darf niemand zum Ändern auffordern (TSO D 4.6, 5.7), dort gibt es das nicht.
struct Kreuztausch {
    int tanz = 0;          // Index in den Tänzen der Runde
    int von = 0, nach = 0; // Startnummern
};
// Kreuze abgegebener Zettel, die sich umsetzen lassen; leer, wo es die Möglichkeit nicht gibt.
std::vector<Ausfallkreuz> umsetzbareKreuze(const Turnier &t, const Runde &r, int wertungsrichterId);
// Wer das Kreuz bekommen kann: tanzt dort und hat von diesem Wertungsrichter noch keins.
std::vector<int> kreuzempfaenger(const Turnier &t, const Runde &r, int wertungsrichterId, int tanz);
// Alle oder keins, mit Vermerk im Turnierbericht, auch vor dem Ende der Runde. Leer: umgesetzt, sonst der Grund.
std::string setzeKreuzeUm(const Veranstaltung &v, Turnier &t, int rundenIndex, int wertungsrichterId, const std::vector<Kreuztausch> &tausch,
                          const std::string &angeordnetVon, const std::string &jetzt);

// --- Kreuzsummen je Wertungsrichter --------------------------------------------

int zettelsumme(const Runde &r, int wertungsrichterId, int startnummer); // -1 = offen
void setzeZettelsumme(const Turnier &t, Runde &r, int wertungsrichterId, int startnummer, int summe); // -1 = leeren
bool summenzettelVoll(const Runde &r, int wertungsrichterId); // alle Felder
bool summenzettelErfasst(const Turnier &t, const Runde &r, int wertungsrichterId); // dazu: Summe stimmt oder ist bestätigt
// `kreuzsummen` aus den Zetteln aller Wertungsrichter der Runde; ein Paar bleibt offen, bis alle da sind.
// Ohne Eingabemaske::Summenzettel geschieht nichts. Läuft in normalisiere(Turnier &) mit.
void rechneZettelsummen(const Turnier &t, Runde &r);

// --- Zwischenrechnung der Platzierungsrunde -------------------------------------

struct Majoritaetszelle {
    int anzahl = 0;        // Wertungen auf diesem Platz oder besser
    int summe = 0;         // Summe dieser Plätze
    bool mitSumme = false; // gleiche Mehrheit wie ein anderes Paar: die Summe entscheidet
    bool entschieden = false; // Platz stand schon in einer Spalte davor fest
};
struct Tanzrechnung {
    std::vector<std::vector<Majoritaetszelle>> spalten; // [starter][platz 1..n]
    std::vector<double> plaetze;                        // je Starter, 0 = nie gestartet; leer, solange der Tanz nicht fehlerfrei vollständig ist
};
// Ausfälle und Lifts wie in der Auswertung. Fehlende Wertungen zählen nicht.
Tanzrechnung rechneTanz(const Turnier &t, const Runde &r, int tanz);

// --- Vorgabe ---------------------------------------------------------------------

// Offene Wertung ist nicht erlaubt, wo die TSO die verdeckte verlangt (vom DTV vergebene Turniere, Meisterschaften „GM“).
bool offeneWertungErlaubt(const Turnier &t, const Regelwerk &regeln);
// Maske für eine neu angelegte Runde: wie zuletzt in dieser Veranstaltung bei einer Runde derselben Art
// (gleiche Erfassung, gleiche Eingabeart); gab es keine, bleibt die bisherige.
Eingabemaske maskeWieZuletzt(const Veranstaltung &v, const Turnier &t, const Runde &r);

} // namespace tz
