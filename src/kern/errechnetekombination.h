// Errechnete Kombination (TSO 2027 F I 4.2.2, 6.8.3.2; SK-Beschluss 95, gültig
// ab 01.01.2026): Aus dem Ergebnis eines Standard- und eines Lateinturniers
// entsteht das Ergebnis der Turnierart Kombination, ohne dass sie getanzt wird.
//
// - Gewertet werden nur Paare, die in beiden Turnieren gestartet sind.
// - Bereinigter Platz: Reihenfolge nur dieser Paare, je Turnier neu gezählt.
// - Summe der beiden bereinigten Plätze, kleinste zuerst. Gleiche Summe =
//   geteilter Platz; das Skatingsystem kommt nicht zur Anwendung.
//
// Gespeichert wird nur die Verknüpfung (Veranstaltung::errechneteKombinationen).
// Das Ergebnis entsteht bei jedem Aufruf aus den Turnieren und kann deshalb
// nach einer Korrektur nicht veralten.
//
// Nicht zu verwechseln mit kern/kombiniert.h (gemeinsam getanzte Turniere).
// Annahmen: docs/wettbewerbsarten/breitensport-equality-kombination.md 6.6.
#pragma once

#include "kern/gesamtergebnis.h"
#include "kern/modell.h"

#include <string>
#include <vector>

namespace tz {

// --- Rechnung auf einfachen Typen --------------------------------------------

// Zeile einer Rangliste. Der Schlüssel benennt das Paar, in beiden Listen gleich.
// Die Rechnung nimmt fertige Ranglisten: Für die Basic Kombination der C-Klasse
// (Anhang 8) lässt sich die Liste der D-Klasse vorher anhängen.
struct Kombinationsrang {
    int schluessel = 0;
    Platzbereich platz;
};
struct Kombinationsplatz {
    int schluessel = 0;
    Platzbereich platzStandard, platzLatein;           // im Turnier
    Platzbereich bereinigtStandard, bereinigtLatein;   // nur unter den Kombinierern
    int doppelteSumme = 0;                             // 2 × Summe (geteilte Plätze zählen mit dem Mittelwert)
    Platzbereich platz;                                // in der Kombination
    double summe() const { return doppelteSumme / 2.0; }
};
// Bester Platz zuerst; bei geteiltem Platz in der Reihenfolge von `standard`.
// Zeilen ohne Platz und Paare, die nur in einer Liste stehen, zählen nicht mit.
std::vector<Kombinationsplatz> rechneKombination(const std::vector<Kombinationsrang> &standard,
                                                 const std::vector<Kombinationsrang> &latein);

// --- Verknüpfung -------------------------------------------------------------

struct Kombinationsvorschlag {
    int standardId = 0, lateinId = 0;
    bool meisterschaft = false; // Deutsche Meisterschaft, die nach F I 4.2.2 errechnet wird
};
// Paarungen aus Standard und Latein mit gleicher Wettbewerbsart, Turnierform,
// Startgruppe und Startklasse, die noch nicht angelegt sind. Meisterschaften nach
// F I 4.2.2 zuerst, dann Turniere am selben Tag. Ohne WDSF- und ausgefallene Turniere.
std::vector<Kombinationsvorschlag> kombinationsvorschlaege(const Veranstaltung &v);

const ErrechneteKombination *findeErrechneteKombination(const Veranstaltung &v, int id);
// Eigener Titel, sonst aus Startgruppe, Startklasse und Turnierform gebildet:
// „Hauptgruppe II S Kombination (DM)“.
std::string kombinationstitel(const Veranstaltung &v, const ErrechneteKombination &k);
// Legt die Verknüpfung an und nennt ihre ID; 0 mit Grund in `fehler`.
int legeErrechneteKombinationAn(Veranstaltung &v, int standardId, int lateinId, std::string *fehler = nullptr);
void entferneErrechneteKombination(Veranstaltung &v, int id);
// Nach dem Löschen von Turnieren: Verknüpfungen ohne ihre beiden Turniere
// entfernen (eine neue Turnier-ID darf nicht in eine alte Verknüpfung geraten).
void raeumeErrechneteKombinationen(Veranstaltung &v);

// --- Ergebnis ----------------------------------------------------------------

struct Kombinationszeile {
    int starterId = 0;
    int nummerStandard = 0, nummerLatein = 0; // je Turnier eigene Startnummern möglich
    Kombinationsplatz p;
};
// In beiden Turnieren gemeldet, aber nicht in der Wertung.
struct KombinationOhnePlatz {
    int starterId = 0;
    int nummerStandard = 0, nummerLatein = 0;
    std::vector<std::string> gruende; // je Turnier höchstens einer
};
struct Kombinationsergebnis {
    std::string hindernis; // gesetzt: noch kein Ergebnis (der erste Grund), `zeilen` leer
    std::string fundstelle; // „TSO F I 6.8.3.2“
    std::vector<Kombinationszeile> zeilen;
    std::vector<KombinationOhnePlatz> ohnePlatz;
    std::vector<std::string> hinweise;
    bool mitMittelwert = false; // geteilte bereinigte Plätze, Summe mit Mittelwert
};
// Beide Turniere müssen abgeschlossen sein. Wird eines zur Korrektur wieder
// geöffnet, gibt es bis zum erneuten Abschluss kein Ergebnis.
Kombinationsergebnis errechneteKombination(const Veranstaltung &v, const ErrechneteKombination &k);

} // namespace tz
