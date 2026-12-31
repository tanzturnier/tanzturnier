// Programm: der veröffentlichte Zeitplan, wie ihn das Publikum sieht. Eine
// Rechnung für Displays im Saal, Saalmonitor, Webseiten und Videoausgabe
// (docs/zeitplan.md, „Umsetzung Schritt 4“).
//
// Vor dem Tag nur veröffentlichte Blöcke, am Tag selbst auch später eingefügte.
// Nur Namen und Zeiten: keine Paarzahlen, keine Wertungen, keine Runden, die
// nach heutigem Stand entfallen.
#pragma once

#include "kern/modell.h"
#include "kern/zeitplan.h"

#include <string>
#include <vector>

namespace tz {

struct Programmpunkt {
    int positionId = 0;
    int turnierId = 0;       // 0 = freier Block
    std::string text;        // Runde („Vorrunde“, „Vorrunde – Tango“), „Siegerehrung“ oder Titel des freien Blocks
    Prognosezeit::Stand stand = Prognosezeit::Stand::Kommt;
    std::string geplant;     // veröffentlichter Beginn, ISO 8601; leer = später eingefügt
    // Am Tag selbst Ist-Zeit bzw. voraussichtlich, sonst die veröffentlichte.
    // Leer: vorbei, ohne gemeldete Zeit.
    std::string start;
    std::string ende;        // nur am Tag selbst: Ist-Ende bzw. voraussichtlich
    bool geschaetzt = false; // Beginn aus dem Rundenende geschätzt
};
struct Programmflaeche {
    int flaecheId = 0;
    std::string name;        // Kürzel; leer = ohne Fläche
    std::vector<Programmpunkt> punkte;
    bool verspaetungBekannt = false;
    int verspaetung = 0;     // Minuten; negativ = vor dem Plan
};
struct Programm {
    std::string tag;         // ISO-Datum; leer = nichts veröffentlicht
    bool prognose = false;   // der Tag läuft, `start` ist gerechnet
    std::vector<Programmflaeche> flaechen;
};

// Tage mit veröffentlichten Blöcken, aufsteigend.
std::vector<std::string> programmtage(const Veranstaltung &v);
// Tag für die Anzeige: heute (bis 6 Uhr noch der Abend davor), sonst der
// nächste, danach der letzte. Leer = nichts veröffentlicht.
std::string programmtag(const Veranstaltung &v, const std::string &jetzt);
// `flaecheId` 0 = alle Flächen.
Programm berechneProgramm(const Veranstaltung &v, const std::string &tag, const std::string &jetzt, bool englisch = false,
                          int flaecheId = 0);
// Titel aus dem Vorrat freier Blöcke; eigene Titel bleiben, wie sie sind.
std::string blockTitel(const std::string &titel, bool englisch);
// Rundenname zur Kennung, deutsch wie planrundenName.
std::string programmrundenName(const std::string &kennung, bool generalLook, bool englisch);
// Dasselbe im Turnier (WDSF: „Halbfinale“; englisch heißt die letzte Zwischenrunde überall „Semi-final“).
std::string programmrundenName(const Veranstaltung &v, const Turnier &t, const std::string &kennung, bool generalLook, bool englisch);

// Hinweise, die jetzt gelten, in der Sprache; ohne englische Fassung der deutsche Text.
std::vector<std::string> gueltigeHinweise(const Veranstaltung &v, const std::string &jetzt, bool englisch = false);

} // namespace tz
