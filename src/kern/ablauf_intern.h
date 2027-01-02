// Gemeinsame Helfer der Dateien ablauf*.cpp, nicht für andere Aufrufer.
#pragma once

#include "kern/ablauf.h"
#include "kern/engine.h"

#include <string>
#include <vector>

namespace tz::ablauf_intern {

bool istKreuzrunde(const Runde &r);
long long minutenAus(const std::string &iso);
std::string verbinde(const std::vector<std::string> &l, const char *trenner);
std::vector<int> folgefeld(const Turnier &t, int ri, int anzahl, const Regelwerk &regeln);
bool nachMehrheit(const Turnier &t, int ri, const Regelwerk &regeln);
std::vector<Schrittziel> inTanzfolge(std::vector<Schrittziel> l);
std::vector<int> uebrigeNachRunde(const Turnier &t, int ri);
void loescheRundenAb(Turnier &t, int ab, const std::string &jetzt);
void stelleGestrichenesWiederHer(Turnier &t, const Gerichtswechsel::Gestrichen &g, int id);

} // namespace tz::ablauf_intern
