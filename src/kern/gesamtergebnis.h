// Gesamtergebnis eines Einzelturniers aus allen Runden und Stichrunden nach
// DTV-TSO (Fassung ab 01.01.2027; Fundstellen nach dieser Fassung).
//
// - Plätze der ausgeschiedenen Paare je Runde: Reihenfolge nach Kreuzsumme
//   (F I 6.8.1), gleiche Kreuzsumme = geteilter Platzbereich „7.–9.".
// - Endrunde: Plätze aus dem Skating (F I 6.8.2, Anhang 2); bleibt Gleichstand,
//   sind die Plätze geteilt (F I 6.8.4).
// - Disqualifikation nach einer Runde: ohne Platz mit Status D ans Ende der
//   zuletzt getanzten Runde, in der Ergebnisermittlung so, als hätte das Paar
//   nicht teilgenommen (Teil C 19.1); der frei werdende Platz bleibt unbesetzt.
// - Zahl der geschlagenen Teilnehmenden je Paar (C 16.2.2): Paare mit
//   schlechterem, nicht gleichem Platz; Disqualifizierte zählen nicht mit.
// - Stichrunde (F I 6.5.6): nur bei Platzgleichheit in Vor-/Zwischenrunden über
//   den letzten zur Meisterschaft berechtigenden Platz. Der geteilte Platz im
//   Ergebnis bleibt stehen (6.5.6.4); die Stichrunde entscheidet nur die
//   Berechtigung.
//
// Reine Funktionen auf einfachen Typen, ohne modell.h.
#pragma once

#include "kern/regelwerk.h"

#include "kern/skating.h"

#include <string>
#include <vector>

