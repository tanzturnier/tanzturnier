// Schnappschuss der Bausteine einer Runde (Regel-Engine-Entwurf 4.2/4.4,
// Schritt 6, 2026-12-21; arc42 ADR-21, 8.2a).
//
// Muster: AjsRunde::regeln. Beim Anlegen einer Runde wird festgehalten, mit
// welchem Ablauf, welchem Wertungsschema und welchen Bausteinen (Kennung@Version
// je Facette, mit Parametern) sie gerechnet wird. Gewertete Runden rechnen
// künftig mit ihrem Schnappschuss, nie mit der aktuellen Regeldatei (die Engine
// aus Schritt 5 setzt und nutzt ihn; bis dahin ist er nur Vermerk).
//
// Gespeichert in der Veranstaltungsdatei ab Format 3 (`runde.schnappschuss`).
// Altdateien (Format 1/2): beim Laden aus dem Regelwerk der Veranstaltung
// abgeleitet und als `abgeleitet` gekennzeichnet (kern/phasenstand.h).
// Unbekannte Kennungen lehnt der Lader mit Feldpfad ab (kein Rückfall).
#pragma once

#include "kern/ablaufdefinition.h"

#include <string>
#include <utility>
#include <vector>

namespace tz {

// Ein verwendeter Baustein: Facette, Kennung mit Version, Parameter.
struct Bausteinvermerk {
    Facette facette = Facette::Auswertung;
    std::string kennung; // "kreuzsumme@1"; Altname "ajs-3"
    // Name → kanonisches JSON des Werts (wie Bausteinbezug::parameter), nach Namen geordnet.
    std::vector<std::pair<std::string, std::string>> parameter;
};

struct Rundenschnappschuss {
    std::string ablauf;  // Name der Ablaufdefinition ("einzel"); leer = unbekannt
    std::string wertung; // Name des Wertungsschemas ("kreuze"); leer = unbekannt
    std::vector<Bausteinvermerk> bausteine; // Reihenfolge wie beim Festhalten
    // true: nicht beim Anlegen festgehalten, sondern beim Laden einer Altdatei
    // aus dem Regelwerk der Veranstaltung abgeleitet (Entwurf 4.4).
    bool abgeleitet = false;
    bool leer() const { return ablauf.empty() && wertung.empty() && bausteine.empty(); }
};

} // namespace tz
