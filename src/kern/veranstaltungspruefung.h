// Veranstaltung prüfen (docs/veranstaltung-pruefen.md): geht vor dem Turniertag alle
// noch nicht begonnenen Turniere durch und sammelt, was nicht zusammenpasst.
//
// Die Regeln stehen in den vorhandenen Prüfungen (Prüfung vor dem Start, Personalplan,
// Zeitplan, Startbuch, Aufstellung); hier werden sie aufgerufen, nicht nachgebaut. Neu
// sind nur Vergleiche der Eingaben untereinander. Geändert wird nichts.
#pragma once

#include "kern/modell.h"
#include "kern/personalplan.h"

#include <string>
#include <vector>

namespace tz {

// Fehler: So kann das Turnier nicht beginnen, oder die Angaben widersprechen sich oder
// einer Regel sicher. Hinweis: ansehen, es kann richtig sein.
enum class Befundschwere { Fehler, Hinweis };

// Wohin der Sprung aus der Liste führt.
enum class Pruefstelle {
    Veranstaltung,
    Turnierdaten,
    Wertungsrichter,  // Zuteilung im Turnier
    Turnierleitung,
    Startgeld,
    Startliste,
    Turnierfenster,   // Schritt Prüfung: Genehmigung, Kombination
    Starter,          // zentrale Liste, `id` = Starter
    Zeitplan,         // `id` = Position, 0 = nur die Seite
    Personalplanung,
};

enum class Pruefbereich {
    Termin,      // Datum, Uhrzeit, Fläche
    Starter,     // Art der Starter, doppelte Meldungen, Startnummern
    Regelwerk,   // Startgruppe, Klasse, Tänze, Ablauf, Fassung
    Zulassung,   // Startbuch, Doppelstart, Aufstellung der Teams
    Gericht,     // Zahl und Zusammensetzung des Wertungsgerichts, Turnierleitung
    Einsaetze,   // Zeiten und Lizenzen der Eingeteilten
    Zeitplan,
    Startgeld,
};
inline constexpr int kPruefbereiche = 8;

struct Veranstaltungsbefund {
    int turnierId = 0; // 0 = ganze Veranstaltung
    Pruefbereich bereich = Pruefbereich::Termin;
    Befundschwere schwere = Befundschwere::Hinweis;
    std::string wer;   // betroffene Personen oder Runde, leer = das Turnier
    std::string text;  // ohne den Namen des Turniers
    Pruefstelle stelle = Pruefstelle::Turnierdaten;
    int id = 0;
};

struct Bereichsumfang {
    int geprueft = 0;            // Turniere, Meldungen, Eingeteilte oder Blöcke, je nach Bereich
    std::string nichtGeprueft;   // Grund, wenn der Bereich oder ein Teil davon nicht prüfbar war
    int fehler = 0, hinweise = 0;
};

struct Veranstaltungspruefung {
    // Erst die Veranstaltung, dann die Turniere in der Reihenfolge der Veranstaltung;
    // darin die Fehler vor den Hinweisen.
    std::vector<Veranstaltungsbefund> befunde;
    std::vector<Bereichsumfang> umfang; // je Pruefbereich, in dessen Reihenfolge
    int turniere = 0;                   // geprüfte
    int begonnen = 0;                   // nicht geprüft: laufen oder sind beendet
    int ausgefallen = 0;
    int fehler() const;
    int hinweise() const;
    const Bereichsumfang &bereich(Pruefbereich b) const { return umfang[static_cast<std::size_t>(b)]; }
};

Veranstaltungspruefung pruefeVeranstaltung(const Veranstaltung &v, const Lizenzquellen &quellen = {});

} // namespace tz