namespace tz {

// Platz oder geteilter Platzbereich; von = bis = 0 heißt „ohne Platz".
struct Platzbereich {
    int von = 0;
    int bis = 0;
    bool geteilt() const { return bis > von; }
    bool ohnePlatz() const { return von == 0; }
    bool operator==(const Platzbereich &) const = default;
};

// "7.", "7.–9." (Halbgeviertstrich), "" ohne Platz.
std::string platzText(const Platzbereich &p);

// Platzbereiche aus den Endplätzen einer Endrunde (Endplatz::platz, bei
// geteilten Plätzen der Mittelwert). Gruppiert nach gleichem Wert; aus dem
// Mittelwert allein lässt sich der Bereich nicht ablesen (drei Paare auf
// 2.–4. haben den ganzzahligen Mittelwert 3). `ersterPlatz` verschiebt alles.
std::vector<Platzbereich> plaetzeAusEndrunde(const std::vector<double> &endplaetze,
                                            int ersterPlatz = 1);

// Richtung eines Rangschlüssels (Regel-Engine-Entwurf 2.7, Schritt 3):
// Kreuzsumme und AJS-Punkte höher ist besser, Ziffernsumme niedriger ist besser.
enum class Rangrichtung { HoeherBesser, NiedrigerBesser };
// Schlüssel für „hinten“ (Rückzug vor der Runde, Disqualifikation, fehlender
// Wert): 0 bei „höher ist besser“ (wie bisher), sonst die größte Zahl.
int hintersterSchluessel(Rangrichtung r);
// a liegt vor b (streng).
bool schluesselBesser(int a, int b, Rangrichtung r);

// Eine getanzte Runde in einfachen Typen. Reihenfolge der Starter überall wie
// in `startnummern`.
struct Rundenteilnahme {
    bool endrunde = false;            // Platzierung: Plätze aus `endplaetze`
    std::vector<int> startnummern;
    std::vector<int> kreuze;          // Kreuzrunde: Kreuzsumme je Starter (6.8.1); gilt, wenn `rangschluessel` leer ist
    std::vector<double> endplaetze;   // Endrunde: Endplatz::platz je Starter
    // --- Schritt 3 (2026-12-21) ---
    std::vector<int> rangschluessel;  // Auswahlrunde: Rangschlüssel je Starter; leer = `kreuze`
    Rangrichtung richtung = Rangrichtung::HoeherBesser;
    // Platzbereich der Runde: erster Platz (> 0) oder Index der Runde in der
    // Liste, an deren Plätze sie anschließt (>= 0). Beides leer = anschließend
    // an alle späteren Runden (bisher). Für parallele Platzierungsphasen
    // (Großes/Kleines Finale, Platzierungsrunde), unabhängig von der Folge in der Liste.
    int plaetzeAb = 0;
    int anschliessendAn = -1;
    // Index der Runde, aus der das Feld kommt (nur für den Hinweis „gesetzt?“);
    // -1 = Runde davor.
    int feldAus = -1;
    std::vector<int> feinrang;        // Redance am Schnitt: Rang bei gleichem Schlüssel, wie `startnummern`; leer = keiner
    std::vector<int> direktWeiter;    // Hoffnungsrunde: gehen an ihr vorbei in die nächste, dort nicht „gesetzt“
    std::vector<int> letzte;          // absolute Wertung: Rückzug vor der Runde, letzter Platz der Runde (nur mit `dqMitPlatz`)
};

enum class Ergebnisstatus {
    Platziert,
    Disqualifiziert, // Teil C 19.1: Status D, ohne Platz
};

struct Ergebniszeile {
    int startnummer = 0;
    Platzbereich platz;            // ohne Platz bei Disqualifikation
    int letzteRunde = -1;          // Index der zuletzt getanzten Runde
    int kreuze = -1;               // Rangschlüssel der letzten Runde (Kreuzsumme, AJS-Tausendstel); -1 in der Endrunde
    double endplatz = 0;           // nur Endrunde
    Ergebnisstatus status = Ergebnisstatus::Platziert;
    // C 16.2.2: Zahl der geschlagenen Teilnehmenden (schlechterer, nicht
    // gleicher Platz; Disqualifizierte und Paare ohne Platz zählen nicht).
    // -1 = ohne Platz (Disqualifikation, fehlender Endplatz).
    int geschlagen = -1;
    bool nachStichrunde = false;   // Platz durch eine Stichrunde um Platz 1 entschieden (kern/stichrunde.h)
    Rangrichtung richtung = Rangrichtung::HoeherBesser; // Richtung von `kreuze` (Schritt 3)
    int freierPlatz = 0;           // Disqualifiziert: Platz, der dadurch frei bleibt (C 19.1); 0 = die übrigen rücken auf
};

struct Gesamtergebnis {
    std::vector<Ergebniszeile> zeilen; // bester Platz zuerst; D-Zeilen am Ende ihrer Runde
    std::vector<std::string> hinweise;
    std::vector<Ergebniszeile> verborgen; // nur öffentliche Fassung: gesperrte Starter (kern/paarsperre.h), nie anzeigen
};

// Setzt das Gesamtergebnis aus allen Runden zusammen. In Runde i endet, wer in
// Runde i, aber in keiner späteren Runde steht (Hoffnungsrunden, gesetzte Paare,
// Nachrücker; auch wer in eine parallele Platzierungsphase geht, endet erst
// dort). Ohne Platzvorgabe schließen die Plätze lückenlos an die Paare der
// späteren Runden an; mit `plaetzeAb`/`anschliessendAn` an die genannte Stelle
// (Schritt 3). Die Zeilen stehen nach dem ersten Platz ihres Blocks; ohne
// Vorgaben wie bisher von der letzten Runde zur ersten. Schließt eine Runde an
// eine Runde an, die nicht in der Liste steht (noch nicht ausgewertet), oder
// ist die Vorgabe ein Kreis: ihre Paare stehen ohne Platz da, mit Hinweis.
// Auswahlrunden ordnen nach `rangschluessel` (leer: `kreuze`) in `richtung`. `disqualifiziert`: Startnummern
// mit Disqualifikation (C 19.1); sie bekommen keinen Platz.
// Steht ein disqualifiziertes Paar in der Endrunde: mit
// `endrundeOhneAufruecken` (Entscheidung des Nutzers 2026-12-19, „bleibt
// Letzter“, kern/annahmen.h) bleiben die Plätze der übrigen wie gerechnet
// und das Paar steht ohne Platz mit Status D am Ende der Endrunde; stand es mit
// anderen gleich, bleibt der letzte ihrer Plätze frei (seit 2026-12-31). Sonst
// rücken die Paare dahinter auf. Neu ausgewertet wird die Endrunde nie. Ebenso in
// Vor- und Zwischenrunden (C 19.1, letzter Satz: der frei werdende Platz bleibt
// unbesetzt): Die Paare dahinter behalten ihren Platz nach Kreuzen (seit 2026-12-30).
// `dqMitPlatz` (WDSF, schalter.dqPlatzEndrunde = letzterDerRunde, 2026-12-20):
// das disqualifizierte Paar erhält den letzten Platz der Runde (mehrere teilen
// ihn) und behält Status D; in der Endrunde den Platz aus der Wertung, in der
// es ab dem Ausfall Letzter ist (trageAusfallInEndrundeEin).
// `letzterBleibtLeer` (TAF L.3.5, schalter.dqPlatzEndrunde, 2026-12-29): in jeder
// Runde rücken die Paare hinter dem disqualifizierten auf, es steht ohne Platz am
// Ende, und der letzte Platz der Runde bleibt frei: Frühere Runden ändern sich nicht.
// `alteDqPlaetze`: Plätze wie vor dem 30.12.2026 (Turnier::dqAufruecken). „Bleibt frei“ gilt dann nur in der Endrunde,
// und wer dort mit dem Disqualifizierten gleichstand, behält den geteilten Platz.
Gesamtergebnis setzeGesamtergebnis(const std::vector<Rundenteilnahme> &runden,
                                   const std::vector<int> &disqualifiziert = {},
                                   bool endrundeOhneAufruecken = false, bool dqMitPlatz = false,
                                   bool letzterBleibtLeer = false, bool alteDqPlaetze = false);

// C 16.2.2: zählt die geschlagenen Teilnehmenden je platziertem Paar neu.
void zaehleGeschlagene(Gesamtergebnis &g);

// --- Stichrunde (F I 6.5.6) --------------------------------------------------

struct Stichrundenbedarf {
    bool noetig = false;               // 6.5.6.1
    std::vector<int> startnummern;     // die über den Platz hinweg gleichstehenden Paare
    Platzbereich umstritten;           // ihr geteilter Platz
    int freiePlaetze = 0;              // wie viele von ihnen noch berechtigt sind
    // Gleichstand über den Platz liegt in der Endrunde: nach 6.8.4 geteilt,
    // eine Stichrunde sieht die TSO dort nicht vor (offene Frage).
    bool gleichstandInEndrunde = false;
};

// Prüft, ob über den letzten zur Meisterschaft berechtigenden Platz
// `berechtigtePlaetze` ein geteilter Platzbereich hinwegreicht. 0 = keine
// Meisterschaftsqualifikation → nie nötig.
Stichrundenbedarf pruefeStichrunde(const Gesamtergebnis &ergebnis, int berechtigtePlaetze);

struct Stichrundenergebnis {
    Endergebnis auswertung;            // Skating wie Endrunde (6.7.5, 6.8.2)
    std::vector<Platzbereich> rang;    // Rang innerhalb der Stichrunde je Starter
    std::vector<int> berechtigt;       // Startnummern
    std::vector<int> nichtBerechtigt;
    std::vector<int> weiterGeteilt;    // 6.5.6.3: auch nach Skating über die Grenze geteilt
    std::vector<std::string> hinweise;
};

// Rang, berechtigt, nichtBerechtigt und weiterGeteilt aus den Plätzen in `auswertung`.
void verteileBerechtigung(Stichrundenergebnis &s, const std::vector<int> &startnummern, int freiePlaetze);

// Wertet eine Stichrunde aus. wertungen[tanz][starter][wr] mit Plätzen wie in
// der Endrunde; Starterreihenfolge wie `startnummern`. `turniertaenze`: Zahl der
// Tänze des Turniers (6.5.6.2: Stichrunde in allen Turniertänzen) – weicht die
// Eingabe ab, steht ein Hinweis da.
Stichrundenergebnis werteStichrunde(const std::vector<TanzWertungen> &wertungen,
                                    const std::vector<int> &startnummern, int freiePlaetze,
                                    int turniertaenze, const Regelwerk &regeln);

} // namespace tz
