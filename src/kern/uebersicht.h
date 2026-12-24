// Zahlen für die Seite „Übersicht“: Vorbereitung (was fehlt noch?) und
// Turniertag (Stand der Abwicklung). Reines C++ ohne Oberfläche.
#pragma once

#include "modell.h"

#include <string>
#include <vector>

namespace tz {

struct Uebersichtsfilter {
    std::string tag;    // ISO, leer = alle Tage
    int flaecheId = -1; // -1 = alle, 0 = ohne (gültige) Fläche
};

struct Anteil {
    int fertig = 0;
    int gesamt = 0;
    bool operator==(const Anteil &) const = default;
};

// Turniere einer Fläche oder eines Tages nach Stand; Ausgefallene zählen nicht.
struct Standgruppe {
    int flaecheId = 0;  // bei Gruppen je Fläche
    std::string tag;    // bei Gruppen je Tag
    int erledigt = 0;
    int laufen = 0;
    int offen = 0;
    int gesamt() const { return erledigt + laufen + offen; }
};

struct Uebersicht {
    // Turnier-Indizes in Ablaufreihenfolge, ohne ausgefallene.
    std::vector<int> turniere;
    std::vector<int> laufende;
    std::vector<int> naechste;
    int erledigt = 0;
    int ausgefallen = 0;
    // Meldungen ohne abgemeldete; Starter und Vereine ohne Doppel.
    int starts = 0;
    int starter = 0;
    int vereine = 0;
    int nachmeldungen = 0;
    int wertungsrichter = 0; // zugeteilte, ohne Doppel
    Anteil eingecheckt;      // Starts mit Anwesenheit „anwesend“
    // Vorbereitung: je Turnier vorhanden?
    Anteil mitUhrzeit, mitFlaeche, mitMeldungen, mitWertungsgericht, mitTurnierleiter;
    Cent startgeldSoll = 0;
    Cent startgeldOffen = 0;
    std::vector<std::pair<std::string, int>> startsJeVerein; // meiste zuerst
    std::vector<Standgruppe> jeFlaeche;
    std::vector<Standgruppe> jeTag;
    // Zeitplan: Minuten zwischen geplantem und tatsächlichem Beginn des zuletzt
    // begonnenen Turniers (negativ = früher).
    bool zeitplanBekannt = false;
    int verspaetung = 0;
};

Uebersicht berechneUebersicht(const Veranstaltung &v, const Uebersichtsfilter &f = {});

// Nicht abgemeldete Meldungen des Turniers und davon anwesende.
Anteil checkinStand(const Turnier &t);
// Erfasste Wertungszettel der letzten Runde; gesamt 0 = keine Runde.
Anteil zettelStand(const Turnier &t);
// Minuten von a bis b (ISO 8601 „JJJJ-MM-TTThh:mm…“); false, wenn nicht lesbar.
bool minutenZwischen(const std::string &a, const std::string &b, int *minuten);

} // namespace tz
