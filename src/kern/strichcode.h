// Strichcode Code 128, Zeichensatz B (ASCII 32–126), selbst erzeugt ohne
// fremde Bibliothek: für die Check-in-Liste mit Codes (Handscanner). Reine
// Funktionen ohne Oberfläche; das Zeichnen übernimmt der Druck.
//
// Aufbau: Startzeichen B (Wert 104), je Zeichen Wert = ASCII − 32, Prüfziffer
// = (104 + Σ Position·Wert) mod 103 mit Position ab 1, Stoppzeichen (106).
// Jedes Zeichen besteht aus 3 Strichen und 3 Lücken mit zusammen 11 Modulen,
// das Stoppzeichen aus 4 Strichen und 3 Lücken mit 13 Modulen.
#pragma once

#include <string>
#include <vector>

namespace tz {

// Werte des Codes einschließlich Start, Prüfziffer und Stopp; leer, wenn der
// Text leer ist oder ein Zeichen außerhalb von Zeichensatz B enthält.
std::vector<int> code128BWerte(const std::string &text);
// Prüfziffer zu den Datenwerten (ohne Start), Startwert 104.
int code128Pruefziffer(const std::vector<int> &datenwerte);
// Breitenfolge eines Werts 0–106 („212222“: Strich, Lücke, Strich …); nullptr außerhalb.
const char *code128Muster(int wert);
// Module von links nach rechts (true = Strich), mit `ruhezone` hellen Modulen
// links und rechts; leer, wenn `werte` leer ist oder einen ungültigen Wert enthält.
std::vector<bool> code128Module(const std::vector<int> &werte, int ruhezone = 10);

} // namespace tz
