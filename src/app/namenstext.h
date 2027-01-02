// Namen von Paaren und Wertungsrichtern für die Anzeige. Ohne Oberfläche.
#pragma once

#include "kern/modell.h"

#include <QString>

#include <vector>

namespace tz {

QString paarName(const Starter &s);
QString personText(const Person &p); // Vorname Nachname
Person personAus(const QString &text); // letztes Wort = Nachname
QString nameMitSperre(const Starter &s); // bei vorläufiger Sperre mit Zusatz
// Wertungsrichter der Runde in der Folge der Spalten; nullptr = nicht mehr in der Veranstaltung.
std::vector<const Wertungsrichter *> richterDerRunde(const Veranstaltung &v, const Turnier &t, const Runde &r);
QString kennungText(const std::vector<const Wertungsrichter *> &richter, int spalte);
QString richterName(const std::vector<const Wertungsrichter *> &richter, int spalte);
// „A Alex Probe“ im Wertungsgericht der Runde; gehört er nicht (mehr) dazu, nach der Veranstaltung. `r` nullptr = keine Runde.
QString richterAnzeige(const Veranstaltung &v, const Turnier *t, const Runde *r, int wertungsrichterId);
// Beschriftung eines Tages in Filtern und Listen: „So. 20.12.“
QString tagFilterText(const std::string &iso);
// Sonderstart (F I 6.6, C 16.3.4): Name („ohne Besonderheit“, „mittanzender
// Sieger“, „Aufsteiger“) und Zusatz für Paarnamen („ (Aufsteiger)“, sonst leer).
QString sonderstartName(Sonderstart s);
QString sonderstartZusatz(Sonderstart s);

} // namespace tz
