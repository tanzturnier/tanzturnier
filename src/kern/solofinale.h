#pragma once

// Finale mit Solotänzen unter Skating („Revised Format“ der WDSF, seit
// 2026-12-26). Regeldatei: `regeln.solofinale`.
// Belegt: Competition System Overview 2026 (zwei Solotänze, auf jeden folgt
// derselbe Tanz in der Gruppe), Chairperson's Reference Handbook 1.8/1.9
// (Solo und Gruppe eines Tanzes sind eine Wertung; wer das Solo abbricht, ist in
// diesem Tanz Letzter) und 3.1. An der Rechnung ändert sich dadurch nichts.
// Bei absoluter Wertung (AJS) stehen die Solotänze in Runde::ajs.tanzarten, dort
// entfällt der Gruppentanz nach dem Solo.
//
// Startfolge der Solotänze: je Solotanz eigens gelost, in Runde::auslosung. Ein
// Solotanz hat dort Gruppen zu je einer Startnummer, ein Gruppentanz eine Gruppe
// mit allen (Bedeutung wie bei Formationen, kern/modell.h).
//
// Duell-Finale (Rules E.8.2.3 „Dual format“, letzte Station der Grand Slams in
// Schanghai): sechs Paare, je Tanz drei Heats mit zwei Paaren, in fünf Tänzen
// trifft jedes Paar einmal auf jedes andere. Keine Solo- und Gruppentänze,
// gerechnet wie ein Gruppentanz. Quellen und Annahmen: docs/wdsf-ajs24.md, Abschnitt 7.
#include "kern/modell.h"
#include "kern/regelwerk.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace tz {

// Sieht die Regeldatei für dieses Turnier Solotänze im Finale vor? (Turnierform und Startgruppe)
bool solofinaleVorgesehen(const Turnier &t, const Regelwerk &regeln);
// Kann die Runde Solotänze haben? Nur ein Paar-, Solo-, Duo- oder Triofinale mit
// Plätzen oder absoluter Wertung.
bool solofinaleMoeglich(const Turnier &t, int ri, const Regelwerk &regeln);
// Übliche Solotänze zur Turnierart, soweit das Turnier sie tanzt.
std::vector<std::string> solotaenzeVorgabe(const Turnier &t, const Regelwerk &regeln);
// Belegt ein Finale nach Skating mit Solotänzen und Tanzfolge der Liste vor.
void belegeSolofinaleVor(const Turnier &t, Runde &r, const Regelwerk &regeln);
// Kalenderjahr der Liste, wenn das Turnier (`datum`, JJJJ-MM-TT) in einem anderen Jahr stattfindet, sonst 0.
int solotaenzeAusJahr(const Regelwerk &regeln, const std::string &datum);
// Legt sie an der Runde fest (Reihenfolge wie in der Runde); leer = keine. Eine
// Startfolge der Solotänze entfällt, sobald sich die Auswahl ändert.
bool setzeSolotaenze(Turnier &t, int ri, const std::vector<std::string> &taenze, const Regelwerk &regeln, std::string *fehler = nullptr);
// Grand Slams: Tanzfolge und Solotänze eines Ortes (`regeln.solofinale.orte`) für dieses
// Turnier; leere Folge = der Ort führt Turnierform oder Turnierart nicht.
struct Solofolge {
    std::string ort;
    std::vector<std::string> taenze; // Tanzfolge des Finales
    std::vector<std::string> solo;   // davon der zweite und der vierte Tanz
    bool duell = false;              // Duell-Finale, ohne Solotänze
};
std::vector<Solofolge> solofolgenDerOrte(const Turnier &t, const Regelwerk &regeln);
// Stelle in `folgen`, deren Ort zu `ort` (Turnierstätte, auch „Stuttgart-Vaihingen“ oder „Rome“) passt; -1 = keiner.
int solofolgeFuerOrt(const std::vector<Solofolge> &folgen, const std::string &ort);
// Übernimmt Tanzfolge und Solotänze, solange in der Runde nichts erfasst ist.
bool setzeSolofolge(Turnier &t, int ri, const Solofolge &folge, const Regelwerk &regeln, std::string *fehler = nullptr);
// Finale mit absoluter Wertung: Tanzfolge und Solotänze nach finaleTanzfolge und der
// Liste der Solotänze (2026: Latein Cha-Cha-Cha, Samba solo, Rumba, Paso Doble solo,
// Jive). Eine schon geänderte Tanzfolge bleibt.
void belegeAjsFinaltaenzeVor(const Turnier &t, Runde &r, const Regelwerk &regeln);
// Solotanz unter Skating, auf den derselbe Tanz in der Gruppe folgt?
bool istSolotanz(const Turnier &t, const Runde &r, int tanz);
// Solo getanzt, gleich nach welchem Wertungssystem?
bool istSoloauftritt(const Turnier &t, const Runde &r, int tanz);
bool hatSolotaenze(const Turnier &t, const Runde &r);
// Auftritte der Runde in Reihenfolge: Tanz und ob er solo getanzt wird.
std::vector<std::pair<std::string, bool>> auftritteDerRunde(const Turnier &t, const Runde &r);

// Lost die Startfolge jedes Solotanzes für sich.
void loseSolofolgen(const Turnier &t, Runde &r, std::uint64_t startwert, const std::string &zeitpunkt);
// Von Hand: je Solotanz (in Reihenfolge der Runde) alle antretenden Paare; sonst false.
bool setzeSolofolgen(const Turnier &t, Runde &r, const std::vector<std::vector<int>> &folgen, const std::string &zeitpunkt);
// Startfolge eines Solotanzes ohne Paare, die ihn nicht mehr tanzen; leer ohne passende Losung.
std::vector<int> solofolge(const Turnier &t, const Runde &r, int tanz);
bool solofolgenGelost(const Turnier &t, const Runde &r);

// Wird die Runde als Duell-Finale getanzt? Festgelegt mit setzeSolofolge.
bool istDuellfinale(const Runde &r);
// Lost, wer in welchem Tanz auf wen trifft. Wer vor dem Finale zurückgezogen hat, fehlt, sein Gegner tanzt dann allein.
void loseDuelle(const Turnier &t, Runde &r, std::uint64_t startwert, const std::string &zeitpunkt);
// Was an einer Einteilung kein Duell-Finale ist (mehr als zwei Paare je Heat, Begegnung doppelt); leer = in Ordnung.
std::string duellHindernis(const std::vector<std::vector<std::vector<int>>> &gruppen);
bool duelleGelost(const Turnier &t, const Runde &r);

// passeAuslosungAn für die gespeicherte Auslosung der Runde: In einem Solotanz kommen
// neue Paare einzeln ans Ende, sonst in die kleinste Gruppe.
void passeRundenauslosungAn(const Turnier &t, Runde &r, const std::vector<int> &startnummern);

} // namespace tz
