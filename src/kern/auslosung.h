// Auslosung der Gruppen (Heats) einer Runde je Tanz (TSO F I 6.5.3: die
// Gruppeneinteilung wird je Tanz ausgelost).
// Deterministisch über einen Startwert mit eigenem Zufallsgenerator, damit
// das Ergebnis auf allen Plattformen und Standardbibliotheken gleich ist.
#pragma once

#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <cstdint>
#include <string>
#include <vector>

namespace tz {

// Kleiner Zufallsgenerator (SplitMix64), feste Breite, plattformunabhängig.
class Zufall
{
public:
    explicit Zufall(std::uint64_t startwert) : m_zustand(startwert) {}
    std::uint64_t naechste();
    // Gleichverteilt in [0, grenze), ohne Modulo-Verzerrung; grenze >= 1.
    std::uint64_t unter(std::uint64_t grenze);

private:
    std::uint64_t m_zustand;
};

// Ergebnis: gruppen[tanz][gruppe] = Startnummern, je Gruppe aufsteigend sortiert.
// Gruppengrößen unterscheiden sich um höchstens 1, die größeren Gruppen zuerst.
// Mehr Gruppen als Paare werden auf die Paarzahl begrenzt (keine leeren Gruppen),
// weniger als 1 Gruppe gilt als 1. Bei `jeTanzNeu = false` gilt die Einteilung
// des ersten Tanzes für alle Tänze.
using Auslosung = std::vector<std::vector<std::vector<int>>>;
// Paare der Runde ohne die vor ihr zurückgezogenen: Nur sie werden gelost.
std::vector<int> antretendePaare(const Runde &r);
Auslosung loseGruppen(const std::vector<int> &startnummern, int taenze, int gruppen,
                      std::uint64_t startwert, bool jeTanzNeu = true);

// Feste Gruppen nach Startnummer: die niedrigsten Nummern in Gruppe 1 und so fort, in allen Tänzen gleich.
Auslosung festeGruppen(std::vector<int> startnummern, int taenze, int gruppen);
// Gewählte Losart des Turniers. Feste Gruppen nach Startnummer gibt es bei der WDSF (Zertifizierung 5.3)
// und beim DTV (Anforderungen 2014, 1.2), nicht bei der TAF; steht das dort nach einem Verbandswechsel noch da, gilt je Tanz neu.
Losart losartDesTurniers(const Turnier &t);
// Dasselbe für eine Runde: Ohne ausdrückliche Wahl gilt bei der WDSF vor der 96er-Runde eine
// Auslosung für alle Tänze, außer bei Meisterschaften, Cups und Grand Slams (Rules C.2.8.2, E.8.1.5).
// Größe der Runde nach der Rundenfolge: Zielzahl der Runde davor samt Freilosen. Durch Gleichstand tanzen mehr,
// eine 48er- oder 96er-Runde bleibt es (WDSF Rules E.8.1).
int planmaessigePaare(const Turnier &t, const Runde &r);
Losart losartDerRunde(const Turnier &t, const Runde &r, const Regelwerk &regeln);
// Lost die antretenden Paare der Runde aus und trägt Herkunft, Startwert und Zeitpunkt ein.
void loseRunde(const Turnier &t, Runde &r, Losart art, int gruppen, std::uint64_t startwert, const std::string &zeitpunkt);
// Je Gruppe aufsteigend nach Startnummer (WDSF-Zertifizierung 3.2, 7.8). Startfolgen (Gruppen zu einer Nummer) bleiben.
void sortiereGruppen(Auslosung &a);

// --- Gespeicherte Auslosung einer Runde (Runde::auslosung) -------------------

// Liegt eine Auslosung vor (egal ob passend)?
bool hatAuslosung(const Runde &r);

// Prüft eine Einteilung gegen das Starterfeld: genau `taenze` Tänze, je Tanz
// jede Startnummer genau einmal, keine fremden Nummern, keine leeren Gruppen.
// Leer = passt; sonst verständliche Hinweise ("Tanz 2: Nr. 14 fehlt").
// `taenzeNamen` (optional) ersetzt "Tanz 2" durch den Namen.
std::vector<std::string> pruefeAuslosung(const Auslosung &a, const std::vector<int> &startnummern, int taenze,
                                         const std::vector<std::string> &taenzeNamen = {});

// Passt die gespeicherte Auslosung zum aktuellen Starterfeld der Runde?
// (false auch, wenn keine vorliegt.)
bool auslosungPasst(const Turnier &t, const Runde &r);

// Anpassen an ein geändertes Starterfeld: entfallene Nummern streichen,
// fehlende hinten anhängen (je Tanz in die jeweils kleinste Gruppe, bei
// gleicher Größe die letzte), leer gewordene Gruppen entfallen. Die Tanzzahl
// wird auf `taenze` gebracht (fehlende Tänze übernehmen die Einteilung des
// ersten).
Auslosung passeAuslosungAn(const Auslosung &a, const std::vector<int> &startnummern, int taenze);

// Externe Auslosung lesen: je Zeile eine Gruppe bzw. eine Startposition,
// Startnummern durch Leerzeichen, Komma, Semikolon oder Tabulator getrennt;
// leere Zeilen werden übersprungen. Fehler (z. B. "Zeile 3: „1a“ ist keine
// Startnummer") in `fehler`, dann ist das Ergebnis unbrauchbar.
std::vector<std::vector<int>> leseGruppenZeilen(const std::vector<std::string> &zeilen,
                                                std::vector<std::string> *fehler);

// Baut aus gelesenen Gruppen eine Auslosung: alleGleich = eine Einteilung für
// alle `taenze` Tänze (nur jeTanz[0] wird genutzt), sonst je Tanz eine.
Auslosung baueAuslosung(const std::vector<std::vector<std::vector<int>>> &jeTanz, int taenze, bool alleGleich);

} // namespace tz
