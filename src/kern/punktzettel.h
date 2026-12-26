// Punkte je Wertungsgebiet bei der digitalen Wertung von Formationen und
// Gruppen (additiv 2026-12-26, DTV-Zertifizierung 1.9.2, TSO D 12.2 und G I 17.5).
//
// Jeder Wertungsrichter vergibt in seinen Gebieten („TQ“, „MM“) 1 bis 10 Punkte
// je Starter. Die Summe über seine Gebiete bestimmt seine Kreuze bzw. Plätze.
// Ins Ergebnis gehen nur Kreuze und Plätze ein; die Punkte bleiben am Bogen.
// Bei gleicher Summe entscheidet der Wertungsrichter selbst.
#pragma once

#include "kern/modell.h"

#include <set>
#include <string>
#include <vector>

namespace tz {

struct Regelwerk;

constexpr int kPunkteMax = 10;

// Punkte eines Wertungsrichters: [Gebiet][Starter], -1 = offen.
using Punktmatrix = std::vector<std::vector<int>>;

// Gebiete, die der Wertungsrichter in dieser Runde bepunktet. Leer bei Runden
// ohne WR-Gruppen, ohne Losung und bei absoluter Wertung (eigener Weg, kern/ajs.h).
std::vector<std::string> wertungsgebiete(const Runde &r, int wertungsrichterId);

// Voller Name eines Kürzels (G I 18.1); unbekannte bleiben stehen.
std::string gebietsname(const std::string &kuerzel);

// Darf in diesem Gebiet 0 stehen? Nur TQ, und nur wo die Regeldatei den
// Lift-Verstoß kennt (G I 17.6; bei Solo-Formationen sind Lifts erlaubt).
bool nullErlaubt(const std::string &gebiet, const Turnier &t, const Regelwerk &regeln);

// Form und Wertebereich: je Gebiet eine Zeile mit `starter` Werten.
bool punkteGueltig(const Punktmatrix &p, const std::vector<bool> &nullJeGebiet, int starter);

// Summe je Starter über alle Gebiete; -1, solange ein Gebiet offen ist.
std::vector<int> punktsummen(const Punktmatrix &p, int starter);

// Prüft die Kreuze (0/1) bzw. Plätze (1…n) eines Wertungsrichters gegen seine
// Summen. Leer = passt. Die Zahl der Kreuze prüft der Aufrufer (Kreuzvorgabe).
// `ausgefallen`: Startnummern, die nicht mehr tanzen.
std::vector<std::string> pruefePunktzettel(const std::vector<int> &startnummern, const std::set<int> &ausgefallen,
                                           const Punktmatrix &punkte, const std::vector<int> &werte, bool plaetze);

} // namespace tz
