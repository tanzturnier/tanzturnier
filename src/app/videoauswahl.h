// Was das Steuerfenster der Videoausgabe zur Wahl stellt und was gerade läuft, ohne Oberfläche.
#pragma once

#include "videoszene.h"

#include <QList>
#include <QString>

#include <functional>
#include <vector>

namespace tz {

// Paare der Runde, ohne Runde die startenden Meldungen: nach Startnummer, bei Einzelvorträgen und
// Solotänzen in Auftrittsfolge. Gesperrte fehlen, sie gehen nicht auf Sendung (kern/paarsperre.h).
std::vector<int> videoPaare(const Veranstaltung &v, const Turnier &t, const Runde *r, int tanz);

// Funktionäre mit Rolle im Turnier (Kennung), dann die Wertungsrichter (Kennung negativ).
std::vector<int> videoOffizielle(const Veranstaltung &v, const Turnier &t, const Runde *r);

// Plätze in der Reihenfolge der Siegerehrung, der Sieger zuletzt; leer, solange das Ergebnis nicht steht.
struct Videoplatz {
    int zeile = 0; // Videowahl::platz
    QString platz, name;
};
struct Videoplaetze {
    QList<Videoplatz> liste;
    int vorgabe = 0; // letzter Platz, der zur Siegerehrung gehört
};
Videoplaetze videoPlaetze(const Veranstaltung &v, const Turnier &t);

// Runde, an der der Ablauf steht, sonst die letzte; -1 ohne Runde.
int vorgabeRunde(const Turnier &t);
// Ohne geführten Ablauf gilt die letzte angelegte Runde als die laufende.
int laufendeRunde(const Turnier &t);
// Laufendes Turnier, wenn `gewaehlt` nicht läuft; sonst -1. Was `passt`, geht vor.
int anderesLaufendesTurnier(const Veranstaltung &v, const Turnier &gewaehlt, const std::function<bool(const Turnier &)> &passt);

// Passt die stehende Tafel oben links noch zu dem, was läuft?
struct Tafelstand {
    enum class Art { Aktuell, TurnierWeg, AndereRunde, AnderesTurnier, Beendet };
    Art art = Art::Aktuell;
    QString laeuft; // Name der Runde oder des Turniers
};
Tafelstand tafelstand(const Veranstaltung &v, int turnierId, int runde);

} // namespace tz
