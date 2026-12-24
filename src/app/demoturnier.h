// Demo-Veranstaltung „mitten im Turniertag“ (Startseite, Knopf „Demo-Veranstaltung
// anlegen“): erfundene Namen, zwei Flächen, veröffentlichter Zeitplan mit
// Ist-Zeiten. Was zur Uhrzeit des Anlegens schon vorbei wäre, ist über den
// geführten Ablauf mit Zufallswertungen getanzt (kern/testmodus.h); der Rest ist offen.
// Der Titel beginnt mit „Test:“, damit die Hilfen des Testmodus bereitstehen.
#pragma once

#include "kern/modell.h"

#include <QDateTime>
#include <QStringList>

namespace tz {

// Turniere der Demo:
//  Fläche A (TSO 2027): Hauptgruppe D Standard · Junioren II B / Jugend B Latein
//  (kombiniert) · Hauptgruppe C Latein · Hauptgruppe B / A Standard (kombiniert) ·
//  Hauptgruppe S Kombination (10 Tänze) · Formation Regionalliga Latein ·
//  Senioren I S Standard.
//  Fläche B (WDSF 2027): World Open Adult Latein und Standard (absolute Wertung
//  ab dem Halbfinale) · Open Youth Latein · Open Adult Ten Dance ·
//  Weltmeisterschaft Formation Latein (absolute Wertung) · International Open
//  Junior II Standard.
// `jetzt` liegt auf Fläche A in der Zwischenrunde Hauptgruppe B / A, auf Fläche
// B im Halbfinale World Open Standard; beide Runden sind teilweise erfasst. Der
// Tag beginnt entsprechend früher, aber nie vor Mitternacht: kurz nach
// Mitternacht ist deshalb weniger getanzt.
// Gleiches `jetzt` ergibt dieselbe Veranstaltung (keine echten Zufallszahlen),
// bis auf die Veranstaltungskennung. `bericht`: Stellen, an denen der Ablauf
// nicht wie vorgesehen weiterging (leer = alles nach Plan).
Veranstaltung laufendeDemoVeranstaltung(const QDateTime &jetzt, QStringList *bericht = nullptr);

} // namespace tz
